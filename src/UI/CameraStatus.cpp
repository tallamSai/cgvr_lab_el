#include "Core/PlayOptions.hpp"
#include "UI/CameraStatus.hpp"
#include "Assets/Images.hpp"
#include "Renderer/Program.hpp"
#include <glad/gl.h>
#include <stdexcept>
namespace rs {
CameraStatus::CameraStatus(const std::filesystem::path &root) {
    auto upload = [](const std::filesystem::path &file, unsigned &texture) {
    const auto image = readImage(file, true, false);
    if (image.format != Pixels::Rgba)
        throw std::runtime_error("Expected RGBA camera status atlas");
    glCreateTextures(GL_TEXTURE_2D, 1, &texture);
    glTextureStorage2D(texture, 1, GL_SRGB8_ALPHA8, image.width, image.height);
    glTextureSubImage2D(texture, 0, 0, 0, image.width, image.height, GL_RGBA, GL_UNSIGNED_BYTE,
                        image.bytes.data());
    glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTextureParameteri(texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    upload(root/"assets/ui/camera-status.png", texture);
    upload(root/"assets/ui/thermal-scale.png", thermalScale);
    upload(root/"assets/ui/depth-scale.png", depthScale);
    program = loadProgram(root / "shaders/camera-status.vert", root / "shaders/camera-status.frag");
    glCreateVertexArrays(1, &vao);
}
CameraStatus::~CameraStatus() {
    glDeleteTextures(1, &texture);
    glDeleteTextures(1, &thermalScale);
    glDeleteTextures(1, &depthScale);
    glDeleteVertexArrays(1, &vao);
    glDeleteProgram(program);
}
void CameraStatus::draw(int width, int height, bool captured, bool flying, ViewMode mode) const {
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(program);
    const float scale=PlayOptions::hudScale(width,height);
    glProgramUniform2f(program,0,width/scale,height/scale);
    glProgramUniform1i(program, 1, (captured ? 2 : 0) + (flying ? 0 : 1));
    glBindSampler(0, 0);
    glBindTextureUnit(0, texture);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    if (mode == ViewMode::Thermal || mode == ViewMode::Depth) {
        glProgramUniform1i(program, 1, 4);
        glBindTextureUnit(0, mode == ViewMode::Thermal ? thermalScale : depthScale);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    glBindVertexArray(0);
    glUseProgram(0);
    glDisable(GL_BLEND);
    glDisable(GL_FRAMEBUFFER_SRGB);
}
} // namespace rs
