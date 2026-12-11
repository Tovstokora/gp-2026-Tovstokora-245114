#ifndef OPENGLGP_PROJECT_GLSHADOWMAP_H
#define OPENGLGP_PROJECT_GLSHADOWMAP_H

#include <glad/glad.h>
#include <stdexcept>

namespace openglgp::project::gl
{
    class GLShadowMap
    {
    public:
        GLShadowMap() = default;

        ~GLShadowMap()
        {
            release();
        }

        GLShadowMap(const GLShadowMap&) = delete;
        GLShadowMap& operator=(const GLShadowMap&) = delete;

        void resize(int size)
        {
            if (size <= 0)
                throw std::runtime_error("Invalid shadow map size.");

            if (size == m_size) return;

            release();

            glCreateTextures(GL_TEXTURE_2D, 1, &m_texture);

            glTextureStorage2D(
                m_texture,
                1,
                GL_DEPTH_COMPONENT24,
                size,
                size);

            glTextureParameteri(
                m_texture, GL_TEXTURE_MIN_FILTER, GL_NEAREST);

            glTextureParameteri(
                m_texture, GL_TEXTURE_MAG_FILTER, GL_NEAREST);

            glTextureParameteri(
                m_texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);

            glTextureParameteri(
                m_texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);

            const float border[] = { 1.0f, 1.0f, 1.0f, 1.0f };

            glTextureParameterfv(
                m_texture, GL_TEXTURE_BORDER_COLOR, border);
            glTextureParameteri(
                m_texture, GL_TEXTURE_SWIZZLE_G, GL_RED);

            glTextureParameteri(
                m_texture, GL_TEXTURE_SWIZZLE_B, GL_RED);

            glCreateFramebuffers(1, &m_framebuffer);

            glNamedFramebufferTexture(
                m_framebuffer,
                GL_DEPTH_ATTACHMENT,
                m_texture,
                0);

            glNamedFramebufferDrawBuffer(m_framebuffer, GL_NONE);
            glNamedFramebufferReadBuffer(m_framebuffer, GL_NONE);

            if (glCheckNamedFramebufferStatus(
                m_framebuffer,
                GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            {
                release();

                throw std::runtime_error(
                    "Shadow framebuffer is incomplete.");
            }

            glObjectLabel(
                GL_TEXTURE, m_texture, -1, "shadow.depth");

            glObjectLabel(
                GL_FRAMEBUFFER, m_framebuffer, -1, "shadow.FBO");

            m_size = size;
        }

        GLuint texture() const
        {
            return m_texture;
        }

        GLuint framebuffer() const
        {
            return m_framebuffer;
        }

        int size() const
        {
            return m_size;
        }

    private:
        void release()
        {
            if (m_framebuffer)
                glDeleteFramebuffers(1, &m_framebuffer);

            if (m_texture)
                glDeleteTextures(1, &m_texture);

            m_framebuffer = 0;
            m_texture = 0;
            m_size = 0;
        }

        GLuint m_texture = 0;
        GLuint m_framebuffer = 0;
        int m_size = 0;
    };
}

#endif