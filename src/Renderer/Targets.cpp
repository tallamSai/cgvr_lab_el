#include "Renderer/Targets.hpp"
#include <stdexcept>
namespace rs {
void checkFramebuffer(GLuint f) {
    if (glCheckNamedFramebufferStatus(f, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Incomplete renderer framebuffer");
}
void Targets::reset() {
    glDeleteTextures(8, textures);
    glDeleteFramebuffers(2, fb);
}
void Targets::resize(int w, int h, int n) {
    if (w == width && h == height && n == samples)
        return;
    reset();
    width = w;
    height = h;
    samples = n;
    glCreateFramebuffers(2, fb);
    // Even the one-sample preset uses the same resolve path and linear float formats.
    glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 2, textures);
    glTextureStorage2DMultisample(textures[0], n, GL_RGBA16F, w, h, GL_TRUE);
    glTextureStorage2DMultisample(textures[1], n, GL_DEPTH_COMPONENT32F, w, h, GL_TRUE);
    glCreateTextures(GL_TEXTURE_2D, 1, &textures[2]);
    glTextureStorage2D(textures[2], 1, GL_RGBA16F, w, h);
    glTextureParameteri(textures[2], GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glNamedFramebufferTexture(fb[0], GL_COLOR_ATTACHMENT0, textures[0], 0);
    glNamedFramebufferTexture(fb[0], GL_DEPTH_ATTACHMENT, textures[1], 0);
    glNamedFramebufferTexture(fb[1], GL_COLOR_ATTACHMENT0, textures[2], 0);
    glCreateTextures(GL_TEXTURE_2D, 1, &textures[3]);
    glTextureStorage2D(textures[3], 1, GL_DEPTH_COMPONENT32F, w, h);
    glTextureParameteri(textures[3], GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTextureParameteri(textures[3], GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glNamedFramebufferTexture(fb[1], GL_DEPTH_ATTACHMENT, textures[3], 0);
    for (int i = 0; i < 2; ++i) {
        auto &ms = textures[4 + 2 * i];
        auto &dst = textures[5 + 2 * i];
        glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &ms);
        glTextureStorage2DMultisample(ms, n, GL_RGBA16F, w, h, GL_TRUE);
        glCreateTextures(GL_TEXTURE_2D, 1, &dst);
        glTextureStorage2D(dst, 1, GL_RGBA16F, w, h);
        glTextureParameteri(dst, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(dst, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glNamedFramebufferTexture(fb[0], GL_COLOR_ATTACHMENT1 + i, ms, 0);
        glNamedFramebufferTexture(fb[1], GL_COLOR_ATTACHMENT1 + i, dst, 0);
    }
    GLenum buffers[] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
    glNamedFramebufferDrawBuffers(fb[0], 3, buffers);
    for (auto f : fb)
        checkFramebuffer(f);
}
void Targets::begin() {
    glBindFramebuffer(GL_FRAMEBUFFER, fb[0]);
    glViewport(0, 0, width, height);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_GREATER);
    glClearDepth(0.);
    glClearColor(.013f, .018f, .025f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}
void Targets::resolve() {
    for (int i = 0; i < 3; ++i) {
        glNamedFramebufferReadBuffer(fb[0], GL_COLOR_ATTACHMENT0 + i);
        glNamedFramebufferDrawBuffer(fb[1], GL_COLOR_ATTACHMENT0 + i);
        glBlitNamedFramebuffer(fb[0], fb[1], 0, 0, width, height, 0, 0, width, height,
                               GL_COLOR_BUFFER_BIT | (i == 0 ? GL_DEPTH_BUFFER_BIT : 0), GL_NEAREST);
    }
}
} // namespace rs
