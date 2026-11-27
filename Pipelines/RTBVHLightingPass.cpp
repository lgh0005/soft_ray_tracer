#include "pch.h"
#include "RTBVHLightingPass.h"
#include "RTBVHBus.h"

namespace bdt
{
    RTBVHLightingPass::RTBVHLightingPass() = default;

    RTBVHLightingPass::~RTBVHLightingPass()
    {
        Shutdown();
    }

    RTBVHLightingPassUPtr RTBVHLightingPass::Create()
    {
        RTBVHLightingPassUPtr result(new RTBVHLightingPass());
        if (!result->Init()) return nullptr;
        return result;
    }

    bool RTBVHLightingPass::Init()
    {
        m_shader = BDT_RESOURCE.LoadComputeShader
        (
            "RT.BVH.Lighting",
            { { GL_COMPUTE_SHADER, "Assets/Default/Shaders/bdt_rt_bvh_lighting.comp" } }
        );

        //[수정] Optional specialized programs retain the original sample counts and seeds.
        m_analyticShader = BDT_RESOURCE.LoadComputeShader
        (
            "RT.BVH.Lighting.Analytic",
            { { GL_COMPUTE_SHADER, "Assets/Default/Shaders/bdt_rt_bvh_lighting_analytic.comp" } }
        );
        m_areaShader = BDT_RESOURCE.LoadComputeShader
        (
            "RT.BVH.Lighting.Area",
            { { GL_COMPUTE_SHADER, "Assets/Default/Shaders/bdt_rt_bvh_lighting_area.comp" } }
        );
        m_environmentShader = BDT_RESOURCE.LoadComputeShader
        (
            "RT.BVH.Lighting.Environment",
            { { GL_COMPUTE_SHADER, "Assets/Default/Shaders/bdt_rt_bvh_lighting_environment.comp" } }
        );

        return true;
    }

    bool RTBVHLightingPass::Execute(IRenderBus& bus)
    {
        auto& rtBus = static_cast<RTBVHBus&>(bus);
        //[수정] All required programs and uniform locations are prepared before writing the queue.
        const auto shader = m_shader.Get();
        const auto analyticShader = m_analyticShader.Get();
        const auto areaShader = m_areaShader.Get();
        const auto environmentShader = m_environmentShader.Get();
        const auto& settings = rtBus.GetRenderSettings();
        bool useSeparated = m_dispatchMode == ERTBVHLightingDispatch::Separated;
        if (m_dispatchMode == ERTBVHLightingDispatch::Automatic)
        {
            // Avoid extra queue reads/dispatches when environment NEE contributes nothing.
            useSeparated = settings.environmentEnabled != 0 && settings.iblEnabled != 0 &&
                settings.iblSampleCount != 0 && settings.iblIntensity > 0.0f;
        }
        else if (m_dispatchMode != ERTBVHLightingDispatch::Combined && !useSeparated)
        {
            return false;
        }
        if (!useSeparated)
        {
            if (!shader || !shader->IsValid()) return false;
            if (!PrepareShader(*shader, m_shaderProgramID, m_frameIndexLocation, true)) return false;
        }
        else
        {
            // Validate all stages before clearing or writing the current lighting queue.
            if (!analyticShader || !analyticShader->IsValid()) return false;
            if (!areaShader || !areaShader->IsValid()) return false;
            if (!environmentShader || !environmentShader->IsValid()) return false;
            if (!PrepareShader(*analyticShader, m_specializedProgramIDs[0], m_specializedFrameLocations[0], false)) return false;
            if (!PrepareShader(*areaShader, m_specializedProgramIDs[1], m_specializedFrameLocations[1], true)) return false;
            if (!PrepareShader(*environmentShader, m_specializedProgramIDs[2], m_specializedFrameLocations[2], true)) return false;
        }

        RTRayQueue* queue = rtBus.GetRayQueue();
        RTBVHStorage* bvh = rtBus.GetBVHStorage();
        if (!queue || !bvh || !queue->GetSurfaceBuffer() || !queue->GetDirectLightingBuffer()) return false;
        if (bvh->GetTLASDescriptorIndex() == MaxValue<uint32>) return false;

        queue->BindRayBuffer();
        queue->BindRayCounter();
        queue->BindSurfaceBuffer();
        queue->BindDirectLightingBuffer();

        BDT_INSTANCE.BindMaterialBuffer();
        BDT_INSTANCE.BindStaticVertexBuffer();
        BDT_INSTANCE.BindSkinnedOutputBuffer();
        BDT_INSTANCE.BindIndexBuffer();
        BDT_INSTANCE.BindDescriptorBuffer();
        BDT_INSTANCE.BindInstanceBuffer();
        bvh->Bind();

        const uint32 frameIndex = rtBus.GetFrameIndex();
        if (!useSeparated)
        {
            DispatchShader(*shader, *queue, frameIndex, m_frameIndexLocation);
        }
        else
        {
            // Analytic initializes every queue slot; Area and Environment add to it.
            // Analytic has no stochastic frame uniform after compiler dead-code removal.
            DispatchShader(*analyticShader, *queue, frameIndex, m_specializedFrameLocations[0]);
            DispatchShader(*areaShader, *queue, frameIndex, m_specializedFrameLocations[1]);
            DispatchShader(*environmentShader, *queue, frameIndex, m_specializedFrameLocations[2]);
        }
        ComputeShader::Unbind();
        return true;
    }

    bool RTBVHLightingPass::PrepareShader(const ComputeShader& shader, uint32& programID, int32& frameIndexLocation, bool requiresFrameIndex)
    {
        if (programID != shader.GetProgramID())
        {
            programID = shader.GetProgramID();
            frameIndexLocation = glGetUniformLocation(programID, "uFrameIndex");
        }
        return !requiresFrameIndex || frameIndexLocation >= 0;
    }

    void RTBVHLightingPass::DispatchShader(const ComputeShader& shader, RTRayQueue& queue, uint32 frameIndex, int32 frameIndexLocation)
    {
        shader.Bind();
        if (frameIndexLocation >= 0) glUniform1ui(frameIndexLocation, frameIndex);
        queue.BindDispatchCommandBuffer();
        glDispatchComputeIndirect(0);
        queue.UnbindDispatchCommandBuffer();
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    }

    void RTBVHLightingPass::SetDispatchMode(ERTBVHLightingDispatch mode)
    {
        m_dispatchMode = mode;
    }

    ERTBVHLightingDispatch RTBVHLightingPass::GetDispatchMode() const
    {
        return m_dispatchMode;
    }

    void RTBVHLightingPass::Shutdown()
    {
        m_shader = {};
        m_analyticShader = {};
        m_areaShader = {};
        m_environmentShader = {};
        m_shaderProgramID = 0;
        m_frameIndexLocation = -1;
        for (uint32 i = 0; i < 3; ++i)
        {
            m_specializedProgramIDs[i] = 0;
            m_specializedFrameLocations[i] = -1;
        }
    }

}
