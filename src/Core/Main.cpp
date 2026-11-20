#include "UI/Telemetry.hpp"
#include "Core/Controls.hpp"
#include <algorithm>
#include <string>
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
    int limit=0,cap=0,widthHint=1280,heightHint=720;bool sync=true;
    try {
        for(int i=1;i<argc;++i){
            std::string a=argv[i];
            if(a=="--no-vsync"){sync=false;continue;}
            if(i+1>=argc)throw std::runtime_error("Option needs a value");
            int n=std::stoi(argv[++i]);
            if(n<0)throw std::runtime_error("Expected a nonnegative value");
            if(a=="--frames")limit=n;else if(a=="--cap")cap=n;
            else if(a=="--width")widthHint=n;else if(a=="--height")heightHint=n;
            else throw std::runtime_error("Unknown option "+a);
        }
    }catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());glfwTerminate();return 2;}
    GLFWwindow* w=glfwCreateWindow(widthHint,heightHint,"REALITY SHIFT | Asset inspection",nullptr,nullptr);
    if(!w){glfwTerminate();return 1;}
    int status=0;
    try {
        glfwMakeContextCurrent(w);
        if(!gladLoadGL(glfwGetProcAddress)||!GLAD_GL_VERSION_4_5) throw std::runtime_error("OpenGL 4.5 core required");
        glEnable(GL_DEBUG_OUTPUT); glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS); glDebugMessageCallback(debugMessage,nullptr);
        std::printf("GPU %s | GL %s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
        rs::Controls input(w,!limit);
        rs::Camera camera;rs::FramePacer pacer;
        rs::Telemetry telemetry(w); telemetry.cap=cap;telemetry.vsync=sync;glfwSwapInterval(sync);
        constexpr double tick=1.0/120.0;
        double previous=glfwGetTime(),accumulator=0;
        for(int frame=0;!glfwWindowShouldClose(w)&&(!limit||frame<limit);++frame) {
            glfwPollEvents();
            if(input.pressed(rs::Action::Quit))break;
            if(input.pressed(rs::Action::Mouse))input.capture(!input.captured());
            if(input.pressed(rs::Action::Fullscreen))input.fullscreen();
            if(input.pressed(rs::Action::Walk))camera.flying=!camera.flying;
            if(input.pressed(rs::Action::Vsync))telemetry.vsync=!telemetry.vsync;
            if(input.pressed(rs::Action::Cap)){
                constexpr int caps[]={60,90,120,144,0};
                auto p=std::find_if(std::begin(caps),std::end(caps),[&](int n){return n>telemetry.cap;});
                telemetry.cap=p==std::end(caps)?0:*p;
            }
            if(sync!=telemetry.vsync){sync=telemetry.vsync;glfwSwapInterval(sync);}
            int width,height;glfwGetFramebufferSize(w,&width,&height);
            if(!width||!height){glfwWaitEventsTimeout(0.1);previous=glfwGetTime();continue;}
            const double now=glfwGetTime(),elapsed=now-previous;previous=now;
            if(frame)telemetry.sample(elapsed);
            // Limit recovery after a breakpoint or window drag to eight physics steps.
            accumulator=std::min(accumulator+elapsed,8*tick);
            camera.look(input.mouseDelta());
            while(accumulator>=tick){camera.step(input,static_cast<float>(tick));accumulator-=tick;}
            const auto view=camera.view(static_cast<float>(accumulator/tick));
            (void)view;
            glViewport(0,0,width,height);telemetry.beginScene();
            glClearColor(0.035f,0.05f,0.07f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            telemetry.endScene();telemetry.overlay(!input.captured());glfwSwapBuffers(w);
            if(telemetry.cap>0)pacer.wait(now+1.0/telemetry.cap);
        }
        auto s=telemetry.summarize();
        std::printf("frames=%d mean_ms=%.3f p99_ms=%.3f low_1pct_fps=%.2f scene_gpu_ms=%.4f draws=%d triangles=%d gl_errors=%d\n",s.frames,s.meanMs,s.p99Ms,s.lowFps,s.gpuMs,s.draws,s.triangles,errors);
    } catch(const std::exception& e){std::fprintf(stderr,"%s\n",e.what());status=1;}
    glfwDestroyWindow(w); glfwTerminate(); return errors?1:status;
}
