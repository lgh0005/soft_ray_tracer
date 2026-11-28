#include "pch.h"
#include "RTShadingPass.h"
#include "RTBruteForceBus.h"
#include <Rendering/ImageBasedLight.h>

namespace bdt
{
    RTShadingPass::RTShadingPass() = default;

    RTShadingPass::~RTShadingPass()
    {
        Shutdown();
    }

    RTShadingPassUPtr RTShadingPass::Create()
    {
        RTShadingPassUPtr result(new RTShadingPass());
        if (!result->Init()) return nullptr;
        return result;
    }

    bool RTShadingPass::Init()
    {
        m_environmentSampler = GLSampler::Create();
        if (!m_environmentSampler) return false;
        m_environmentSampler->SetFilter(GL_LINEAR, GL_LINEAR);
        m_environmentSampler->SetWrap(GL_REPEAT, GL_CLAMP_TO_EDGE);

        m_shadingShader = BDT_RESOURCE.LoadComputeShader
        (
            "RT.BruteForce.Shading",
            { { GL_COMPUTE_SHADER, "Assets/Default/Shaders/bdt_rt_brute_force_shading.comp" } }
        );

        return true;
    }

    bool RTShadingPass::Execute(IRenderBus& bus)
    {
        auto& rtBus = static_cast<RTBruteForceBus&>(bus);
        const auto shader = m_shadingShader.Get();
        if (!shader || !shader->IsValid()) return false;

        RTRayQueue* queue = rtBus.GetRayQueue();
        if (!queue) return false;

        // 1. GPU Buffer 및 Output Texture 확인
        auto* rayBuffer = rtBus.GetRayBuffer();
        auto* hitBuffer = rtBus.GetHitBuffer();
        auto* outputTexture = rtBus.GetOutputTexture();
        if (!rayBuffer || !hitBuffer || !outputTexture || !m_environmentSampler) return false;

        const auto* scene = rtBus.GetRenderScene();
        if (!scene) return false;
        const auto* environment = scene->GetImageBasedLight();
        Image2DPtr source;
        if (environment)
        {
            source = environment->GetSource();
            if (!source || !source->IsValid() || source->GetTexture()->GetTarget() != GL_TEXTURE_2D) return false;
        }

        // Same HDR, orientation, intensity and filtering as the raster sky.
        const GLuint program = shader->GetProgramID();
        glProgramUniform1ui(program, glGetUniformLocation(program, "uEnvironmentEnabled"), source ? 1u : 0u);
        glProgramUniform1f(program, glGetUniformLocation(program, "uEnvironmentIntensity"), environment ? environment->GetIntensity() : 0.0f);
        if (source) source->Bind(16);
        else glBindTextureUnit(16, 0);
        m_environmentSampler->Bind(16);

        // 2. Ray / Hit SSBO 바인딩
        rayBuffer->Bind(static_cast<uint32>(ERTStorageBinding::Ray));
        hitBuffer->Bind(static_cast<uint32>(ERTStorageBinding::Hit));

        // 3. Geometry SSBO 바인딩
        BDT_INSTANCE.BindStaticVertexBuffer();
        BDT_INSTANCE.BindSkinnedOutputBuffer();
        BDT_INSTANCE.BindIndexBuffer();
        BDT_INSTANCE.BindDescriptorBuffer();

        // 4. Instance SSBO 바인딩
        BDT_INSTANCE.BindInstanceBuffer();
        BDT_INSTANCE.BindMaterialBuffer();

        // 5. Pixel Accumulation SSBO
        queue->BindAccumulationBuffer();

        // 6. Compute Shader 실행
        shader->Bind();

        // 7. Current Bounce의 Indirect Dispatch
        queue->BindDispatchCommandBuffer();
        glDispatchComputeIndirect(0);
        queue->UnbindDispatchCommandBuffer();

        // 8. Accumulation SSBO 기록 완료 후 동기화
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

        // 9. Cleanup
        ComputeShader::Unbind();
        glBindTextureUnit(16, 0);
        GLSampler::Unbind(16);
        return true;
    }

    void RTShadingPass::Shutdown()
    {
        m_shadingShader = {};
        m_environmentSampler.reset();
    }
}
