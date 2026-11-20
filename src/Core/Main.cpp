#include "UI/Telemetry.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
extern "C" { __declspec(dllexport) unsigned long NvOptimusEnablement=1; }
static int errors=0;
static void GLAPIENTRY debugMessage(GLenum,GLenum type,GLuint,GLenum severity,GLsizei,const GLchar* msg,const void*) {
    if(type==GL_DEBUG_TYPE_ERROR) ++errors;
    if(severity!=GL_DEBUG_SEVERITY_NOTIFICATION) std::fprintf(stderr,"OpenGL: %s\n",msg);
}
int main(int argc,char** argv) {
    glfwSetErrorCallback([](int code,const char* msg){std::fprintf(stderr,"GLFW %d: %s\n",code,msg);});
    if(!glfwInit()) return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,4); glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,5);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT,GLFW_TRUE);
    glfwWindowHint(GLFW_SRGB_CAPABLE,GLFW_TRUE);
    GLFWwindow* w=glfwCreateWindow(1280,720,"REALITY SHIFT | Asset inspection",nullptr,nullptr);
    if(!w){glfwTerminate();return 1;}
    int status=0;
    try {
        glfwMakeContextCurrent(w);
        if(!gladLoadGL(glfwGetProcAddress)||!GLAD_GL_VERSION_4_5) throw std::runtime_error("OpenGL 4.5 core required");
        glEnable(GL_DEBUG_OUTPUT); glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS); glDebugMessageCallback(debugMessage,nullptr);
        std::printf("GPU %s | GL %s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
        rs::Telemetry telemetry(w); glfwSwapInterval(1);
        int limit=argc==3 && !std::strcmp(argv[1],"--frames")?std::atoi(argv[2]):0;
        double previous=glfwGetTime();
        for(int frame=0;!glfwWindowShouldClose(w)&&(!limit||frame<limit);++frame) {
            glfwPollEvents();
            if(glfwGetKey(w,GLFW_KEY_ESCAPE)==GLFW_PRESS) break;
            int width,height;glfwGetFramebufferSize(w,&width,&height);
            if(!width||!height){glfwWaitEventsTimeout(0.1);previous=glfwGetTime();continue;}
            const double now=glfwGetTime(); if(frame)telemetry.sample(now-previous);previous=now;
            glViewport(0,0,width,height);telemetry.beginScene();
            glClearColor(0.035f,0.05f,0.07f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            telemetry.endScene();telemetry.overlay(true);glfwSwapBuffers(w);
        }
        auto s=telemetry.summarize();
        std::printf("frames=%d mean_ms=%.3f p99_ms=%.3f low_1pct_fps=%.2f scene_gpu_ms=%.4f draws=%d triangles=%d gl_errors=%d\n",s.frames,s.meanMs,s.p99Ms,s.lowFps,s.gpuMs,s.draws,s.triangles,errors);
    } catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());status=1;}
    glfwDestroyWindow(w); glfwTerminate(); return errors?1:status;
}
