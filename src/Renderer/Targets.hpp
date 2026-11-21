#pragma once
#include <glad/gl.h>
namespace rs {
class Targets {
    GLuint fb[2]{}, textures[8]{};
    int width = 0, height = 0, samples = 0;
    void reset();

  public:
    ~Targets() { reset(); }
    void resize(int w, int h, int n);
    void begin();
    void resolve();
    GLuint depth() const { return textures[3]; }
    GLuint normal() const { return textures[5]; }
    GLuint specular() const { return textures[7]; }
    GLuint hdr() const { return textures[2]; }
};
void checkFramebuffer(GLuint f);
} // namespace rs
