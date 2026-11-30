#include "UI/PropViewer.hpp"
#include "UI/Telemetry.hpp"
#include "Core/Bench.hpp"
#include "Core/GpuMonitor.hpp"
#include "Geometry/GeometryLab.hpp"
#include "Levels/Level.hpp"
#include "Renderer/Preview.hpp"
#include "Renderer/Pipeline.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <numeric>
#include <fstream>
#include <cstdio>
#include <windows.h>
namespace rs {
bool roomCostDiagnostic(const fs::path &root,GLFWwindow *window,bool check,const std::atomic_int &errors){
    SYSTEM_POWER_STATUS power{};
    int w,h;glfwGetFramebufferSize(window,&w,&h);
    if(!GetSystemPowerStatus(&power) || power.ACLineStatus!=1 || w!=1920 || h!=1080)
        throw std::runtime_error("Room cost diagnostic requires AC and a 1920x1080 drawable");
    glfwSwapInterval(0);
    const double deadline=glfwGetTime()+12.0;
    auto scene=loadLevel(root/"assets",root/"assets/levels/room2.json");
    GeometryLab lab;lab.load(scene);
    Pipeline pipe(root);pipe.load(scene.lighting,root);pipe.prepareBenchmark();
    Preview preview(root/"shaders");preview.upload(std::move(scene));lab.update(preview,0);
    Telemetry ui(window);auto &s=ui.settings;s.governor=false;s.preset=2;
    GpuMonitor monitor(reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    glm::vec3 eye(.56f,1.64f,3.40f);
    auto view=glm::lookAt(eye,glm::vec3(0,1.45f,-1.65f),glm::vec3(0,1,0));
    auto draw=[&](bool measured){
        pipe.render(preview,ui,w,h,view,eye,measured);pipe.finishDisplay(ui);
        glfwSwapBuffers(window);glfwPollEvents();
    };
    for(int i=0;i<8;++i)draw(false);
    pipe.render(preview,ui,w,h,view,eye,false);pipe.finishDisplay(ui);
    captureFrame(root/"screenshots/g6b"/(check?"room2-after.png":"room2-before.png"),w,h);
    const char *names[]={"all","steam","shimmer","furnace","wet","ssr"};
    struct Sample {std::array<double,13> sum{};size_t frames=0;double clocks=0;size_t clockFrames=0;};
    std::array<Sample,6> result{};
    std::array<double,13> previous{};
    size_t submitted=0;
    const double start=glfwGetTime();
    const int blocks=check?1:12;
    std::ofstream journal(root/"build"/(check?"g6b-check.tsv":"g6b-cost.tsv"));
    for(int block=0;block<blocks;++block){
        if(!GetSystemPowerStatus(&power) || power.ACLineStatus!=1)throw std::runtime_error("AC disconnected");
        int variant=check?0:block<6?block:11-block;
        auto &sample=result[variant];
        s.steam=variant!=1;s.shimmer=variant!=2;s.furnace=variant!=3;s.wetFloor=variant!=4;s.ssr=variant!=5;
        draw(false);
        const double end=start+(deadline-start)*(block+1)/blocks;
        while(glfwGetTime()<end){
            draw(true);++submitted;++sample.frames;monitor.sample(glfwGetTime());
            if(monitor.mhz){sample.clocks+=monitor.mhz;++sample.clockFrames;}
        }
        // Drain only at a case boundary so delayed results cannot enter the next case.
        auto mean=pipe.mean();
        for(size_t i=0;i<mean.size();++i){
            double total=mean[i]*submitted;sample.sum[i]+=total-previous[i];previous[i]=total;
        }
        journal<<names[variant]<<' '<<sample.frames<<' '<<(sample.clockFrames?sample.clocks/sample.clockFrames:0.);
        for(auto ms:sample.sum)journal<<' '<<ms/std::max<size_t>(1,sample.frames);
        journal<<std::endl;
    }
    std::printf("disabled frames clock total");
    for(auto pass:passes)std::printf(" %s",pass);
    std::puts("");
    for(int v=0;v<(check?1:6);++v){
        const auto &a=result[v];if(!a.frames)return false;
        std::printf("%s %zu %.0f %.3f",names[v],a.frames,a.clockFrames?a.clocks/a.clockFrames:0.,
                    std::accumulate(a.sum.begin(),a.sum.end(),0.)/a.frames);
        for(double ms:a.sum)std::printf(" %.3f",ms/a.frames);
        std::puts("");
    }
    std::fflush(stdout);
    return !errors.load() && glGetError()==GL_NO_ERROR;
}
}
