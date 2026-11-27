#include "pch.h"
#include "RTProgressiveReference.h"
#include "InstanceManager.h"
#include "RayTracing.h"
#include <Rendering/RenderScene.h>
#include <Rendering/RenderTexture2D.h>
#include <Rendering/ImageBasedLight.h>
#include <Resources/Material.h>
#include <Resources/ResourceManager.h>
#include <Resources/ComputeShader.h>
#include <Core/GLTexture2D.h>
#include <cmath>

namespace bdt
{
    RTProgressiveReference::RTProgressiveReference() = default;
    RTProgressiveReference::~RTProgressiveReference() { Shutdown(); }

    RTProgressiveReferenceUPtr RTProgressiveReference::Create()
    {
        RTProgressiveReferenceUPtr result(new RTProgressiveReference());
        if (!result->Init()) return nullptr;
        return result;
    }

    bool RTProgressiveReference::Init()
    {
        m_shader = BDT_RESOURCE.LoadComputeShader("RT.BVH.Reference.Mean",
            {{GL_COMPUTE_SHADER, "Assets/Default/Shaders/bdt_rt_bvh_progressive_reference.comp"}});
        return true;
    }

    List<uint32> RTProgressiveReference::GetSceneState(const RenderScene& scene, const RTRenderSettings& settings, uint64 geometryRevision)
    {
        List<uint32> state;
        auto scalar = [&](float v) { state.push_back(glm::floatBitsToUint(v)); };
        auto vector = [&](const vec4& v) { for (uint32 i = 0; i < 4; ++i) scalar(v[i]); };
        auto matrix = [&](const mat4& v) { for (uint32 i = 0; i < 4; ++i) vector(v[i]); };
        auto pointer = [&](const void* p)
        {
            const uint64 value = reinterpret_cast<uintptr_t>(p);
            state.push_back(static_cast<uint32>(value));
            state.push_back(static_cast<uint32>(value >> 32));
        };
        matrix(scene.GetCamera().viewProjection);
        matrix(scene.GetCamera().view);
        matrix(scene.GetCamera().projection);
        vector(scene.GetCamera().position);
        scalar(scene.GetCamera().nearPlane);
        scalar(scene.GetCamera().farPlane);
        scalar(scene.GetCamera().viewportSize.x);
        scalar(scene.GetCamera().viewportSize.y);
        state.push_back(static_cast<uint32>(geometryRevision));
        state.push_back(static_cast<uint32>(geometryRevision >> 32));
        const uint64 materialRevision = BDT_INSTANCE.GetMaterialRevision();
        state.push_back(static_cast<uint32>(materialRevision));
        state.push_back(static_cast<uint32>(materialRevision >> 32));
        state.insert(state.end(), {settings.maxBounces, settings.maxAreaSampleCount, settings.traceResolutionDivisor,
            settings.environmentEnabled, settings.iblEnabled, settings.iblSampleCount, settings.iblSamplingMode});
        scalar(settings.iblIntensity);
        scalar(settings.environmentRotation);
        const auto* environment = scene.GetImageBasedLight();
        pointer(environment);
        if (environment)
        {
            scalar(environment->GetIntensity());
            pointer(environment->GetSource().get());
        }
        state.push_back(BDT_INSTANCE.GetInstanceCount());
        for (const auto& instance : BDT_INSTANCE.GetInstances())
        {
            matrix(instance.worldMatrix);
            state.insert(state.end(), {instance.meshIndex, instance.materialIndex, instance.boneOffset, instance.boneCount,
                instance.skinnedVertexOffset, instance.blasBoundsOffset});
        }
        for (const auto& bone : BDT_INSTANCE.GetBoneMatrices()) matrix(bone);
        for (const RenderObject* object : BDT_INSTANCE.GetInstanceSources())
        {
            pointer(object);
            if (!object) continue;
            pointer(object->GetMesh().get());
            const auto material = object->GetMaterial().Get();
            pointer(material.get());
            if (!material) continue;
            const auto& desc = material->GetDesc();
            vector(desc.albedoFactor);
            vector(vec4(desc.emissiveFactor, desc.emissionStrength));
            scalar(desc.metallicFactor); scalar(desc.roughnessFactor); scalar(desc.ior); scalar(desc.transmission);
            const auto& textures = material->GetTextures();
            for (const auto* handle : {&textures.albedo, &textures.normal, &textures.ao, &textures.roughness,
                &textures.emission, &textures.metallic, &textures.specular})
            {
                const auto image = handle->Get();
                pointer(image.get());
                state.push_back(image && image->GetTexture() ? image->GetTexture()->GetTextureID() : 0u);
            }
        }
        state.push_back(static_cast<uint32>(scene.GetLights().size()));
        for (const auto& light : scene.GetLights())
        {
            vector(light.position); vector(light.direction); vector(light.color);
            scalar(light.intensity); scalar(light.range); scalar(light.innerConeAngle); scalar(light.outerConeAngle);
            state.push_back(light.type);
            scalar(light.attenuationConstant); scalar(light.attenuationLinear); scalar(light.attenuationQuadratic);
            vector(light.areaRight); vector(light.areaUp); vector(light.areaSize);
            state.push_back(light.lightFlags);
        }
        return state;
    }

    bool RTProgressiveReference::Prepare(const RenderScene& scene, const RTRenderSettings& settings, uint32 width, uint32 height, uint64 geometryRevision)
    {
        if (width == 0 || height == 0 || settings.denoiseEnabled || settings.visualize) return false;
        if (!m_mean || width != m_mean->GetWidth() || height != m_mean->GetHeight())
        {
            auto mean = RenderTexture2D::Create(width, height, GL_RGBA32F);
            auto compensation = RenderTexture2D::Create(width, height, GL_RGBA32F);
            if (!mean || !compensation) return false;
            m_mean = std::move(mean);
            m_compensation = std::move(compensation);
            Reset();
        }
        auto state = GetSceneState(scene, settings, geometryRevision);
        if (state != m_sceneState) Reset();
        m_sceneState = std::move(state);
        m_settings = settings;
        return true;
    }

    bool RTProgressiveReference::Accumulate(const RenderTexture2D& currentFrame)
    {
        const auto shader = m_shader.Get();
        if (!shader || !shader->IsValid() || !m_mean || !m_compensation) return false;
        if (currentFrame.GetWidth() != m_mean->GetWidth() || currentFrame.GetHeight() != m_mean->GetHeight()) return false;
        if (m_program != shader->GetProgramID())
        {
            m_program = shader->GetProgramID();
            m_sampleLocation = glGetUniformLocation(m_program, "frameSampleCount");
            Reset();
        }
        if (m_sampleLocation < 0 || m_samples >= (1u << 24)) return false;
        shader->Bind();
        glUniform1ui(m_sampleLocation, m_samples + 1u);
        glBindImageTexture(0, currentFrame.GetTextureID(), 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA32F);
        glBindImageTexture(1, m_mean->GetTextureID(), 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA32F);
        glBindImageTexture(2, m_compensation->GetTextureID(), 0, GL_FALSE, 0, GL_READ_WRITE, GL_RGBA32F);
        shader->Dispatch((m_mean->GetWidth() + 7u) / 8u, (m_mean->GetHeight() + 7u) / 8u, 1);
        glMemoryBarrier(GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT | GL_TEXTURE_UPDATE_BARRIER_BIT);
        for (uint32 unit = 0; unit < 3; ++unit) glBindImageTexture(unit, 0, 0, GL_FALSE, 0, GL_READ_ONLY, GL_RGBA32F);
        ComputeShader::Unbind();
        ++m_samples;
        return true;
    }

    void RTProgressiveReference::Reset() { m_samples = 0; }
    uint32 RTProgressiveReference::GetAccumulatedSamples() const { return m_samples; }
    RenderTexture2D* RTProgressiveReference::GetMeanTexture() const { return m_samples ? m_mean.get() : nullptr; }

    bool RTProgressiveReference::CaptureLinearHDR(const String& path) const
    {
        if (!GetMeanTexture()) return false;
        const uint64 pixels = static_cast<uint64>(m_mean->GetWidth()) * m_mean->GetHeight();
        if (pixels > MaxValue<uint32> / sizeof(vec4)) return false;
        List<vec4> values(static_cast<usize>(pixels));
        List<vec4> compensation(static_cast<usize>(pixels));
        glMemoryBarrier(GL_TEXTURE_UPDATE_BARRIER_BIT);
        glGetTextureImage(m_mean->GetTextureID(), 0, GL_RGBA, GL_FLOAT, static_cast<uint32>(pixels * sizeof(vec4)), values.data());
        glGetTextureImage(m_compensation->GetTextureID(), 0, GL_RGBA, GL_FLOAT, static_cast<uint32>(pixels * sizeof(vec4)), compensation.data());
        List<float> variance(static_cast<usize>(pixels));
        uint64 invalid = 0;
        for (usize i = 0; i < values.size(); ++i)
        {
            const auto& v = values[i];
            variance[i] = compensation[i].w / static_cast<float>(glm::max(1u, m_samples - 1u));
            if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z) || v.w < 0.0f || !std::isfinite(variance[i])) ++invalid;
        }
        OutputFileStream raw(path, std::ios::binary);
        raw.write(reinterpret_cast<const char*>(values.data()), static_cast<std::streamsize>(pixels * sizeof(vec4)));
        OutputFileStream varianceFile(path + ".variance.bin", std::ios::binary);
        varianceFile.write(reinterpret_cast<const char*>(variance.data()), static_cast<std::streamsize>(pixels * sizeof(float)));
        OutputFileStream metadata(path + ".json");
        metadata << "{\"width\":" << m_mean->GetWidth() << ",\"height\":" << m_mean->GetHeight()
            << ",\"channels\":4,\"strideBytes\":16,\"type\":\"little-endian float32\",\"colorSpace\":\"linear HDR\","
            << "\"origin\":\"bottom-left\",\"frameSampleCount\":" << m_samples
            << ",\"samplesPerFrame\":1,\"invalidPixels\":" << invalid << ",\"alpha\":\"sample count; -1 invalid\","
            << "\"maxBounces\":" << m_settings.maxBounces << ",\"areaSamples\":" << m_settings.maxAreaSampleCount
            << ",\"iblSamples\":" << m_settings.iblSampleCount << ",\"iblSamplingMode\":" << m_settings.iblSamplingMode
            << ",\"varianceSidecar\":\".variance.bin: float32 luminance sample variance, one channel, stride 4\"}";
        return raw.good() && varianceFile.good() && metadata.good() && invalid == 0;
    }

    void RTProgressiveReference::Shutdown()
    {
        m_mean.reset(); m_compensation.reset(); m_shader = {};
        m_sceneState.clear(); m_samples = m_program = 0; m_sampleLocation = -1;
    }
}
