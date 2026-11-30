#pragma once
#include <filesystem>
#include <glad/gl.h>
namespace rs {
class Targets {
    bool xrayActive = false;
    GLuint stencilDepth{}, fb{},resolver{}, textures[8]{};
    int width = 0, height = 0, samples = 0;
    void reset();

  public:
    explicit Targets(const std::filesystem::path& shaders);
    ~Targets() { reset();glDeleteProgram(resolver); }
    void resize(int w, int h, int n);
    void begin(bool xray = false);
    void resolve();
    GLuint depth() const { return !samples && xrayActive?stencilDepth:textures[3]; }
    GLuint normal() const { return textures[5]; }
    GLuint specular() const { return textures[7]; }
    GLuint hdr() const { return textures[2]; }
};
void checkFramebuffer(GLuint f);
} // namespace rs
