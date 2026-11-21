#include "Renderer/Post.hpp"
#include "Renderer/Program.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
namespace rs {
void Surface::size(int x,int y){
 if(w==x&&h==y)return;w=x;h=y;glDeleteTextures(1,&id);glCreateTextures(GL_TEXTURE_2D,1,&id);
 glTextureStorage2D(id,1,GL_RGBA16F,w,h);
 for(auto p:{GL_TEXTURE_MIN_FILTER,GL_TEXTURE_MAG_FILTER})glTextureParameteri(id,p,GL_LINEAR);
 for(auto p:{GL_TEXTURE_WRAP_S,GL_TEXTURE_WRAP_T})glTextureParameteri(id,p,GL_CLAMP_TO_EDGE);
}
Post::Post(const std::filesystem::path& s){
 aoProgram=loadCompute(s/"gtao.comp");bilateral=loadCompute(s/"bilateral.comp");compose=loadCompute(s/"post-compose.comp");
 glCreateBuffers(1,&block);glNamedBufferStorage(block,sizeof(frame),nullptr,GL_DYNAMIC_STORAGE_BIT);
}
Post::~Post(){for(auto p:{aoProgram,bilateral,compose})glDeleteProgram(p);glDeleteBuffers(1,&block);}
void Post::run(GLuint program,Surface& dst,int mode){
 glUseProgram(program);GLint loc=glGetUniformLocation(program,"mode");glProgramUniform1i(program,loc,mode);
 glBindImageTexture(0,dst.id,0,GL_FALSE,0,GL_WRITE_ONLY,GL_RGBA16F);
 glDispatchCompute((dst.w+7)/8,(dst.h+7)/8,1);glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT|GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
}
void Post::composite(GLuint program,int mode){
 auto& dst=ping[next];next^=1;dst.size(width,height);glBindTextureUnit(0,current);run(program,dst,mode);current=dst.id;
}
GLuint Post::apply(const Targets& t,const RenderSettings& s,const Lighting& rig,const glm::mat4& p,const glm::mat4& v,const glm::mat4& spotVP,int w,int h){
 width=w;height=h;next=0;current=t.hdr();
 frame.proj=p;frame.invProj=glm::inverse(p);frame.view=v;frame.invView=glm::inverse(v);frame.spotVP=spotVP;
 frame.spot=rig.spot>=0?rig.lights[rig.spot].positionRange:glm::vec4(0);
 frame.params={float(s.preset),float(glfwGetTime()),float(w),float(h)};
 glNamedBufferSubData(block,0,sizeof(frame),&frame);glBindBufferBase(GL_UNIFORM_BUFFER,3,block);
 glBindTextureUnit(1,t.depth());glBindTextureUnit(2,t.normal());glBindTextureUnit(3,t.specular());
 if(s.gtao||s.contact){
 int div=s.preset==3?1:2;occlusion.size((w+div-1)/div,(h+div-1)/div);filtered.size(occlusion.w,occlusion.h);
 run(aoProgram,occlusion,(s.gtao?1:0)|(s.contact&&s.lighting&&rig.spot>=0?2:0));glBindTextureUnit(4,occlusion.id);
 run(bilateral,filtered);glBindTextureUnit(4,filtered.id);composite(compose);
 }
 return current;
}
}
