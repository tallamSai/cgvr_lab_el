#include "UI/EditHud.hpp"
#include "Assets/Images.hpp"
#include "Geometry/GeometryLab.hpp"
#include "Renderer/Program.hpp"
#include <cstring>
#include <glad/gl.h>
namespace rs {
EditHud::EditHud(const std::filesystem::path &root) {
    auto font = readImage(root / "assets/ui/edit-font.png", false, false);
    glCreateTextures(GL_TEXTURE_2D, 1, &atlas);
    glTextureStorage2D(atlas, 1, GL_RGBA8, font.width, font.height);
    glTextureSubImage2D(atlas, 0, 0, 0, font.width, font.height, GL_RGBA, GL_UNSIGNED_BYTE,
                        font.bytes.data());
    glTextureParameteri(atlas, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(atlas, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    program = loadProgram(root / "shaders/edit-hud.vert", root / "shaders/edit-hud.frag");
    glCreateVertexArrays(1, &vao);
    glCreateBuffers(1, &buffer);
    glNamedBufferStorage(buffer, 256 * sizeof(glm::ivec4), nullptr, GL_DYNAMIC_STORAGE_BIT);
}
EditHud::~EditHud() {
    glDeleteBuffers(1, &buffer);
    glDeleteVertexArrays(1, &vao);
    glDeleteTextures(1, &atlas);
    glDeleteProgram(program);
}
void EditHud::draw(int w, int h, const GeometryLab &lab) const {
    // Rectangles use negative IDs. Text uses one resident atlas and one instanced draw.
    char label[220]{};
    lab.hud(label, sizeof(label));
    if (w != lastWidth || h != lastHeight || std::strcmp(label, previous) != 0) {
        glm::ivec4 glyph[256];
        int count = 0;
        glyph[count++] = {w / 2 - 5, h / 2, -1, 0};
        glyph[count++] = {w / 2, h / 2 - 5, -2, 0};
        if (lab.editing()) {
            const int left = std::max(8, w - 542);
            glyph[count++] = {left, 16, -3, 0};
            int x = left + 10, y = 23;
            for (char c : label) {
                if (!c)
                    break;
                if (c == '\n') {
                    x = left + 10;
                    y += 18;
                    continue;
                }
                glyph[count++] = {x, y, (c >= 32 && c < 127 ? int(c) - 32 : 31), 0};
                x += 10;
            }
        }
        glNamedBufferSubData(buffer, 0, count * sizeof(glyph[0]), glyph);
        std::memcpy(previous, label, sizeof(label));
        lastWidth = w;
        lastHeight = h;
        lastCount = count;
    }
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 7, buffer);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(program);
    glProgramUniform2f(program, 0, float(w), float(h));
    glBindTextureUnit(0, atlas);
    glBindVertexArray(vao);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, lastCount);
    glDisable(GL_BLEND);
}
} // namespace rs
