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
    glNamedBufferStorage(buffer, 1024 * sizeof(glm::ivec4), nullptr, GL_DYNAMIC_STORAGE_BIT);
}
EditHud::~EditHud() {
    glDeleteBuffers(1, &buffer);
    glDeleteVertexArrays(1, &vao);
    glDeleteTextures(1, &atlas);
    glDeleteProgram(program);
}
void EditHud::draw(int w,int h,const GeometryLab &lab,bool captured,bool holding,const glm::mat4 &vp) const {
    glm::ivec4 glyph[1024];
    int count=0;
    auto label=[&](int left,int top,const char *s,int color=0){
        int x=left;
        for(;*s && count<1024;++s){
            if(*s=='\n'){x=left;top+=18;continue;}
            glyph[count++]={x,top,*s-32,color};x+=10;
        }
    };
    auto panel=[&](int x,int y,int width,int height){
        glyph[count++]={x,y,-3,(width<<16)|height};
    };
    if(captured)glyph[count++]={w/2-1,h/2-1,-1,0};
    const char *hint=!captured?"Tab capture mouse":holding?"E drop   Click throw":!lab.editing()?"Aim at an object   H help":
        lab.brushing()?"Click bulge   Wheel radius   B resize   F done":"Wheel resize   X Y Z axis   M shape   F done   H help";
    int hintWidth=int(std::strlen(hint))*10+20;
    panel(std::max(0,(w-hintWidth)/2),h-45,hintWidth,28);
    label(std::max(0,(w-hintWidth)/2)+10,h-39,hint);
    if(lab.editing()){
        char details[256]{};lab.hud(details,sizeof(details));
        int left=std::max(0,w-535);panel(left,14,526,84);label(left+8,20,details);
    }
    if(lab.help){
        const char *help="H close help\nWASD move   G fly or walk   Space jump\nTab capture mouse   E pick up or drop\n1 wire   2 thermal   3 x-ray   4 depth   Q normal\nAim and press F to edit. F again to finish.\nX Y Z select axis   Wheel resize   T wheel move\nM shape   B brush   Click bulge   Wheel radius\nBackspace restores the starting shape and position";
        panel(10,16,516,158);label(20,22,help);
    }
    glNamedBufferSubData(buffer,0,count*sizeof(glyph[0]),glyph);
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
