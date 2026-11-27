#pragma once
#include "RTUniforms.h"
#include <Resources/ResourceHandle.h>

namespace bdt
{
    class RenderScene;
    class ComputeShader;
    BDT_CLASS_PTR(RenderTexture2D)
    BDT_CLASS_PTR(RTProgressiveReference)

    enum class ERTRenderMode : uint32
    {
        RealTime,
        ProgressiveReference
    };

    //[수정] Static inter-frame reference; independent of path accumulation and temporal denoising.
    class RTProgressiveReference
    {
        BDT_DISABLE_COPY(RTProgressiveReference)
        BDT_DISABLE_MOVE(RTProgressiveReference)
    public:
        ~RTProgressiveReference();
        static RTProgressiveReferenceUPtr Create();
        bool Prepare(const RenderScene& scene, const RTRenderSettings& settings, uint32 width, uint32 height, uint64 geometryRevision);
        bool Accumulate(const RenderTexture2D& currentFrame);
        void Reset();
        void Shutdown();
        uint32 GetAccumulatedSamples() const;
        RenderTexture2D* GetMeanTexture() const;
        bool CaptureLinearHDR(const String& path) const;

    private:
        RTProgressiveReference();
        bool Init();
        static List<uint32> GetSceneState(const RenderScene& scene, const RTRenderSettings& settings, uint64 geometryRevision);
        ResourceHandle<ComputeShader> m_shader;
        RenderTexture2DUPtr m_mean;
        RenderTexture2DUPtr m_compensation;
        List<uint32> m_sceneState;
        uint32 m_samples{ 0 };
        uint32 m_program{ 0 };
        int32 m_sampleLocation{ -1 };
        RTRenderSettings m_settings{};
    };
}
