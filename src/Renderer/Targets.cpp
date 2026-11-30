#include "Renderer/Targets.hpp"
#include "Renderer/Program.hpp"
#include <stdexcept>
namespace rs {
void checkFramebuffer(GLuint f) {
    if (glCheckNamedFramebufferStatus(f, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        throw std::runtime_error("Incomplete renderer framebuffer");
}
Targets::Targets(const std::filesystem::path& shaders):resolver(loadCompute(shaders/"resolve.comp")){}
void Targets::reset() {
    glDeleteTextures(1, &stencilDepth);
    glDeleteTextures(8, textures);
    for(auto &texture:textures)texture=0;
    stencilDepth=0;
    glDeleteFramebuffers(1, &fb);
}
void Targets::resize(int w, int h, int n) {
    if (w == width && h == height && n == samples)
        return;
    reset();
    width = w;
    height = h;
    samples = n;
    glCreateFramebuffers(1, &fb);
    // Direct single-sample MRTs can be sampled by post after detaching the draw FBO.
    // Depth and all three colour outputs refer to the same surface at silhouettes.
    if(!n){
        const GLenum formats[]={GL_RGBA16F,GL_DEPTH_COMPONENT32F,GL_RGBA16F,GL_RGBA16F};
        const int slots[]={2,3,5,7};
        const GLenum attachments[]={GL_COLOR_ATTACHMENT0,GL_DEPTH_ATTACHMENT,GL_COLOR_ATTACHMENT1,GL_COLOR_ATTACHMENT2};
        for(int i=0;i<4;++i){
            auto &tex=textures[slots[i]];
            glCreateTextures(GL_TEXTURE_2D,1,&tex);
            glTextureStorage2D(tex,1,formats[i],w,h);
            glTextureParameteri(tex,GL_TEXTURE_MIN_FILTER,i==0?GL_LINEAR:GL_NEAREST);
            glTextureParameteri(tex,GL_TEXTURE_MAG_FILTER,i==0?GL_LINEAR:GL_NEAREST);
            glTextureParameteri(tex,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTextureParameteri(tex,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
            glNamedFramebufferTexture(fb,attachments[i],tex,0);
        }
        glCreateTextures(GL_TEXTURE_2D,1,&stencilDepth);
        glTextureStorage2D(stencilDepth,1,GL_DEPTH32F_STENCIL8,w,h);
        glTextureParameteri(stencilDepth,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTextureParameteri(stencilDepth,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        xrayActive=false;
        const GLenum buffers[]={GL_COLOR_ATTACHMENT0,GL_COLOR_ATTACHMENT1,GL_COLOR_ATTACHMENT2};
        glNamedFramebufferDrawBuffers(fb,3,buffers);checkFramebuffer(fb);return;
    }
    // Even the one-sample preset uses the same resolve path and linear float formats.
    glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 2, textures);
    glTextureStorage2DMultisample(textures[0], n, GL_RGBA16F, w, h, GL_TRUE);
    xrayActive = false;
    glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &stencilDepth);
    glTextureStorage2DMultisample(stencilDepth, n, GL_DEPTH32F_STENCIL8, w, h, GL_TRUE);
    glTextureStorage2DMultisample(textures[1], n, GL_DEPTH_COMPONENT32F, w, h, GL_TRUE);
    glCreateTextures(GL_TEXTURE_2D, 1, &textures[2]);
    glTextureStorage2D(textures[2], 1, GL_RGBA16F, w, h);
    glTextureParameteri(textures[2], GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glNamedFramebufferTexture(fb, GL_COLOR_ATTACHMENT0, textures[0], 0);
    glNamedFramebufferTexture(fb, GL_DEPTH_ATTACHMENT, textures[1], 0);
    glCreateTextures(GL_TEXTURE_2D, 1, &textures[3]);
    glTextureStorage2D(textures[3], 1, GL_R32F, w, h);
    glTextureParameteri(textures[3], GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTextureParameteri(textures[3], GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    for (int i = 0; i < 2; ++i) {
        auto &ms = textures[4 + 2 * i];
        auto &dst = textures[5 + 2 * i];
        glCreateTextures(GL_TEXTURE_2D_MULTISAMPLE, 1, &ms);
        glTextureStorage2DMultisample(ms, n, GL_RGBA16F, w, h, GL_TRUE);
        glCreateTextures(GL_TEXTURE_2D, 1, &dst);
        glTextureStorage2D(dst, 1, GL_RGBA16F, w, h);
        glTextureParameteri(dst, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(dst, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glNamedFramebufferTexture(fb, GL_COLOR_ATTACHMENT1 + i, ms, 0);
    }
    for (GLuint texture : {textures[2], textures[3], textures[5], textures[7]}) {
        glTextureParameteri(texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    }
    GLenum buffers[] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
    glNamedFramebufferDrawBuffers(fb, 3, buffers);
    checkFramebuffer(fb);
}
void Targets::begin(bool xray) {
    if (xray != xrayActive) {
        glNamedFramebufferTexture(fb, GL_STENCIL_ATTACHMENT, xray ? stencilDepth : 0, 0);
        glNamedFramebufferTexture(fb, GL_DEPTH_ATTACHMENT, xray ? stencilDepth : (samples?textures[1]:textures[3]), 0);
        xrayActive = xray;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
    glViewport(0, 0, width, height);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_GREATER);
    glClearDepth(0.);
    glClearColor(.013f, .018f, .025f, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}
void Targets::resolve(){
    if(!samples){glBindFramebuffer(GL_FRAMEBUFFER,0);return;}
    const GLuint source[]={textures[0],xrayActive ? stencilDepth : textures[1],textures[4],textures[6]};
    glBindTextures(0,4,source);glUseProgram(resolver);
    const GLuint dest[]={textures[2],textures[3],textures[5],textures[7]};
    for(int i=0;i<4;i++)glBindImageTexture(i,dest[i],0,GL_FALSE,0,GL_WRITE_ONLY,i==1?GL_R32F:GL_RGBA16F);
    glDispatchCompute((width+7)/8,(height+7)/8,1);
    glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
}
} // namespace rs
