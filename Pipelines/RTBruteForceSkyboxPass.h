#pragma once
#include <Rendering/IRenderPass.h>
#include <Resources/ResourceHandle.h>
#include <Core/GLBuffer.h>
#include <Core/GLSampler.h>
#include <Rendering/Framebuffer2D.h>
#include <Rendering/RenderTexture2D.h>

namespace bdt
{
    class ComputeShader;
    class GraphicsShader;
    BDT_CLASS_PTR(RTBruteForceSkyboxPass)

    class RTBruteForceSkyboxPass : public IRenderPass
    {
        BDT_DISABLE_COPY(RTBruteForceSkyboxPass)
        BDT_DISABLE_MOVE(RTBruteForceSkyboxPass)

    public:
        ~RTBruteForceSkyboxPass() override;
        static RTBruteForceSkyboxPassUPtr Create();
        // Call after primary ClosestHit, before the hit buffer is reused.
        bool CapturePrimaryHits(IRenderBus& bus);
        bool Execute(IRenderBus& bus) override;
        void Shutdown() override;

    private:
        RTBruteForceSkyboxPass() = default;
        bool Init() override;

        ResourceHandle<ComputeShader> m_captureShader;
        ResourceHandle<GraphicsShader> m_shader;
        GLSamplerUPtr m_sampler;
        GLBufferUPtr m_skyboxBuffer;
        RenderTexture2DUPtr m_primaryHitTexture;
        Framebuffer2DUPtr m_framebuffer;
        bool m_primaryHitsReady{ false };
    };
}

