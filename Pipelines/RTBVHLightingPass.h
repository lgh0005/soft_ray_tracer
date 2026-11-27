#pragma once
#include <Core/Defines.h>
#include <Core/Types.h>
#include <Rendering/IRenderPass.h>
#include <Resources/ResourceHandle.h>
#include <RayTracing/RTUniforms.h>

namespace bdt
{
    class ComputeShader;
    class RTRayQueue;
    BDT_CLASS_PTR(RTBVHLightingPass)

    enum class ERTBVHLightingDispatch : uint32
    {
        Combined,
        Separated,
        Automatic
    };

    class RTBVHLightingPass : public IRenderPass
    {
        BDT_DISABLE_COPY(RTBVHLightingPass)
        BDT_DISABLE_MOVE(RTBVHLightingPass)

    public:
        virtual ~RTBVHLightingPass() override;
        static RTBVHLightingPassUPtr Create();
        virtual bool Execute(IRenderBus& bus) override;
        virtual void Shutdown() override;

        //[수정] Preserve a combined reference path for the same lighting estimator.
        void SetDispatchMode(ERTBVHLightingDispatch mode);
        ERTBVHLightingDispatch GetDispatchMode() const;

    private:
        RTBVHLightingPass();
        virtual bool Init() override;
        bool PrepareShader(const ComputeShader& shader, uint32& programID, int32& frameIndexLocation, bool requiresFrameIndex);
        void DispatchShader(const ComputeShader& shader, RTRayQueue& queue, uint32 frameIndex, int32 frameIndexLocation);

        ResourceHandle<ComputeShader> m_shader;
        ResourceHandle<ComputeShader> m_analyticShader;
        ResourceHandle<ComputeShader> m_areaShader;
        ResourceHandle<ComputeShader> m_environmentShader;
        uint32 m_shaderProgramID{ 0 };
        int32 m_frameIndexLocation{ -1 };
        uint32 m_specializedProgramIDs[3]{ 0, 0, 0 };
        int32 m_specializedFrameLocations[3]{ -1, -1, -1 };
        ERTBVHLightingDispatch m_dispatchMode{ ERTBVHLightingDispatch::Combined };
    };
}
