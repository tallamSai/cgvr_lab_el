#include "UI/Telemetry.hpp"
#include "Audio/DoorAudio.hpp"
#include "Puzzle/Campaign.hpp"
#include "UI/PropViewer.hpp"
#include "UI/CameraStatus.hpp"
#include "UI/EditHud.hpp"
#include "Geometry/GeometryLab.hpp"
#include "Core/Controls.hpp"
#include "Core/BridgeInputTest.hpp"
#include "Core/PlayOptions.hpp"
#include "Core/FrameTrace.hpp"
#include "Core/Bench.hpp"
#include "Physics/Physics.hpp"
#include "Core/GpuMonitor.hpp"
#include "Levels/Level.hpp"
#include "Renderer/Preview.hpp"
#include "Renderer/Pipeline.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <future>
#include <windows.h>
#include <chrono>
#include <algorithm>
#include <atomic>
#include <string>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
}
static std::atomic_int errors{0};
static void GLAPIENTRY debugMessage(GLenum, GLenum type, GLuint, GLenum severity, GLsizei, const GLchar *msg,
                                    const void *) {
    if (type == GL_DEBUG_TYPE_ERROR)
        ++errors;
    if (severity != GL_DEBUG_SEVERITY_NOTIFICATION)
        std::fprintf(stderr, "OpenGL: %s\n", msg);
}
int main(int argc, char **argv) {
    if(argc==2 && std::strcmp(argv[1],"--playthrough")==0)return rs::puzzleTest(true);
    if(argc==2 && std::strcmp(argv[1],"--puzzle-test")==0)return rs::puzzleTest();
    if(argc==2 && std::strcmp(argv[1],"--carry-test")==0)return rs::GeometryLab::carryTest();
    if (argc == 2 && std::strcmp(argv[1], "--edit-test") == 0)
        return rs::GeometryLab::editTest();
    glfwSetErrorCallback([](int code, const char *msg) { std::fprintf(stderr, "GLFW %d: %s\n", code, msg); });
    if (!glfwInit())
        return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
    glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);
    int limit = 0, cap = 0, widthHint = 1280, heightHint = 720, inspect = 0, warmup = 90;
    bool sync = true, screenshot = false, borderless = false, profile = false;
    bool benchmark = false, pathBench = false;
    int preset = 2;
    bool physBench=false,dropStarted=false;
    bool benchGovernor=false,capExplicit=false;
    bool developer=false,presetExplicit=false,cameraInputTest=false;
    bool roomCost=false,costCheck=false,bridgeInputTest=false;
    bool propViewer=false, sheets=false,roomTour=false;int benchRoom=0;
    bool morphSequence=false;
    double morphStart=-1;
    rs::ViewMode initialMode = rs::ViewMode::Normal;
    std::string levelName = "foundation.json";
    try {
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if(a=="--room2-cost" || a=="--room2-check"){roomCost=true;costCheck=a=="--room2-check";continue;}
            if(a=="--camera-input-test"){cameraInputTest=developer=true;continue;}
            if(a=="--bridge-input-test" || a=="--room3-input-test"){bridgeInputTest=true;continue;}
            if(a=="--room-tour"){roomTour=true;continue;}
            if(a=="--room"){
                if(++i>=argc || (argv[i][0]<'1' || argv[i][0]>'3' || argv[i][1]))
                    throw std::runtime_error("--room expects 1, 2 or 3");
                benchRoom=argv[i][0]-'0';continue;
            }
            if(a=="--prop-viewer" || a=="--prop-sheets"){propViewer=true;sheets |= a=="--prop-sheets";continue;}
            if(a=="--dev"){developer=true;continue;}
            if(a=="--phys"){physBench=true;continue;}
            if (a == "--governor"){benchGovernor=true;continue;}
            if (a == "--morph") {morphSequence=true;continue;}
            if (a == "--bench") {
                pathBench = true;
                benchmark = true;
                continue;
            }
            if (a == "--mode") {
                if (++i >= argc || argv[i][0] < '0' || argv[i][0] > '4' || argv[i][1] != '\0')
                    throw std::runtime_error("--mode requires an integer from 0 through 4");
                initialMode = static_cast<rs::ViewMode>(argv[i][0] - '0');
                continue;
            }
            if (a == "--preset" && i + 1 < argc) {
                std::string name = argv[++i];
                auto it = std::find(std::begin(rs::presets), std::end(rs::presets), name);
                if (it == std::end(rs::presets))
                    throw std::runtime_error("Use Low, Medium, High or Ultra");
                presetExplicit=true;preset = int(it - std::begin(rs::presets));
                continue;
            }
            if (a == "--benchmark-1080") {
                benchmark = true;
                continue;
            }
            if (a == "--no-vsync") {
                sync = false;
                continue;
            }
            if (a == "--profile") {
                profile = true;
                continue;
            }
            if (a == "--borderless") {
                borderless = true;
                continue;
            }
            if (a == "--capture") {
                screenshot = true;
                continue;
            }
            if (a == "--level" && i + 1 < argc) {
                levelName = argv[++i];
                continue;
            }
            if (i + 1 >= argc)
                throw std::runtime_error("Option needs a value");
            int n = std::stoi(argv[++i]);
            if (n < 0)
                throw std::runtime_error("Expected a nonnegative value");
            if (a == "--frames")
                limit = n;
            else if (a == "--cap")
                {cap = n;capExplicit=true;}
            else if (a == "--channel" && n <= 4)
                inspect = n;
            else if (a == "--warmup")
                warmup = n;
            else if (a == "--width")
                widthHint = n;
            else if (a == "--height")
                heightHint = n;
            else
                throw std::runtime_error("Unknown option " + a);
        }
        if(benchRoom && !pathBench)throw std::runtime_error("--room requires --bench");
        if(pathBench && !benchRoom && !physBench && !morphSequence && levelName=="foundation.json")benchRoom=1;
        if(benchRoom)levelName="room"+std::to_string(benchRoom)+".json";
    } catch (const std::exception &e) {
        std::fprintf(stderr, "%s\n", e.what());
        glfwTerminate();
        return 2;
    }
    if (benchmark) {
        if(physBench && (!pathBench || morphSequence))throw std::runtime_error("--phys requires --bench and its own run");
        if (morphSequence && (!pathBench || !developer)) throw std::runtime_error("--morph requires --dev --bench");
        if (pathBench) {
            SYSTEM_POWER_STATUS power{};
            if (!GetSystemPowerStatus(&power) || power.ACLineStatus != 1) {
                std::fprintf(stderr, "Benchmark requires AC power\n");
                glfwTerminate();
                return 2;
            }
            warmup = 90;
            sync = false;
            cap = 0;
            limit = 0;
            profile = false;
            screenshot = false;
        }
        if (!pathBench && (!limit || !profile || !warmup || screenshot)) {
            std::fprintf(stderr, "--benchmark-1080 requires --profile, positive --frames and --warmup, and "
                                 "no screenshot capture\n");
            glfwTerminate();
            return 2;
        }
        // Keep the measured drawable at native 1080p even when the user's active window changes.
        widthHint = 1920;
        heightHint = 1080;
        glfwWindowHint(GLFW_RESIZABLE, GLFW_FALSE);
        glfwWindowHint(GLFW_DECORATED, GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUS_ON_SHOW, GLFW_FALSE);
        glfwWindowHint(GLFW_FOCUSED, GLFW_FALSE);
        glfwWindowHint(GLFW_POSITION_X, 0);
        glfwWindowHint(GLFW_POSITION_Y, 0);
        borderless = false;
    }
    if(roomCost){widthHint=1920;heightHint=1080;glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);glfwWindowHint(GLFW_DECORATED,GLFW_FALSE);}
    if(bridgeInputTest){widthHint=960;heightHint=540;}
    if(roomTour){widthHint=1280;heightHint=720;glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);}
    if(sheets){widthHint=512;heightHint=384;glfwWindowHint(GLFW_VISIBLE,GLFW_FALSE);}
    GLFWwindow *w =
        glfwCreateWindow(widthHint, heightHint, "REALITY SHIFT | Asset inspection", nullptr, nullptr);
    if (!w) {
        glfwTerminate();
        return 1;
    }
    int status = 0;
    try {
        glfwMakeContextCurrent(w);
        if (!gladLoadGL(glfwGetProcAddress) || !GLAD_GL_VERSION_4_5)
            throw std::runtime_error("OpenGL 4.5 core required");
        glEnable(GL_DEBUG_OUTPUT);
#ifdef RS_DEBUG
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
#endif
        glDebugMessageCallback(debugMessage, nullptr);
        std::printf("GPU %s | GL %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
        const auto *optimus =
            reinterpret_cast<const DWORD *>(GetProcAddress(GetModuleHandleW(nullptr), "NvOptimusEnablement"));
        if (optimus)
            std::printf("NvOptimusEnablement=%lu\n", *optimus);
        const auto root = rs::resourceRoot();
        if(roomCost){bool ok=rs::roomCostDiagnostic(root,w,costCheck,errors);glfwDestroyWindow(w);glfwTerminate();return ok?0:1;}
        if(roomTour){
            bool passed=rs::runRoomTour(root,w,errors);
            glfwDestroyWindow(w);glfwTerminate();return passed?0:1;
        }
        if(propViewer){
            rs::runPropViewer(root,w,sheets);
            glfwDestroyWindow(w);
            glfwTerminate();
            return errors.load()?1:0;
        }
        const auto assets = root / "assets";
        const bool story=!developer && !benchmark && levelName=="foundation.json";
        struct Resident {
            rs::Pipeline pipeline;
            rs::Preview preview;
            rs::GeometryLab lab;
            rs::Physics physics;
            rs::Campaign campaign;
            explicit Resident(const std::filesystem::path &root):pipeline(root),preview(root/"shaders"){}
        };
        std::vector<std::string> levels;
        if(story){
            nlohmann::json definition;std::ifstream(assets/"levels/puzzles.json")>>definition;
            for(const auto &room:definition.at("rooms"))levels.push_back(room.at("level"));
        }else levels.push_back(levelName);
        std::vector<std::future<rs::Scene>> imports;
        std::vector<std::unique_ptr<Resident>> resident;
        for(const auto &name:levels)
            imports.push_back(std::async(std::launch::async,rs::loadLevel,assets,assets/"levels"/name,developer));
        for(size_t i=0;i<levels.size();++i)resident.push_back(std::make_unique<Resident>(root));
        int active=0,prepared=0;
        auto &startupPipeline=resident.front()->pipeline;
        if(pathBench)startupPipeline.prepareBenchmark();
        glfwSetWindowTitle(w, "REALITY SHIFT | Loading");
        rs::Controls input(w);
        rs::CameraStatus statusIndicator(root);
        rs::EditHud editHud(root);
        std::unique_ptr<rs::CheckpointFile> checkpoint;
        uint64_t savedRevision=0;
        float transition=-1,fallTime=-1,endTime=0;
        bool switchedRoom=false;
        rs::Checkpoint destination{};
        std::unique_ptr<rs::DoorAudio> doorAudio;
        auto testSave=root/"build"/("bridge-input-"+std::to_string(GetCurrentProcessId())+".save");
        if(story)checkpoint=std::make_unique<rs::CheckpointFile>(bridgeInputTest?testSave:root/"campaign.save");
        if(!benchmark)doorAudio=std::make_unique<rs::DoorAudio>();
        if(doorAudio)for(auto &room:resident)room->lab.events.subscribe(doorAudio.get(),[](void *target,const rs::GameEvent &ev){
            if(ev.name=="DOOR_UNLOCKED")static_cast<rs::DoorAudio*>(target)->play();
        });
        if (borderless)
            input.fullscreen();
        rs::Camera camera;
        rs::Bench bench(pathBench);
        bench.room=benchRoom;bench.morphSequence=morphSequence;bench.physSequence=physBench;bench.governorEnabled=benchGovernor;
        rs::FramePacer pacer;
        rs::Telemetry telemetry(w);
        telemetry.settings.preset = preset;
        telemetry.settings.mode = initialMode;
        auto requestedMode = initialMode;
        if(!benchmark && !capExplicit && preset==2)cap=90;
        telemetry.settings.governor=!benchmark||benchGovernor;
        const bool transientSettings=bridgeInputTest || cameraInputTest;
        const auto settingsFile=transientSettings?root/"build"/"bridge-input-defaults.json":root/"settings.json";
        rs::PlayOptions play;
        if(story)for(auto &room:resident)room->lab.events.subscribe(&play,[](void *context,const rs::GameEvent &event){
            if(event.active && (event.name=="KEY_TAKEN" || event.name=="CELL_TAKEN")){
                auto &options=*static_cast<rs::PlayOptions*>(context);
                options.toast=event.name=="KEY_TAKEN"?"Archive key acquired":"Energy cell acquired";
                options.toastEnd=glfwGetTime()+1.7;
            }
        });
        if (!benchmark) {
            play.cap = cap;
            play.preset=preset;play.load(settingsFile);
            if(presetExplicit)play.preset=preset;
            telemetry.settings.preset=play.preset;
            if(doorAudio)doorAudio->volume(play.master*play.sfx*.0001f);
            if(story){play.paused=true;play.page=rs::PlayOptions::Page::Main;play.loading=true;}

            if (capExplicit)
                play.cap = cap;
            else
                cap = play.cap;
            telemetry.settings.fov = play.fov;
            telemetry.settings.governor = play.automatic;
        }
        for(size_t i=1;i<resident.size();++i){
            auto startupSettings=telemetry.settings;
            resident[i]->pipeline.loadGovernor(settingsFile,startupSettings,levels[i]=="room3.json"?3:levels[i]=="room2.json"?2:0);
        }
        startupPipeline.loadGovernor(settingsFile,telemetry.settings,levels[0]=="room3.json"?3:levels[0]=="room2.json"?2:0);
        if(telemetry.settings.governor){
            bench.startTier=telemetry.settings.tier;
            bench.startScale=telemetry.settings.renderScale;
            bench.startSamples=startupPipeline.sceneSamples(telemetry.settings);
            std::printf("governor_start tier=%d render_scale=%.2f msaa=%d\n", bench.startTier, bench.startScale, bench.startSamples);
        }
        rs::GpuMonitor monitor(reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
        telemetry.cap = cap;
        telemetry.vsync = sync;
        glfwSwapInterval(sync);
        telemetry.channel = inspect;
        constexpr double tick = 1.0 / 120.0;
        int64_t rendered = 0;
        int fbw = 0, fbh = 0;
        const int64_t stopFrame = int64_t(limit) + warmup;
        rs::FrameTrace trace(profile ? (limit ? limit : 2048) : 0);
        IO_COUNTERS ioBegin{}, ioEnd{};
        using GetSwapInterval = int(WINAPI *)();
        auto getInterval = reinterpret_cast<GetSwapInterval>(glfwGetProcAddress("wglGetSwapIntervalEXT"));
        bool measuring = false;
        int reportedInterval = -1;
        bool ready = false, snapHeld = false;
        double nextPowerCheck = 0;
        double previous = glfwGetTime(), accumulator = 0;
        bool mouseWasDown=false;
        double previousMenuX=-1,previousMenuY=-1;
        rs::BridgeInputTest bridgeDriver;
        using Page=rs::PlayOptions::Page;
        auto beginPlay=[&](rs::Checkpoint start){
            active=start.room;auto &next=*resident.at(active);next.campaign.restore(start);
            next.physics.restoreRoom(next.lab);camera.previous=camera.current=next.campaign.spawn();
            next.physics.warpPlayer(camera.current);camera.yaw=next.campaign.yaw();camera.pitch=next.campaign.pitch();
            next.lab.update(next.preview,0);savedRevision=next.campaign.version();
            destination=next.campaign.position();checkpoint->save(destination);play.hasSave=true;
            transition=fallTime=-1;endTime=0;play.roomFade=play.fallFade=0;requestedMode=telemetry.settings.mode=rs::ViewMode::Normal;
            play.paused=false;play.toast=nullptr;input.capture(true);input.discardEdges();accumulator=0;
        };
        while (!glfwWindowShouldClose(w) && (!limit || rendered < stopFrame)) {
            auto &world=*resident.at(active);
            auto &pipeline=world.pipeline;auto &preview=world.preview;
            auto &lab=world.lab;auto &physics=world.physics;auto &campaign=world.campaign;
            // Include event dispatch in the budget. A slow WM_* handler can exhaust the
            // deadline before the simulation even starts.
            const double frameStart = glfwGetTime();
            if (profile && ready && rendered >= warmup && !measuring) {
                measuring = true;
                GetProcessIoCounters(GetCurrentProcess(), &ioBegin);
                reportedInterval = getInterval ? getInterval() : -1;
            }
            input.editContext = lab.editing() && !play.paused;
            input.sizeContext=developer && input.editContext && lab.axisAllowed(lab.axisIndex());
            glfwPollEvents();
            bool escape = input.pressed(rs::Action::Quit);
            if (escape && benchmark)
                break;
            auto togglePause = [&] {
                play.paused = !play.paused;
                if (play.paused) {
                    play.recapture = input.captured();
                    play.row = 0;
                    play.cap = telemetry.cap;
                    play.automatic = telemetry.settings.governor;
                }
                input.capture(!play.paused && play.recapture);
                input.discardEdges();
            };
            if(escape && ready && (!story || !campaign.ended() || play.paused)){
                if(play.page==Page::Credits){play.page=Page::Ending;play.row=1;}
                else if(play.paused && play.page==Page::Settings){play.page=play.backPage;play.row=2;}
                else if(!play.paused){play.page=Page::Pause;togglePause();}
                else if(play.page==Page::Pause)togglePause();
            }
            bool up=input.pressed(rs::Action::MenuUp),down=input.pressed(rs::Action::MenuDown);
            bool left=input.pressed(rs::Action::MenuLeft),right=input.pressed(rs::Action::MenuRight);
            bool enter=input.pressed(rs::Action::Confirm);
            bool mouseDown=glfwGetMouseButton(w,GLFW_MOUSE_BUTTON_LEFT)==GLFW_PRESS;
            bool click=mouseDown && !mouseWasDown;mouseWasDown=mouseDown;
            if(play.paused && ready){
                int rows=play.rows();play.row=(play.row+int(down)-int(up)+rows)%rows;
                double x,y;glfwGetCursorPos(w,&x,&y);int ww,wh,fw,fh;
                glfwGetWindowSize(w,&ww,&wh);glfwGetFramebufferSize(w,&fw,&fh);
                float scale=play.hudScale(fw,fh);
                int mx=int(x*fw/(std::max(1,ww)*scale)),my=int(y*fh/(std::max(1,wh)*scale));
                int leftEdge=(int(fw/scale)-play.menuWidth)/2,top=play.menuY(int(fh/scale))+50;
                if((click || previousMenuX!=x || previousMenuY!=y) && mx>=leftEdge && mx<leftEdge+play.menuWidth &&
                   my>=top && my<top+rows*play.rowHeight){
                    play.row=(my-top)/play.rowHeight;enter|=click;
                    if(click && play.page==Page::Settings && play.row<11)left=mx<leftEdge+play.menuWidth/2;
                }
                previousMenuX=x;previousMenuY=y;
                if(play.page==Page::Settings){
                    if(enter && play.row==11){play.page=play.backPage;play.row=2;}
                    else if(left || right || enter){
                        play.adjust(left?-1:1);telemetry.settings.fov=play.fov;
                        telemetry.settings.governor=play.automatic;telemetry.settings.preset=play.preset;
                        telemetry.cap=play.cap;if(doorAudio)doorAudio->volume(play.master*play.sfx*.0001f);
                    }
                }else if(enter){
                    if(play.page==Page::Credits){play.page=Page::Ending;play.row=1;}
                    else if(play.page==Page::Ending){
                        if(play.row==1){play.page=Page::Credits;play.row=0;}
                        else{active=0;play.page=Page::Main;play.row=0;play.roomFade=0;play.hasSave=false;continue;}
                    }
                    else if(play.row==2){play.backPage=play.page;play.page=Page::Settings;play.row=0;}
                    else if(play.page==Page::Main){
                        if(play.row==3)break;
                        if(play.row==0 || (play.row==1 && play.hasSave)){
                            beginPlay(play.row==0?rs::Checkpoint{}:destination);continue;
                        }
                    }else if(play.row==0)togglePause();
                    else if(play.row==1 && story){beginPlay({active,0,false,campaign.stats});continue;}
                    else if(play.row==3){
                        if(!story)break;
                        destination=campaign.position();checkpoint->save(destination);active=0;play.page=Page::Main;play.row=play.hasSave?1:0;
                        transition=fallTime=-1;play.roomFade=play.fallFade=0;requestedMode=telemetry.settings.mode=rs::ViewMode::Normal;continue;
                    }
                }
            }
            if (input.pressed(rs::Action::Mouse) && !benchmark && !play.paused)
                input.capture(!input.captured());
            if (!benchmark && input.pressed(rs::Action::Fullscreen))
                input.fullscreen();
            // Tab and F11 are reserved window controls. Widgets own ordinary
            // shortcuts while editing; captured gameplay always owns look and movement.
            if(story && ready && !play.paused && input.pressed(rs::Action::Help))campaign.requestHint(glfwGetTime());
            const bool activeRoom=!story || (transition<0 && fallTime<0 && !campaign.ended());
            const bool shortcuts =
                activeRoom && !play.paused && !benchmark && (input.captured() || !telemetry.wantsKeyboard());
            constexpr rs::Action viewActions[] = {rs::Action::Normal, rs::Action::Wire, rs::Action::Thermal, rs::Action::Xray, rs::Action::Depth};
            for (int i = 0; i < int(std::size(viewActions)); ++i)
                if (input.pressed(viewActions[i]) && shortcuts) requestedMode = rs::ViewMode(i);
            if (input.pressed(rs::Action::Thinner) && shortcuts)
                telemetry.settings.wireWidth = std::max(.5f, telemetry.settings.wireWidth - .25f);
            if (input.pressed(rs::Action::Thicker) && shortcuts)
                telemetry.settings.wireWidth = std::min(4.f, telemetry.settings.wireWidth + .25f);
            if (input.pressed(rs::Action::Walk) && shortcuts)
                camera.flying = !camera.flying;
            if (input.pressed(rs::Action::Vsync) && shortcuts)
                telemetry.vsync = !telemetry.vsync;
            if (input.pressed(rs::Action::Cap) && shortcuts) {
                constexpr int caps[] = {60, 90, 120, 144, 0};
                auto p =
                    std::find_if(std::begin(caps), std::end(caps), [&](int n) { return n > telemetry.cap; });
                telemetry.cap = p == std::end(caps) ? 0 : *p;
            }
            if (sync != telemetry.vsync) {
                sync = telemetry.vsync;
                glfwSwapInterval(sync);
            }
            int width, height;
            glfwGetFramebufferSize(w, &width, &height);
            if (benchmark && (width != 1920 || height != 1080 || glfwGetWindowAttrib(w, GLFW_ICONIFIED)))
                throw std::runtime_error("Benchmark invalidated by framebuffer size or minimization");
            if (!width || !height || glfwGetWindowAttrib(w, GLFW_ICONIFIED)) {
                pacer.reset();
                glfwWaitEventsTimeout(0.1);
                previous = glfwGetTime();
                continue;
            }
            const double now = glfwGetTime(), elapsed = now - previous;
            previous = now;
            // One reversible envelope. New input retargets the covered midpoint.
            auto &display = telemetry.settings;
            const float delta = float(elapsed / .175);
            if (display.mode != requestedMode) {
                display.dissolve += delta;
                if (display.dissolve >= 1.f) {
                    display.mode = requestedMode;
                    display.dissolve = std::max(0.f, 2.f - display.dissolve);
                }
            } else display.dissolve = std::max(0.f, display.dissolve - delta);
            fbw = width;
            fbh = height;
            if(!ready && imports[prepared].wait_for(std::chrono::seconds(0))==std::future_status::ready){
                // Import glTF on workers. Upload and warm each resident room once while
                // the loading screen is visible. Door transitions only select resident data.
                auto scene=imports[prepared].get();auto &target=*resident[prepared];
                target.lab.developer=developer;target.lab.load(scene);
                if(story)target.campaign.load(assets/"levels/puzzles.json",target.lab,prepared);
                target.physics.load(scene,target.lab);
                target.pipeline.load(scene.lighting,root);
                auto spawn=scene.camera;auto pitch=scene.cameraPitch;
                size_t lod0Triangles=0;
                for(auto &node:scene.nodes)if(node.lod<=0)
                    for(auto mesh:node.meshes)lod0Triangles+=scene.meshes[mesh].indices.size()/3;
                for(auto &socket:target.lab.socketEntities())lod0Triangles+=scene.meshes[socket.mesh].indices.size()/3;
                if((story || levels[prepared]=="room1.json" || levels[prepared]=="room2.json" || levels[prepared]=="room3.json") && lod0Triangles>=45000)
                    throw std::runtime_error("Room exceeds LOD0 triangle budget");
                std::printf("lod0_triangles=%zu ",lod0Triangles);
                size_t cooked=0;for(auto &im:scene.images)cooked+=im.format!=rs::Pixels::Rgba;
                std::printf("level=%s nodes=%zu meshes=%zu materials=%zu textures=%zu BC=%zu\n",
                    levels[prepared].c_str(),scene.nodes.size(),scene.meshes.size(),scene.materials.size(),scene.images.size(),cooked);
                target.preview.upload(std::move(scene));
                if(story){
                    target.campaign.restore({prepared,0,false});target.physics.restoreRoom(target.lab);
                    target.lab.update(target.preview,0.f);
                    target.pipeline.render(target.preview,telemetry,width,height,
                        glm::lookAt(spawn,spawn+glm::vec3(0,0,-1),glm::vec3(0,1,0)),spawn,false);
                    target.pipeline.finishDisplay(telemetry);
                    if(target.lab.traversal.power>=0){
                        // Warm the powered shader and depth sampling before gameplay. Use the same
                        // resident targets as the transition, without advancing the campaign.
                        target.pipeline.powerAperture(true);
                        target.pipeline.render(target.preview,telemetry,width,height,
                            glm::lookAt(spawn,target.lab.traversal.centre,glm::vec3(0,1,0)),spawn,false);
                        target.pipeline.finishDisplay(telemetry);target.pipeline.powerAperture(false);
                    }
                }
                if(++prepared==int(resident.size())){
                    ready=true;glfwSetWindowTitle(w,"REALITY SHIFT");
                    if(story){
                        destination=checkpoint->read();
                        if(destination.room<0 || destination.room>=int(resident.size()))destination={};
                        play.hasSave=!destination.end && std::filesystem::exists(root/"campaign.save");
                        play.row=play.hasSave?1:0;play.loading=false;active=0;
                        if(bridgeInputTest){glfwFocusWindow(w);beginPlay({2,0,false});}
                        previous=glfwGetTime();accumulator=0;
                        continue;
                    }
                    camera.previous=camera.current=spawn;camera.pitch=pitch;
                }
            }
            if (ready && rendered + 1 == warmup)
                std::fflush(stdout);
            if (ready && rendered >= warmup && rendered > 0)
                telemetry.sample(elapsed);
            // Limit recovery after a breakpoint or window drag to eight physics steps.
            if (!play.paused)
                accumulator = std::min(accumulator + elapsed, 8 * tick);
            auto mouse = input.mouseDelta();
            if (!play.paused && activeRoom)
                camera.look(mouse *
                            glm::vec2(play.sensitivity, play.sensitivity * (play.invert ? -1.f : 1.f)));
            const bool onPath=pathBench && ready && rendered>=warmup;
            if(onPath && physBench && !dropStarted){physics.beginDropStudy(lab);dropStarted=true;}
            while (accumulator >= tick) {
                bool jump=input.pressed(rs::Action::Jump) && input.captured() && !benchmark;
                if(ready && activeRoom){
                    if(story && !lab.traversal.platforms.empty()){camera.flying=false;jump=false;}
                    physics.character(camera,input,float(tick),jump,telemetry.settings.headBob);
                    if(story){
                        lab.crossGate(camera.previous,camera.current);
                        if(!lab.traversal.platforms.empty() && camera.current.y<lab.traversal.fallY && fallTime<0)fallTime=0;
                    }
                }
                if(ready){
                    physics.step(float(tick));const auto &data=physics.stats;
                    telemetry.settings.physicsMs=data.stepMs;telemetry.settings.activeBodies=data.active;
                    telemetry.settings.contacts=data.contacts;
                    if(onPath){
                        ++bench.physSteps;bench.physicsSum+=data.stepMs;bench.activeSum+=data.active;
                        bench.contactSum+=data.contacts;bench.sleeping=data.sleeping;
                        bench.maxPenetration=std::max(bench.maxPenetration,data.penetration);
                    }
                }
                accumulator -= tick;
            }

            if(story && !play.paused && fallTime>=0){
                float before=fallTime;fallTime+=float(elapsed);
                play.fallFade=glm::smoothstep(0.f,.17f,fallTime)*(1.f-glm::smoothstep(.22f,.53f,fallTime));
                if(before<.17f && fallTime>=.17f){
                    camera.previous=camera.current=lab.traversal.platforms.at(lab.traversal.safePlatform).spawn;
                    physics.warpPlayer(camera.current);camera.previousBob=camera.currentBob=0;input.discardEdges();
                }
                if(fallTime>=.53f){fallTime=-1;play.fallFade=0;}
            }
            glm::vec3 eye = glm::mix(camera.previous, camera.current, float(accumulator / tick));
            eye.y+=glm::mix(camera.previousBob,camera.currentBob,float(accumulator/tick));
            auto view =
                onPath ? bench.view(now, eye) : camera.view(static_cast<float>(accumulator / tick));
            if(story && ready && play.paused && (play.page==Page::Main || (play.page==Page::Settings && play.backPage==Page::Main))){
                float t=float(std::fmod(now,80.)*6.2831853/80.);
                eye={.16f+.48f*std::sin(t),1.52f+.09f*std::sin(t*.99f),3.52f+.26f*std::cos(t)};
                view=glm::lookAt(eye,glm::vec3(-.65f,1.27f,-2.62f),glm::vec3(0,1,0));
            }
            if(story && transition>=0 && transition<.62f){
                glm::vec3 forward=-glm::vec3(glm::transpose(glm::mat3(view))[2]);
                auto displacement=forward*(.58f*glm::smoothstep(0.f,.62f,transition));
                eye+=displacement;view=glm::translate(view,-displacement);
            }
            if(monitor.sample(now) && onPath){
                bench.clockSum+=monitor.mhz;++bench.clockSamples;bench.maxClock=monitor.maxMHz;
                bench.maxTemp=std::max(bench.maxTemp,monitor.temp);bench.throttleFlags|=monitor.flags;
            }
            telemetry.settings.thermalSlow=(monitor.flags&0x20)!=0;
            if (onPath && now >= nextPowerCheck) {
                SYSTEM_POWER_STATUS power{};
                if (!GetSystemPowerStatus(&power) || power.ACLineStatus != 1)
                    throw std::runtime_error("AC power lost during benchmark");
                nextPowerCheck = now + 1.;
            }
            const double submitStart = onPath ? glfwGetTime() : 0;
            glm::vec3 aim(-view[0][2],-view[1][2],-view[2][2]);
            physics.interpolate(lab,float(accumulator/tick));
            bool dab=input.brushPressed(),carryKey=input.pressed(rs::Action::Carry);
            const double interactionStart=glfwGetTime();
            bool wasHeld=physics.holding();
            float holdWheel=wasHeld && !developer?input.takeWheel():0;
            if (activeRoom && ready && !play.paused && (onPath || (!benchmark && input.captured())) && !lab.editing() && !wasHeld)
                physics.aim(lab, telemetry.settings.mode, eye, aim);
            else
                lab.aimed = lab.pressTarget = -1;
            if(story && activeRoom && ready && input.captured() && !play.paused && !wasHeld && !lab.editing())campaign.observe(telemetry.settings.mode,lab.observed);
            if (!play.paused)
                lab.controls(input, eye, aim, activeRoom && !benchmark && ready, dab && !wasHeld, telemetry.settings.mode,
                             height, telemetry.settings.fov);
            bool rotateBridge=input.pressed(rs::Action::Up) && input.captured();
            // A free cursor leaves the held object at its current aim. Only a valid
            // bridge insertion accepts E there, with keyboard ownership and focus.
            bool freeHold=wasHeld && !input.captured();
            if(freeHold)carryKey=carryKey && lab.bridgePreview>=0 && lab.canInsert &&
                glfwGetWindowAttrib(w,GLFW_FOCUSED) && !telemetry.wantsKeyboard();
            if (!play.paused)
                physics.carry(lab, telemetry.settings.mode, eye, aim, activeRoom && ready && !benchmark && (input.captured() || freeHold),
                              carryKey, dab && wasHeld, holdWheel,rotateBridge,!freeHold);
            const bool measureMorph=onPath && morphSequence;
            const double startEdit=measureMorph?glfwGetTime():0.;
            if(measureMorph){
                if(morphStart<0){if(lab.editables().empty())throw std::runtime_error("--morph requires an editable body");
                    morphStart=now;lab.editables()[0].position=lab.editables()[0].spec.position;lab.editables()[0].moved=true;}
                lab.scripted(now-morphStart);
            }
            if (!play.paused)
                lab.advance(float(elapsed));
            physics.synchronize(lab,measureMorph?0:-1);
            if (!play.paused)
                lab.finishEdit(input.leftButton() || input.rightButton());
            const size_t uploaded=lab.update(preview,float(elapsed));
            telemetry.settings.interactionMs=(glfwGetTime()-interactionStart)*1000.;
            if(onPath){bench.interactionMs+=telemetry.settings.interactionMs;++bench.interactionFrames;}
            if(story && ready && !play.paused){
                {
                    int oldRoom=campaign.roomIndex();
                    if(transition<0 && !campaign.ended())campaign.stats.seconds+=elapsed;
                    if(transition<0)campaign.update();
                    if(campaign.ended()){
                        endTime+=float(elapsed);play.roomFade=glm::smoothstep(0.f,.55f,endTime);
                        if(endTime>=.55f){
                            play.showEnding(campaign.stats);destination=campaign.position();
                            checkpoint->save(destination);if(!transientSettings)play.save(settingsFile);input.capture(false);input.discardEdges();
                        }
                    }
                    if(campaign.roomIndex()!=oldRoom){transition=0;switchedRoom=false;}
                    if(transition>=0){
                        transition+=float(elapsed);
                        play.roomFade=glm::smoothstep(.36f,.62f,transition)*(1-glm::smoothstep(.70f,1.02f,transition));
                        if(transition>=.62f && !switchedRoom){
                            destination=campaign.position();active=destination.room;
                            auto &next=*resident.at(active);next.campaign.restore(destination);next.physics.restoreRoom(next.lab);
                            camera.previous=camera.current=next.campaign.spawn();next.physics.warpPlayer(camera.current);
                            camera.yaw=next.campaign.yaw();camera.pitch=next.campaign.pitch();
                            if(!next.lab.traversal.platforms.empty())camera.flying=false;
                            next.lab.update(next.preview,0.f);checkpoint->save(destination);
                            savedRevision=next.campaign.version();
                            display.mode=requestedMode=rs::ViewMode::Normal;display.dissolve=0;
                            switchedRoom=true;input.discardEdges();continue;
                        }
                        if(transition>=1.02f){transition=fallTime=-1;play.roomFade=play.fallFade=0;}
                    }
                }
                if(savedRevision!=campaign.version()){
                    if(!play.toast || play.toastEnd<now+1.5){
                        play.toast="Step solved";play.toastEnd=now+1.7;
                    }
                    checkpoint->save(campaign.position());savedRevision=campaign.version();
                }
            }
            if(measureMorph){
                double cost=glfwGetTime()-startEdit;
                bench.morphSeconds+=cost;bench.morphBytes+=uploaded;
                bench.morphMaxSeconds=std::max(bench.morphMaxSeconds,cost);
                if(uploaded){bench.morphActiveSeconds+=cost;++bench.morphFrames;}
            }
            pipeline.powerAperture((pathBench && benchRoom==3) || (lab.traversal.power>=0 && lab.props.signals[lab.traversal.power]));
            pipeline.render(preview, telemetry, width, height, view, eye, onPath);
            if(onPath){bench.peakTier=std::max(bench.peakTier,telemetry.settings.tier);bench.minScale=std::min(bench.minScale,telemetry.settings.renderScale);}
            const double overlayStart = profile ? glfwGetTime() : 0;
            if (ready && telemetry.settings.colliders)
                physics.debugDraw(glm::perspectiveRH_ZO(glm::radians(telemetry.settings.fov),
                                                        float(width) / height, 150.f, .05f) *
                                  view);
            play.viewMode=int(telemetry.settings.mode);
            if(play.hud && !play.paused)statusIndicator.draw(width, height, input.captured(), camera.flying, telemetry.settings.mode);
            if (ready && !benchmark && !play.paused && input.captured()) {
                play.offer(lab.editing() ? 1 : physics.holding() ? 2 : 0, now);
            }
            if (now >= play.hintEnd)
                play.hint = -1;
            if ((ready || play.loading) && !benchmark && (play.hud || play.paused || play.roomFade>0 || play.fallFade>0 || (story && campaign.ended())))
                editHud.draw(width, height, lab, input.captured(), physics.holding(),
                             glm::perspectiveRH_ZO(glm::radians(telemetry.settings.fov),
                                                   float(width) / height, 150.f, .05f) *
                                 view,
                             eye, play);
            pipeline.finishDisplay(telemetry);
            if (!pathBench && !play.paused)
                telemetry.overlay(!input.captured());
            if (ready)
                ++rendered;
            bool snap = !benchmark && glfwGetKey(w, GLFW_KEY_F12) == GLFW_PRESS;
            if ((snap && !snapHeld) ||
                (ready && screenshot && rendered == (limit ? stopFrame : int64_t(warmup) + 1))) {
                const auto file = root / "screenshots" /
                                  (std::string(rs::modeNames[int(telemetry.settings.mode)]) + "-" +
                                   std::to_string(static_cast<long long>(
                                       std::chrono::system_clock::now().time_since_epoch().count())) +
                                   ".png");
                rs::captureFrame(file, width, height);
                std::printf("capture=%s camera=(%.4f,%.4f,%.4f) yaw=%.3f pitch=%.3f captured=%d raw=%d "
                            "fly=%d ui_mouse=%d ui_keys=%d\n",
                            file.string().c_str(), camera.current.x, camera.current.y, camera.current.z,
                            camera.yaw, camera.pitch, input.captured(), input.rawActive(), camera.flying,
                            telemetry.wantsMouse(), telemetry.wantsKeyboard());
                std::fflush(stdout);
            }
            snapHeld = snap;
            const double swapStart = (profile || onPath) ? glfwGetTime() : 0;
            glfwSwapBuffers(w);
            if(bridgeInputTest && ready && active==2 &&
               bridgeDriver.advance(w,input,camera,lab,physics,campaign,play.paused && play.page==Page::Ending && play.completed))break;
            const double capStart = (profile || onPath) ? glfwGetTime() : 0;
            if (onPath) {
                for (size_t i = 0; i < 3; ++i)
                    bench.sections[i] += pipeline.cpuSections[i];
                bench.submitSeconds += swapStart - submitStart;
                bench.swapSeconds += capStart - swapStart;
            }
            pacer.wait(frameStart, telemetry.cap);
            if (onPath && bench.complete(glfwGetTime())) {
                SYSTEM_POWER_STATUS power{};
                if (!GetSystemPowerStatus(&power) || power.ACLineStatus != 1)
                    throw std::runtime_error("Benchmark ended without AC power");
                if (errors.load())
                    throw std::runtime_error("OpenGL error invalidated benchmark");
                const auto means=pipeline.mean(); // Drain the last timestamp slots before reading the tail.
                bench.write(root,preset,means,pipeline.shadowRefreshMs(),pipeline.tailReport(),initialMode);
                break;
            }
            if (profile)
                trace.record({frameStart, now, overlayStart, swapStart, capStart, glfwGetTime()},
                             ready && rendered > warmup, glfwGetWindowAttrib(w, GLFW_FOCUSED) != 0,
                             telemetry.lastSceneGpuMs());
        }
        if(story && ready && (!play.paused || play.page==Page::Pause || (play.page==Page::Settings && play.backPage==Page::Pause)))checkpoint->save(resident[active]->campaign.position());
        if(bridgeInputTest){checkpoint.reset();std::filesystem::remove(testSave);
            if(!bridgeDriver.passed())throw std::runtime_error("FAIL bridge input interrupted");
        }
        if (!transientSettings && !benchmark && !errors.load()) {
            play.cap = telemetry.cap;
            play.automatic = telemetry.settings.governor;
            play.save(settingsFile);
        }
        if(!transientSettings && !errors.load())resident[active]->pipeline.saveGovernor(settingsFile);
        if (measuring)
            GetProcessIoCounters(GetCurrentProcess(), &ioEnd);
        std::printf("high_resolution_waitable=%d granted_1ms=%d\n", pacer.highResolutionTimer(),
                    pacer.periodActive());
        if (measuring) {
            std::printf("wgl_interval=%d process_read_ops=%llu process_write_ops=%llu\n", reportedInterval,
                        ioEnd.ReadOperationCount - ioBegin.ReadOperationCount,
                        ioEnd.WriteOperationCount - ioBegin.WriteOperationCount);
        }
        std::printf("framebuffer=%dx%d warmup=%d vsync=%d cap=%d\n", fbw, fbh, warmup, int(sync),
                    telemetry.cap);
        std::printf("camera_m=(%.3f,%.3f,%.3f) raw_mouse_available=%d\n", camera.current.x, camera.current.y,
                    camera.current.z, glfwRawMouseMotionSupported());
        if (profile)
            trace.write(root / "build");
        auto s = telemetry.summarize();
        std::printf(
            "rolling_frames=%d mean_ms=%.3f p99_ms=%.3f low_1pct_fps=%.2f scene_gpu_ms=%.4f gpu_p99_ms=%.4f "
            "draws=%d triangles=%d gl_errors=%d\n",
            s.frames, s.meanMs, s.p99Ms, s.lowFps, s.gpuMs, s.gpuP99Ms, s.draws, s.triangles, errors.load());
    } catch (const std::exception &e) {
        std::fprintf(stderr, "%s\n", e.what());
        status = 1;
    }
    glfwDestroyWindow(w);
    glfwTerminate();
    return errors ? 1 : status;
}
