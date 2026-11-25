#include "UI/EditHud.hpp"
#include "Assets/Images.hpp"
#include "Geometry/GeometryLab.hpp"
#include "Renderer/Program.hpp"
#include <cstring>
#include <algorithm>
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
    glNamedBufferStorage(buffer, 2048 * sizeof(glm::ivec4), nullptr, GL_DYNAMIC_STORAGE_BIT);
}
EditHud::~EditHud() {
    glDeleteBuffers(1, &buffer);
    glDeleteVertexArrays(1, &vao);
    glDeleteTextures(1, &atlas);
    glDeleteProgram(program);
}
void EditHud::draw(int w, int h, const GeometryLab &lab,const glm::mat4 &vp) const {
    // Rectangles use negative IDs. Text uses one resident atlas and one instanced draw.
    char label[1024]{};
    lab.hud(label, sizeof(label));
    if (lab.editing() || w != lastWidth || h != lastHeight || std::strcmp(label, previous) != 0) {
        glm::ivec4 glyph[2048];
        int count = 0;
        glyph[count++] = {w / 2 - 5, h / 2, -1, 0};
        glyph[count++] = {w / 2, h / 2 - 5, -2, 0};
        if (lab.editing()) {
            const auto &o=lab.editables()[lab.selectedIndex()];
            auto project=[&](glm::vec3 local){
                auto c=vp*glm::vec4(o.position+o.rotation*local,1);
                if(c.w<=.05f)return glm::vec2(-16000);
                return glm::clamp(glm::vec2((c.x/c.w+1)*.5f*w,(1-c.y/c.w)*.5f*h),glm::vec2(-16000),glm::vec2(16000));
            };
            auto line=[&](glm::vec2 a,glm::vec2 b,int color){
                if(a.x==-16000 || b.x==-16000 || count>=int(std::size(glyph)))return;
                auto d=glm::ivec2(glm::round(b-a));
                unsigned packed=(unsigned(d.x)&65535u)|(unsigned(d.y)<<16);
                glyph[count++]={int(a.x),int(a.y),-4-color,int(packed)};
            };
            const auto &b=o.shape.collider();
            const auto &socket=lab.socketEntities()[o.socket].spec;
            auto dimensions=b.dimensions(),centre=.5f*(b.lo+b.hi);
            const int left=std::max(8,w-542);
            const int panelHeight=16+18*(1+int(std::count(label,label+std::strlen(label),'\n')));
            std::array<glm::ivec2,3> labelPositions{};
            for(int k=0;k<3;++k){
                auto lo=centre,hi=centre;lo[k]=b.lo[k];hi[k]=b.hi[k];
                auto a=project(lo),z=project(hi);
                float gap=dimensions[k]-socket.dimensions[k];
                int color=std::abs(gap)<=socket.tolerance[k]?0:std::abs(gap)<=.02001f?1:2;
                line(a,z,color);
                for(auto point:{a,z}){
                    line(point-glm::vec2(4,4),point+glm::vec2(4,4),color);
                    line(point-glm::vec2(4,-4),point+glm::vec2(4,-4),color);
                }
                char dimension[60];
                std::snprintf(dimension,sizeof(dimension),"%c %.3f/%.3f (%+.0fmm)","XYZ"[k],dimensions[k],socket.dimensions[k],1000.f*gap);
                if(z.x==-16000)continue;
                int width=10*int(std::strlen(dimension));
                int x=glm::clamp(int(z.x)+6,4,std::max(4,w-width-4));
                int y=glm::clamp(int(z.y)+16*(k-1),4,std::max(4,h-20));
                if(y<panelHeight+16 && x+width>left)x=std::max(4,left-width-4);
                for(int other=0;other<k;++other){
                    auto pos=labelPositions[other];
                    if(std::abs(x-pos.x)<width && std::abs(y-pos.y)<17)y=pos.y+18;
                }
                labelPositions[k]={x,y};
                for(const char *c=dimension;*c;++c,x+=10)glyph[count++]={x,y,*c-32,color+1};
            }
            if(lab.rulerEnabled()){
                for(int k=0;k<3;++k)for(int side=0;side<4;++side){
                    int j=(k+1)%3,l=(k+2)%3;
                    auto start=b.lo;
                    if(side&1)start[j]=b.hi[j];
                    if(side&2)start[l]=b.hi[l];
                    auto end=start;end[k]=b.hi[k];line(project(start),project(end),3);
                    for(int tick=1;tick*.10f<=dimensions[k]+.00001f;++tick){
                        auto at=start;at[k]+=.10f*tick;
                        auto tip=at;tip[j]+=(side&1?-1.f:1.f)*.018f;
                        line(project(at),project(tip),3);
                    }
                }
            }
            if(lab.brushHit()){
                const auto &hit=lab.surfaceHit();
                auto u=glm::normalize(glm::cross(hit.normal,std::abs(hit.normal.y)<.9f?glm::vec3(0,1,0):glm::vec3(1,0,0)));
                auto v=glm::cross(hit.normal,u);
                auto last=project(hit.point+u*lab.brushRadius());
                for(int j=1;j<=48;++j){
                    float a=6.2831853f*j/48;
                    auto next=project(hit.point+lab.brushRadius()*(u*std::cos(a)+v*std::sin(a)));
                    line(last,next,3);last=next;
                }
            }
            auto anchor=project(lab.anchorPoint());
            line(anchor-glm::vec2(5,0),anchor+glm::vec2(5,0),3);
            line(anchor-glm::vec2(0,5),anchor+glm::vec2(0,5),3);
            glyph[count++] = {left, 16, -3, panelHeight};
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
