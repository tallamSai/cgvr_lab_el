#include "UI/EditHud.hpp"
#include "Core/PlayOptions.hpp"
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
    glNamedBufferStorage(buffer, 1024 * sizeof(glm::ivec4), nullptr, GL_DYNAMIC_STORAGE_BIT);
}
EditHud::~EditHud() {
    glDeleteBuffers(1, &buffer);
    glDeleteVertexArrays(1, &vao);
    glDeleteTextures(1, &atlas);
    glDeleteProgram(program);
}
void EditHud::draw(int w, int h, const GeometryLab &lab, bool captured, bool holding, const glm::mat4 &vp,
                   glm::vec3 eye, const PlayOptions &play) const {
    glm::ivec4 glyph[1024];
    int count = 0;
    auto label = [&](int left, int top, const char *s, int color = 0) {
        int x = left;
        for (; *s && count < 1024; ++s) {
            if (*s == '\n') {
                x = left;
                top += 18;
                continue;
            }
            glyph[count++] = {x, top, *s - 32, color};
            x += 10;
        }
    };
    auto panel = [&](int x, int y, int width, int height) {
        glyph[count++] = {x, y, -3, (width << 16) | height};
    };
    if (play.paused) {
        int x = std::max(0, (w - 440) / 2), y = std::max(0, (h - 252) / 2);
        panel(x, y, 440, 252);
        label(x + 16, y + 12, "Paused");
        for (int i = 0; i < 8; ++i) {
            char value[24]{}, item[80];
            if (i == 1)
                std::snprintf(value, sizeof(value), "%.1fx", play.sensitivity);
            if (i == 3)
                std::snprintf(value, sizeof(value), "%.0f", play.fov);
            if (i == 5) {
                if (play.cap)
                    std::snprintf(value, sizeof(value), "%d", play.cap);
                else
                    std::snprintf(value, sizeof(value), "Uncapped");
            }
            const char *v = i == 2   ? (play.invert ? "On" : "Off")
                            : i == 4 ? (play.automatic ? "On" : "Off")
                            : i == 6 ? (play.hints ? "On" : "Off")
                                     : value;
            std::snprintf(item, sizeof(item), "%c %s  %s", play.row == i ? '>' : ' ', PlayOptions::labels[i],
                          v);
            label(x + 16, y + 40 + 20 * i, item, i == play.row ? 1 : 0);
        }
        label(x + 16, y + 215, "Arrows select or adjust   Enter apply");
    } else {
        bool usable = captured && (lab.aimed >= 0 || lab.pressTarget >= 0) && !holding && !lab.editing();
        if (usable) {
            glyph[count++] = {w / 2 - 8, h / 2 - 8, -8, 0};
            const char *prompt = lab.pressTarget >= 0 ? "Press" : lab.canLift ? "Pick up" : "Edit";
            label(w / 2 - int(std::strlen(prompt)) * 5, h / 2 + 12, prompt);
        } else if (captured)
            glyph[count++] = {w / 2 - 1, h / 2 - 1, -1, 0};
        const char *hint = !captured ? "Tab capture mouse"
                           : holding ? "E drop   Click throw"
                           : lab.pressTarget >= 0
                               ? (lab.buttons[lab.pressTarget].pressed ? "Pressed   E release" : "E press")
                           : !lab.editing()
                               ? (lab.aimed >= 0 ? (lab.canLift ? "F edit   E pick up" : "F edit")
                                                 : "Aim at an object   H help")
                           : lab.enteringSize() ? "Enter apply   Esc cancel"
                           : lab.brushing()     ? "Left push   Right pull   Wheel radius   B resize   F done"
                                                : "Drag handle   Wheel resize   F done   H help";
        if(lab.deniedTime>0 && (lab.lastView==ViewMode::Normal || lab.lastView==ViewMode::Wire))hint="Can't reshape this";
        int hintWidth = int(std::strlen(hint)) * 10 + 20;
        panel(std::max(0, (w - hintWidth) / 2), h - 45, hintWidth, 28);
        label(std::max(0, (w - hintWidth) / 2) + 10, h - 39, hint);
        if (lab.editing()) {
            const auto &o = lab.editables()[lab.selectedIndex()];
            auto project = [&](glm::vec3 local) {
                auto clip = vp * glm::vec4(o.position + o.rotation * local, 1);
                if (clip.w <= .05f)
                    return glm::vec2(-16000);
                return glm::clamp(glm::vec2((1 + clip.x / clip.w) * w * .5f, (1 - clip.y / clip.w) * h * .5f),
                                  glm::vec2(-16000), glm::vec2(16000));
            };
            auto line = [&](glm::vec2 a, glm::vec2 b, int color) {
                if (a.x == -16000 || b.x == -16000)
                    return;
                auto d = glm::ivec2(glm::round(b - a));
                glyph[count++] = {int(a.x), int(a.y), -4 - color,
                                  int((unsigned(d.y) << 16) | (unsigned(d.x) & 65535u))};
            };
            for (int k = 0; k < 3; ++k) {
                auto point = project(lab.face(k, lab.faceSign(k, eye)));
                auto &target = lab.socketEntities()[o.socket].spec;
                float actual = o.shape.collider().dimensions()[k], gap = actual - target.dimensions[k];
                int color = std::abs(gap) <= target.tolerance[k] + 1e-6f ? 0
                            : std::abs(gap) <= .020001f                  ? 1
                                                                         : 2;
                line(project(lab.face(k, 0)), point, color);
                if (point.x != -16000) {
                    char measure[48];
                    std::snprintf(measure, sizeof(measure), "%c %.3f / %.3f  %+.0f mm", "XYZ"[k], actual,
                                  target.dimensions[k], gap * 1000);
                    label(glm::clamp(int(point.x) + 8, 2, std::max(2, w - 260)),
                          glm::clamp(int(point.y) + 18 * (k - 1), 98, std::max(98, h - 75)), measure,
                          color + 1);
                }
                line(point - glm::vec2(5, 0), point + glm::vec2(5, 0), color);
                line(point - glm::vec2(0, 5), point + glm::vec2(0, 5), color);
            }
            if (lab.brushing() && lab.hasHit) {
                const auto &hit = lab.hit;
                auto u = glm::normalize(glm::cross(
                    hit.normal, std::abs(hit.normal.y) < .9f ? glm::vec3(0, 1, 0) : glm::vec3(1, 0, 0)));
                auto v = glm::cross(hit.normal, u);
                auto last = project(hit.point + u * lab.radius());
                for (int j = 1; j <= 48; ++j) {
                    float a = 6.2831853f * j / 48;
                    auto next = project(hit.point + lab.radius() * (u * std::cos(a) + v * std::sin(a)));
                    line(last, next, 3);
                    last = next;
                }
            }
            char details[256]{};
            lab.hud(details, sizeof(details));
            int left = std::max(0, w - 535);
            panel(left, 14, 526, 84);
            label(left + 8, 20, details);
        }
        if (lab.help) {
            const char *help =
                "H close help\nWASD move   G fly or walk   Space jump\nTab capture mouse   E pick up or "
                "drop\n1 wire   2 thermal   3 x-ray   4 depth   Q normal\nAim and press F to edit. F again "
                "to finish.\nX Y Z select axis   Wheel resize   T wheel move\nShift 1 mm   Ctrl 10 cm   Alt "
                "free resize\nEnter exact size in m or cm   M cycle shape\nM wheel blend   Shift finer   B "
                "brush\nLeft push   Right pull   Brush wheel radius\nCtrl Z undo   Ctrl Y redo   Esc "
                "pause\nBackspace restores the starting shape and position";
            panel(10, 16, 516, 214);
            label(20, 22, help);
        }
        if (play.hints && play.hint >= 0) {
            const char *tips[] = {"1 to 4 change view   Q returns to normal",
                                  "Drag a face to match the ghost. F when done.",
                                  "Carry to the ghost. E to set down."};
            auto tip = tips[play.hint];
            int width = int(std::strlen(tip)) * 10 + 20;
            panel(std::max(0, (w - width) / 2), h - 80, width, 28);
            label(std::max(0, (w - width) / 2) + 10, h - 74, tip);
        }
    }
    glNamedBufferSubData(buffer, 0, count * sizeof(glyph[0]), glyph);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 7, buffer);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(program);
    glProgramUniform2f(program, 0, float(w), float(h));
    glBindTextureUnit(0, atlas);
    glBindVertexArray(vao);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, count);
    glDisable(GL_BLEND);
}
} // namespace rs
