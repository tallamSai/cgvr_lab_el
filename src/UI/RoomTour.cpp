#include "UI/PropViewer.hpp"
#include "UI/Telemetry.hpp"
#include "Levels/Level.hpp"
#include "Geometry/GeometryLab.hpp"
#include "Physics/Physics.hpp"
#include "UI/EditHud.hpp"
#include "Core/PlayOptions.hpp"
#include "Puzzle/Campaign.hpp"
#include "Renderer/Preview.hpp"
#include "Renderer/Pipeline.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <cstdio>

namespace rs {
bool runRoomTour(const fs::path &root, GLFWwindow *window, const std::atomic_int &errors) {
    glfwSwapInterval(0);
    int width,height;
    glfwGetFramebufferSize(window,&width,&height);
    Telemetry ui(window);
    ui.settings.governor=false;
    ui.settings.preset=2;
    ui.settings.fov=70;
    EditHud hud(root);
    bool allPassed=true;
    for(int n=1;n<=3;++n){
        double start=glfwGetTime();
        const auto output=root/"screenshots"/(n==3?"g7a":"g6");
        const auto name="room"+std::to_string(n);
        auto scene=loadLevel(root/"assets",root/"assets/levels"/(name+".json"));
        GeometryLab lab;lab.load(scene);Campaign game;
        if(n==3){game.load(root/"assets/levels/puzzles.json",lab,2);game.restore({2,0,false});}
        size_t tris=0;
        for(const auto &node:scene.nodes)if(node.lod<=0)
            for(auto mesh:node.meshes)tris+=scene.meshes[mesh].indices.size()/3;
        for(const auto &s:lab.socketEntities())tris+=scene.meshes[s.mesh].indices.size()/3;
        Physics physics;physics.load(scene,lab,false);
        Pipeline pipe(root);pipe.load(scene.lighting,root);
        Preview preview(root/"shaders");preview.upload(std::move(scene));
        lab.update(preview,0.f);
        const glm::vec3 eyeStart=n==1?glm::vec3(1.10,1.65,3.63):n==2?glm::vec3(.78,1.67,3.6):glm::vec3(1.84,2.21,4.94);
        const glm::vec3 focus=n==1?glm::vec3(-1.25,1.4,-1.36):n==2?glm::vec3(-.54,1.70,-1.29):glm::vec3(-.15,1.40,-3.32);
        auto draw=[&](float t){
            auto eye=eyeStart+glm::vec3(-.48f*t,0,-.72f*t);
            pipe.render(preview,ui,width,height,glm::lookAt(eye,focus,glm::vec3(0,1,0)),eye,false);
            pipe.finishDisplay(ui);
        };
        ui.settings.mode=ViewMode::Normal;
        draw(0);
        // Include GPU upload, shadow caches and probe capture in time to first image.
        // This synchronization belongs only to the offline screenshot test.
        glFinish();double seconds=glfwGetTime()-start;
        int frame=0;
        for(auto mode:{ViewMode::Normal,ViewMode::Thermal,ViewMode::Xray,ViewMode::Wire}){
            ui.settings.mode=mode;
            for(int k=0;k<3;++k){draw(float(frame++)/11);glfwPollEvents();}
            captureFrame(output/(name+"-"+modeNames[int(mode)]+".png"),width,height);
        }
        if(n==3){
            ui.settings.mode=ViewMode::Depth;draw(.76f);captureFrame(output/"room3-depth.png",width,height);
            // Restore the powered checkpoint. Drive the same crossing and results UI
            // used by the game. The illustrated statistics belong to this fixture.
            game.restore({2,6,false,{184.,2,4}});lab.update(preview,0.f);
            pipe.powerAperture(lab.props.signals.at(lab.traversal.power)!=0);
            ui.settings.mode=ViewMode::Wire;draw(1.f);
            ui.settings.mode=ViewMode::Normal;const glm::vec3 closeEye(.41f,1.82f,-1.94f);
            auto vp=glm::lookAt(closeEye,lab.traversal.centre,glm::vec3(0,1,0));
            pipe.render(preview,ui,width,height,vp,closeEye,false);pipe.finishDisplay(ui);
            captureFrame(output/"room3-portal.png",width,height);
            auto c=lab.traversal.centre;lab.crossGate(c+glm::vec3(0,0,.2),c-glm::vec3(0,0,.2));game.update();
            if(!game.ended())throw std::runtime_error("Room tour portal failed");
            PlayOptions ending;ending.showEnding(game.stats);
            hud.draw(width,height,lab,false,false,vp,closeEye,ending);
            captureFrame(output/"room3-end.png",width,height);
        }
        bool tiersPassed=true;
        if(n>=2){
            // Drive the actual resident renderer through the room-specific ladder with a
            // synthetic budget. This checks tier ordering and GL state, not device speed.
            ui.settings.mode=ViewMode::Normal;ui.settings.governor=true;
            const float budget=ui.settings.budgetMs;ui.settings.budgetMs=.001f;
            unsigned seen=0;
            for(int k=0;k<100 && !(seen&(1u<<5));++k){
                draw(0);glFinish();
                int tier=ui.settings.tier;
                if(tier<=5)seen|=1u<<tier;
                if(tier<=4 && ui.settings.renderScale!=1.f)tiersPassed=false;
                if(tier==5 && ui.settings.renderScale>=1.f)tiersPassed=false;
            }
            tiersPassed &= seen==63u;
            std::printf("%s Room %d governor tiers 0-5\n",tiersPassed?"PASS":"FAIL",n);
            ui.settings.governor=false;ui.settings.budgetMs=budget;ui.settings.tier=0;ui.settings.renderScale=1.f;
        }
        bool passed=tiersPassed && seconds<3. && errors.load()==0 && glGetError()==GL_NO_ERROR && tris<45000;
        std::printf("%s %s lod0_triangles=%zu load_to_first_image_s=%.3f gl_errors=%d\n",
                    passed?"PASS":"FAIL",name.c_str(),tris,seconds,errors.load());
        allPassed&=passed;
    }
    return allPassed;
}
}
