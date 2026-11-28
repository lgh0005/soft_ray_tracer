#include "pch.h"
#include "RTBruteForceSkyboxPass.h"
#include "RTBruteForceBus.h"
#include <Rendering/ImageBasedLight.h>

namespace bdt
{
    RTBruteForceSkyboxPass::~RTBruteForceSkyboxPass()
    {
        Shutdown();
    }

    RTBruteForceSkyboxPassUPtr RTBruteForceSkyboxPass::Create()
    {
        RTBruteForceSkyboxPassUPtr result(new RTBruteForceSkyboxPass());
        if (!result->Init()) return nullptr;
        return result;
    }

    bool RTBruteForceSkyboxPass::Init()
    {
        m_sampler = GLSampler::Create();
        m_skyboxBuffer = GLBuffer::Create(sizeof(SkyboxData), nullptr, GL_DYNAMIC_STORAGE_BIT);
        if (!m_sampler || !m_skyboxBuffer) return false;
        m_sampler->SetFilter(GL_LINEAR, GL_LINEAR);
        m_sampler->SetWrap(GL_REPEAT, GL_CLAMP_TO_EDGE);
        m_captureShader = BDT_RESOURCE.LoadComputeShader
        (
            "RT.BruteForce.PrimaryHitMask",
            {{GL_COMPUTE_SHADER, "Assets/Default/Shaders/bdt_rt_brute_force_primary_hit_mask.comp"}}
        );
        m_shader = BDT_RESOURCE.LoadGraphicsShader
        (
            "RT.BruteForce.Skybox",
            {
                {GL_VERTEX_SHADER, "Assets/Default/Shaders/bdt_simple_skybox.vert"},
                {GL_FRAGMENT_SHADER, "Assets/Default/Shaders/bdt_rt_brute_force_skybox.frag"}
            }
        );
        return true;
    }

    bool RTBruteForceSkyboxPass::CapturePrimaryHits(IRenderBus& bus)
    {
        m_primaryHitsReady = false;
        auto& rtBus = static_cast<RTBruteForceBus&>(bus);
        const auto* scene = rtBus.GetRenderScene();
        if (!scene) return false;
        if (!scene->GetImageBasedLight()) return true;
        const auto shader = m_captureShader.Get();
        auto* hits = rtBus.GetHitBuffer();
        const uint32 width = rtBus.GetWidth();
        const uint32 height = rtBus.GetHeight();
        if (!shader || !shader->IsValid() || !hits || width == 0 || height == 0) return false;
        if (static_cast<uint64>(width) * height * sizeof(GPUHit) > hits->GetSize()) return false;

        if (!m_primaryHitTexture || m_primaryHitTexture->GetWidth() != width || m_primaryHitTexture->GetHeight() != height)
        {
            auto texture = RenderTexture2D::Create(width, height, GL_R8UI);
            if (!texture || !texture->IsValid()) return false;
            glTextureParameteri(texture->GetTextureID(), GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(texture->GetTextureID(), GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            m_primaryHitTexture = std::move(texture);
        }

        hits->Bind(static_cast<uint32>(ERTStorageBinding::Hit));
        shader->Bind();
        glBindImageTexture(0, m_primaryHitTexture->GetTextureID(), 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_R8UI);
        shader->Dispatch((width + 7u) / 8u, (height + 7u) / 8u, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT | GL_TEXTURE_FETCH_BARRIER_BIT);
        glBindImageTexture(0, 0, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_R8UI);
        ComputeShader::Unbind();
        m_primaryHitsReady = true;
        return true;
    }

    bool RTBruteForceSkyboxPass::Execute(IRenderBus& bus)
    {
        auto& rtBus = static_cast<RTBruteForceBus&>(bus);
        const auto* scene = rtBus.GetRenderScene();
        if (!scene) return false;
        const auto* environment = scene->GetImageBasedLight();
        if (!environment) return true;
        const auto source = environment->GetSource();
        const auto shader = m_shader.Get();
        auto* hdr = rtBus.GetHDRTexture();
        auto* screen = rtBus.GetRenderScreen();
        if (!source || !source->IsValid() || source->GetTexture()->GetTarget() != GL_TEXTURE_2D ||
            !shader || !shader->IsValid() || !hdr || !hdr->IsValid() || !screen ||
            !m_sampler || !m_skyboxBuffer || !m_primaryHitsReady || !m_primaryHitTexture) return false;
        const uint32 width = rtBus.GetWidth();
        const uint32 height = rtBus.GetHeight();
        if (width == 0 || height == 0 || hdr->GetWidth() != width || hdr->GetHeight() != height ||
            m_primaryHitTexture->GetWidth() != width || m_primaryHitTexture->GetHeight() != height) return false;

        if (!m_framebuffer || m_framebuffer->GetWidth() != width || m_framebuffer->GetHeight() != height)
        {
            auto framebuffer = Framebuffer2D::Create(width, height);
            if (!framebuffer) return false;
            m_framebuffer = std::move(framebuffer);
        }
        if (!m_framebuffer->AttachColor(0, hdr->GetTextureID())) return false;
        m_framebuffer->SetDrawBuffers(1);
        if (!m_framebuffer->IsComplete()) return false;

        SkyboxData data{};
        data.invProjection = glm::inverse(scene->GetCamera().projection);
        data.invViewRotation = mat4(glm::transpose(mat3(scene->GetCamera().view)));
        data.intensity = environment->GetIntensity();
        m_skyboxBuffer->SetData(0, sizeof(data), &data);
        m_skyboxBuffer->BindBase(GL_UNIFORM_BUFFER, static_cast<uint32>(EUniformBinding::ScreenSpace));

        m_framebuffer->Bind();
        glViewport(0, 0, static_cast<GLsizei>(width), static_cast<GLsizei>(height));
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glDisable(GL_BLEND);
        glDisable(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_FRAMEBUFFER_SRGB);
        source->Bind(0);
        m_sampler->Bind(0);
        m_primaryHitTexture->Bind(1);
        GLSampler::Unbind(1);
        shader->Bind();
        screen->ScreenBlit();

        GraphicsShader::Unbind();
        RenderTexture2D::Unbind(0);
        RenderTexture2D::Unbind(1);
        GLSampler::Unbind(0);
        m_framebuffer->Unbind();
        glDepthMask(GL_TRUE);
        return true;
    }

    void RTBruteForceSkyboxPass::Shutdown()
    {
        m_primaryHitsReady = false;
        m_captureShader = {};
        m_shader = {};
        m_framebuffer.reset();
        m_primaryHitTexture.reset();
        m_skyboxBuffer.reset();
        m_sampler.reset();
    }
}
