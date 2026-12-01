#include "Core/BridgeInputTest.hpp"
#include "Core/Controls.hpp"
#include "Geometry/GeometryLab.hpp"
#include "Physics/Physics.hpp"
#include "Puzzle/Campaign.hpp"
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace rs {
bool BridgeInputTest::advance(GLFWwindow *window,const Controls &input,const Camera &camera,
                             const GeometryLab &lab,const Physics &physics,const Campaign &game){
    const double now=glfwGetTime();
    const auto hwnd=glfwGetWin32Window(window);
    if(started<0){
        started=changed=now;
        if(GetForegroundWindow()!=hwnd){
            // The shell launching the test can own the foreground queue. Share it
            // only while focusing our window and never send packets to another app.
            const DWORD other=GetWindowThreadProcessId(GetForegroundWindow(),nullptr),self=GetCurrentThreadId();
            bool joined=other && other!=self && AttachThreadInput(self,other,TRUE);
            SetForegroundWindow(hwnd);SetFocus(hwnd);
            if(joined)AttachThreadInput(self,other,FALSE);
        }
        return false;
    }
    if(GetForegroundWindow()!=hwnd)throw std::runtime_error("FAIL bridge input: game window lost focus");
    const auto &beam=lab.editables().at(0);
    const auto &socket=lab.socketEntities().at(beam.socket).spec;
    if(now-changed>6. || now-started>32.){
        std::fprintf(stderr,"FAIL bridge input phase=%d waypoint=%d aim=%d held=%d editing=%d ready=%d camera=(%.2f %.2f %.2f) look=(%.1f %.1f) beam=(%.2f %.2f %.2f) yaw_q=%.2f length=%.3f\n",
            int(phase),waypoint,lab.aimed,physics.holding(),lab.editing(),lab.canInsert,camera.current.x,camera.current.y,camera.current.z,
            camera.yaw,camera.pitch,beam.position.x,beam.position.y,beam.position.z,beam.rotation.w,beam.shape.collider().dimensions().z);
        throw std::runtime_error("Bridge input did not reach the next observable state");
    }
    auto next=[&](Phase to){phase=to;changed=now;};
    // WM_KEYDOWN/UP are scoped to this HWND. GLFW maintains the same held-key
    // table and edge callbacks it uses for a physical W, R, Tab, F or E.
    auto key=[&](int vk,bool down){
        auto bits=LPARAM(1)|(LPARAM(MapVirtualKeyW(vk,MAPVK_VK_TO_VSC))<<16);
        if(!down)bits|=LPARAM(3)<<30;
        if(!PostMessageW(hwnd,down?WM_KEYDOWN:WM_KEYUP,vk,bits))throw std::runtime_error("Test key delivery failed");
    };
    auto tap=[&](int vk){key(vk,true);key(vk,false);};
    auto wheel=[&](int ticks){PostMessageW(hwnd,WM_MOUSEWHEEL,MAKEWPARAM(0,ticks*WHEEL_DELTA),0);};
    auto forward=[&](bool move){if(walking!=move){key('W',move);walking=move;}};
    auto look=[&](glm::vec3 target){
        auto d=target-camera.current;
        float yaw=glm::degrees(std::atan2(d.z,d.x)),pitch=glm::degrees(std::atan2(d.y,std::hypot(d.x,d.z)));
        float dx=std::remainder(yaw-camera.yaw,360.f),dy=camera.pitch-pitch;
        if(std::max(std::abs(dx),std::abs(dy))<1.5f)return true;
        if(now-lastMouse>.045){
            INPUT packet{};packet.type=INPUT_MOUSE;packet.mi.dwFlags=MOUSEEVENTF_MOVE;
            packet.mi.dx=std::lround(std::clamp(dx/.08f,-720.f,720.f));
            packet.mi.dy=std::lround(std::clamp(dy/.08f,-620.f,620.f));
            if(SendInput(1,&packet,sizeof(packet))!=1)throw std::runtime_error("Test relative mouse delivery failed");
            lastMouse=now;
        }
        return false;
    };
    auto walkTo=[&](glm::vec2 target){
        auto pos=camera.current;auto delta=target-glm::vec2(pos.x,pos.z);
        if(glm::length(delta)<.09f){forward(false);return true;}
        forward(look({target.x,pos.y,target.y}));return false;
    };
    switch(phase){
    case Take:
        if(!input.captured()){
            if(now-changed>.3){tap(VK_TAB);changed=now;}
            break;
        }
        if(now-started>.25 && look(beam.position) && lab.aimed==0){tap('E');next(Lift);}break;
    case Lift:
        if(physics.holding() && look({0,camera.current.y,0}) && now-changed>.45){
            if(lab.bridgePreview<0 || lab.canInsert)throw std::runtime_error("FAIL wrong-length bridge preview");
            tap('R');next(Turn);
        }break;
    case Turn:
        if(std::abs((beam.rotation*glm::vec3(0,0,1)).x)>.99f){tap('E');next(Drop);}break;
    case Drop:
        if(!physics.holding() && !beam.seated)next(Settle);break;
    case Settle:
        if(now-changed>.85 && look(beam.position) && lab.aimed==0){tap('F');next(Edit);}break;
    case Edit:
        if(lab.editing()){wheel(53);next(Stretch);}break;
    case Stretch:
        if(std::abs(beam.shape.collider().dimensions().z-socket.dimensions.z)<.001f){
            tap('F');next(LeaveEdit);
        }break;
    case LeaveEdit:
        if(!lab.editing() && look(beam.position) && lab.aimed==0){tap('E');next(Retake);}break;
    case Retake:
        if(physics.holding() && now-changed>.25){wheel(5);next(Approach);}break;
    case Approach:
        if(walkTo({-.77f,2.09f}))next(AimDock);break;
    case AimDock:
        if(look(socket.position) && lab.canInsert && lab.previewSocket==int(beam.socket)){
            if(std::abs((beam.rotation*glm::vec3(0,0,1)).x)<.98f)throw std::runtime_error("FAIL sideways approach");
            tap(VK_TAB);next(ReleaseMouse);
        }break;
    case ReleaseMouse:
        if(!input.captured() && now-changed>.15){
            if(!physics.holding() || !lab.canInsert)throw std::runtime_error("FAIL free cursor lost green placement");
#ifdef RS_DEBUG
            tap('E');next(Place);
#else
            tap(VK_TAB);next(Recapture);
#endif
        }break;
    case Recapture:
        if(input.captured() && lab.canInsert){tap('E');next(Place);}break;
    case Place:
        if(beam.seated && game.stepIndex()==1){
            if(glm::distance(beam.position,socket.position)>.002f || std::abs(beam.rotation.w)<.99996f)
                throw std::runtime_error("FAIL bridge snapped pose");
            if(!input.captured())tap(VK_TAB);
            next(Cross);
        }break;
    case Cross:{
        if(!input.captured())break;
        if(camera.current.y<.95f)throw std::runtime_error("FAIL fell off bridge");
        constexpr glm::vec2 route[]={{-.66f,1.80f},{0,1.43f},{0,-1.44f},{-.66f,-1.98f},{-.66f,-2.83f}};
        if(walkTo(route[waypoint])){
            if(++waypoint==5){
                if(lab.traversal.safePlatform!=1)throw std::runtime_error("FAIL far platform");
                std::printf("PASS bridge input: pickup, R quarter-turn, wheel stretch, sideways snap%s, W across both docks\n",
#ifdef RS_DEBUG
                    " with free mouse"
#else
                    " after recapture"
#endif
                );
                next(Finished);
            }
        }
        break;}
    case Finished:return true;
    }
    return false;
}
}
