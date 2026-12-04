#include "UI/EditHud.hpp"
#include "Puzzle/Campaign.hpp"
#include <GLFW/glfw3.h>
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
    const float scale=PlayOptions::hudScale(w,h);
    w=int(w/scale);h=int(h/scale);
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
    if(play.loading){
        glyph[count++]={0,0,-9,225};
        label(w/2-65,h/2-16,"REALITY SHIFT",1);
        label(w/2-115,h/2+12,"Preparing chamber systems");
    }else if(play.paused && (play.page==PlayOptions::Page::Ending || play.page==PlayOptions::Page::Credits)){
        glyph[count++]={0,0,-9,211};
        int x=(w-play.menuWidth)/2,y=play.menuY(h),top=y-180;
        if(play.page==PlayOptions::Page::Ending){
            label(x+24,top,"YOU ESCAPED",1);
            unsigned seconds=unsigned(play.result.seconds);
            char text[64];std::snprintf(text,sizeof(text),"Time taken     %u min %02u sec",seconds/60,seconds%60);
            label(x+24,top+44,text);
            std::snprintf(text,sizeof(text),"Hints used     %u",play.result.hints);label(x+24,top+69,text);
            std::snprintf(text,sizeof(text),"Reshapes       %u",play.result.reshapes);label(x+24,top+94,text);
        }else{
            label(x-50,top-36,"CREDITS",1);
            const char *lines[]={"Reality Shift   /   Environment and hardware","Quaternius   /   Modular Sci-Fi MegaKit (CC0)",
                "ambientCG   /   Lennart Demes (CC0)","Poly Haven (CC0)   /   Rob Tuytel, Charlotte Baglioni,",
                "Dimitrios Savva, Jarod Guest and Sergej Majboroda","C++17 / OpenGL / GLSL / GLFW / GLAD / GLM",
                "Assimp / stb / Jolt / miniaudio / Dear ImGui","CMake / Ninja / MSVC / Python"};
            for(int k=0;k<8;++k)label(x-50,top-4+23*k,lines[k]);
        }
        for(int i=0;i<play.rows();++i){panel(x,y+50+i*play.rowHeight,play.menuWidth,22);
            label(x+16,y+53+i*play.rowHeight,play.rowName(i),i==play.row?1:0);}
    }else if(play.paused){
        int x=(w-play.menuWidth)/2,y=play.menuY(h);
        panel(x,y,play.menuWidth,play.rows()*play.rowHeight+98);
        label(x+22,y+17,play.page==PlayOptions::Page::Main?"REALITY SHIFT":play.page==PlayOptions::Page::Pause?"PAUSED":"SETTINGS",1);
        for(int i=0;i<play.rows();++i){
            char value[32]{};play.rowValue(i,value,sizeof(value));
            if(i==play.row)label(x+12,y+54+i*play.rowHeight,">",1);
            label(x+32,y+54+i*play.rowHeight,play.rowName(i),i==play.row?1:0);
            label(x+play.menuWidth-int(std::strlen(value))*10-20,y+54+i*play.rowHeight,value);
        }
        label(x+22,y+play.rows()*play.rowHeight+68,"Arrows / Enter     Click to select");
    }else {
        const char *prompt=lab.usePrompt();
        bool usable=captured && !lab.editing() && ((holding && lab.canInsert) || (!holding && prompt[0]));
        if(usable){
            glyph[count++]={w/2-8,h/2-8,-8,0};
            char command[32];
            std::snprintf(command,sizeof(command),"%s%s",std::strcmp(prompt,"Locked")==0?"":"E  ",prompt);
            label(w/2-int(std::strlen(command))*5,h/2+12,command);
            auto hint=lab.discoveredHint();
            if(hint[0])label(w/2-int(std::strlen(hint))*5,h/2+32,hint);
        }else if(captured)glyph[count++]={w/2-1,h/2-1,-1,0};
        const char *hint=!captured?(holding && lab.bridgePreview>=0?(lab.canInsert?"E seat bridge   Tab capture":"Tab capture to aim at dock"):"Tab capture mouse")
                         : lab.editing()?lab.toolHint()
                         : holding && lab.bridgePreview>=0?(lab.canInsert?"R rotate 90   E seat bridge":"R rotate 90   E drop   Aim at dock")
                         : holding?(lab.canInsert?"E insert":lab.developer?"E drop   Click throw":"Wheel distance   E drop")
                         : lab.pressTarget>=0?"E interact"
                         : lab.editableAim()?(lab.canLift?"F reshape   E take":"F reshape")
                         : lab.canLift && lab.aimed>=0?"E take":"H help";
        if(lab.deniedTime>0 && (lab.lastView==ViewMode::Normal || lab.lastView==ViewMode::Wire))hint="Can't reshape this";
        int hintWidth = int(std::strlen(hint)) * 10 + 20;
        if(play.hints)panel(std::max(0, (w - hintWidth) / 2), h - 45, hintWidth, 28);
        if(play.hints)label(std::max(0, (w - hintWidth) / 2) + 10, h - 39, hint);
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
                if(!lab.developer || !lab.axisAllowed(k))continue;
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
            label(left + 8, 20, details,lab.matchFlash>0?1:0);
        }
        if(lab.campaign){
            if(auto nudge=lab.campaign->hint(glfwGetTime())){
                int width=int(std::strlen(nudge))*10+24;
                int left=std::max(0,(w-width)/2);
                panel(left,h-83,width,30);label(left+10,h-76,nudge);
            }
        }
        if (lab.help) {
            const char *help=lab.toolHelp();
            panel(10,16,int(std::strlen(help))*10+24,34);
            label(20, 22, help);
        }
        if (!lab.campaign && play.hints && play.hint >= 0 && !lab.editing() && !lab.help) {
            const char *tips[] = {"1 to 4 change view   Q returns to normal",
                                  "Drag a face to match the ghost. F when done.",
                                  "Carry to the ghost. E to set down."};
            auto tip = tips[play.hint];
            int width = int(std::strlen(tip)) * 10 + 20;
            panel(std::max(0, (w - width) / 2), h - 80, width, 28);
            label(std::max(0, (w - width) / 2) + 10, h - 74, tip);
        }
    }
    if(lab.campaign && !play.paused){
        if(play.fallFade>0)glyph[count++]={0,0,-9,int(play.fallFade*255)};
        if(play.roomFade>0)glyph[count++]={0,0,-9,int(play.roomFade*255)};
        if(lab.campaign->ended()){
            // The crossing fade hands control to the ending menu at full opacity.
        }else if(play.roomFade>.97f){
            auto room=lab.campaign->label();label(w/2-int(std::strlen(room))*5,h/2,room);
        }else if(play.roomFade<=0 && play.hud){
            const char *objective=lab.campaign->objective();
            int width=int(std::strlen(objective))*10+24;
            panel(16,16,width,32);label(28,23,objective);
            char mode[56];
            std::snprintf(mode,sizeof(mode),play.hints?"%s   Q / 1-4":"%s",modeNames[play.viewMode]);
            int right=int(std::strlen(mode))*10+24;
            panel(w-right-16,16,right,32);label(w-right-4,23,mode,1);
            const char *item=holding?"Carrying puzzle object":nullptr;
            for(size_t i=0;i<lab.props.names.size();++i)if(lab.props.signals[i]){
                if(lab.props.names[i]=="key_carried")item="Inventory   Archive key";
                if(lab.props.names[i]=="cell_carried")item="Inventory   Energy cell";
            }
            if(item)label(w-int(std::strlen(item))*10-24,h-40,item);
            if(play.toast && glfwGetTime()<play.toastEnd)label(28,56,play.toast,1);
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
