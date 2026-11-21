#pragma once
#include <glad/gl.h>
namespace rs {
class Targets {
    GLuint fb[2]{}, textures[3]{};
    int width = 0, height = 0, samples = 0;
    void reset();

  public:
    ~Targets() { reset(); }
    void resize(int w, int h, int n);
    void begin();
    void resolve();
    GLuint hdr() const { return textures[2]; }
};
void checkFramebuffer(GLuint f);
} // namespace rs
