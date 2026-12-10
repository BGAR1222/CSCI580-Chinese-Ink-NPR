/*
AI usage: The initial implementation of this RenderTarget class was
generated with OpenAI ChatGPT. It creates and manages the framebuffer,
color textures, and depth renderbuffer used by Method B, including the
two textures that alternate during ink diffusion. The code was integrated
into the project and tested with the lotus model.
*/

#include "RenderTarget.h"

#include <stdexcept>
#include <string>

RenderTarget::RenderTarget(int width, int height, Kind kind)
    : width(0),
      height(0),
      kind(kind),
      framebuffer(0),
      colorTexture(0),
      toneNoiseTexture(0),
      depthRenderbuffer(0)
{
    Create(width, height);
}

RenderTarget::~RenderTarget()
{
    Destroy();
}

void RenderTarget::Resize(int newWidth, int newHeight)
{
    if (newWidth <= 0 || newHeight <= 0)
        return;

    if (newWidth == width && newHeight == height)
        return;

    Destroy();
    Create(newWidth, newHeight);
}

void RenderTarget::Create(int newWidth, int newHeight)
{
    if (newWidth <= 0 || newHeight <= 0)
        throw std::invalid_argument(
            "RenderTarget dimensions must be positive."
        );

    width = newWidth;
    height = newHeight;

    // Create and bind the framebuffer object.
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);

    const bool isGBuffer = kind == Kind::GBuffer;
    CreateColorAttachment(colorTexture, GL_COLOR_ATTACHMENT0,
                          isGBuffer ? GL_RGBA16F : GL_RG16F, isGBuffer ? GL_RGBA : GL_RG);
    if (isGBuffer)
        CreateColorAttachment(toneNoiseTexture, GL_COLOR_ATTACHMENT1, GL_RGBA16F, GL_RGBA);

    if (isGBuffer)
    {
        glGenRenderbuffers(1, &depthRenderbuffer);
        glBindRenderbuffer(GL_RENDERBUFFER, depthRenderbuffer);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, width, height);
        glFramebufferRenderbuffer(
            GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depthRenderbuffer
        );
    }

    const GLenum drawAttachments[] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(isGBuffer ? 2 : 1, drawAttachments);

    const GLenum status =
        glCheckFramebufferStatus(GL_FRAMEBUFFER);

    // Stop using the new objects before checking for failure.
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    if (status != GL_FRAMEBUFFER_COMPLETE)
    {
        const std::string message =
            "Framebuffer is incomplete. Status: " +
            std::to_string(
                static_cast<unsigned int>(status)
            );

        Destroy();
        throw std::runtime_error(message);
    }
}

void RenderTarget::CreateColorAttachment(
    GLuint& texture, GLenum attachment, GLint storage, GLenum format) const
{
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, storage, width, height, 0, format, GL_FLOAT, nullptr);

    // Geometry data and ink layers are sampled one pixel at a time.
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_2D, texture, 0);
}

void RenderTarget::Destroy()
{
    if (depthRenderbuffer != 0)
    {
        glDeleteRenderbuffers(
            1,
            &depthRenderbuffer
        );

        depthRenderbuffer = 0;
    }

    if (colorTexture != 0)
    {
        glDeleteTextures(
            1,
            &colorTexture
        );

        colorTexture = 0;
    }

    if (toneNoiseTexture != 0)
    {
        glDeleteTextures(1, &toneNoiseTexture);
        toneNoiseTexture = 0;
    }

    if (framebuffer != 0)
    {
        glDeleteFramebuffers(
            1,
            &framebuffer
        );

        framebuffer = 0;
    }

    width = 0;
    height = 0;
}

void RenderTarget::BindForWriting() const
{
    glBindFramebuffer(
        GL_FRAMEBUFFER,
        framebuffer
    );

    glViewport(
        0,
        0,
        width,
        height
    );
}

void RenderTarget::BindColorTexture(
    GLenum textureUnit
) const
{
    glActiveTexture(textureUnit);
    glBindTexture(
        GL_TEXTURE_2D,
        colorTexture
    );
}

void RenderTarget::BindDefault()
{
    glBindFramebuffer(
        GL_FRAMEBUFFER,
        0
    );
}

void RenderTarget::BindToneNoiseTexture(GLenum textureUnit) const
{
    glActiveTexture(textureUnit);
    glBindTexture(GL_TEXTURE_2D, toneNoiseTexture);
}

GLuint RenderTarget::GetFramebuffer() const
{
    return framebuffer;
}

GLuint RenderTarget::GetColorTexture() const
{
    return colorTexture;
}

int RenderTarget::GetWidth() const
{
    return width;
}

int RenderTarget::GetHeight() const
{
    return height;
}
