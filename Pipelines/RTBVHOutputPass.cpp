#include "pch.h"
#include "RTBVHOutputPass.h"
#include "RTBVHBus.h"

namespace bdt
{
    RTBVHOutputPass::RTBVHOutputPass() = default;

    RTBVHOutputPass::~RTBVHOutputPass()
    {
        Shutdown();
    }

    RTBVHOutputPassUPtr RTBVHOutputPass::Create()
    {
        RTBVHOutputPassUPtr result(new RTBVHOutputPass());
        if (!result->Init()) return nullptr;
        return result;
    }

    bool RTBVHOutputPass::Init()
    {
        glCreateFramebuffers(1, &m_readFramebuffer);
        if (m_readFramebuffer == 0) return false;
        return true;
    }

    bool RTBVHOutputPass::Execute(IRenderBus& bus)
    {
        auto& rtBus = static_cast<RTBVHBus&>(bus);

        // 1. Render Target 확인
        auto* outputTexture = rtBus.GetOutputTexture();
        auto* screen = rtBus.GetRenderScreen();

        if (!outputTexture || !screen)
            return false;

        if (!outputTexture->IsValid() || m_readFramebuffer == 0)
            return false;

        const uint32 width = rtBus.GetWidth();
        const uint32 height = rtBus.GetHeight();

        if (width == 0 || height == 0)
            return false;

        // 2. Output Texture를 Read Framebuffer에 연결
        glNamedFramebufferTexture
        (
            m_readFramebuffer,
            GL_COLOR_ATTACHMENT0,
            outputTexture->GetTextureID(),
            0
        );

        glNamedFramebufferReadBuffer
        (
            m_readFramebuffer,
            GL_COLOR_ATTACHMENT0
        );

        // 3. Framebuffer 상태 확인
        if (glCheckNamedFramebufferStatus(m_readFramebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            return false;

        // 4. 기본 Framebuffer로 복사
        glDisable(GL_SCISSOR_TEST);
        glDisable(GL_FRAMEBUFFER_SRGB);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glBlitNamedFramebuffer
        (
            m_readFramebuffer,
            0,
            0, 0,
            static_cast<GLint>(width),
            static_cast<GLint>(height),
            0, 0,
            static_cast<GLint>(BDT_WINDOW.GetFramebufferWidth()),
            static_cast<GLint>(BDT_WINDOW.GetFramebufferHeight()),
            GL_COLOR_BUFFER_BIT,
            GL_NEAREST
        );

        return true;
    }

    void RTBVHOutputPass::Shutdown()
    {
        if (m_readFramebuffer != 0)
        {
            glDeleteFramebuffers(1, &m_readFramebuffer);
            m_readFramebuffer = 0;
        }
    }
}
