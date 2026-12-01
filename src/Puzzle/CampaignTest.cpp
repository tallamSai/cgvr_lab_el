#include "Puzzle/Campaign.hpp"
#include "Geometry/GeometryLab.hpp"
#include "Levels/Level.hpp"
#include <cstdio>
#include "Physics/Physics.hpp"
#include "Core/Controls.hpp"
#include "Core/PlayOptions.hpp"
#include <chrono>
#include <stdexcept>
#include <windows.h>
namespace rs {
// Reproduce a placement from the near dock with the authored colliders and
// player carry reach. The event-only playthrough exercises the campaign separately.
static void checkBridgeDock(const Scene &scene, GeometryLab &lab) {
    Physics world;
    world.load(scene, lab, false);
    auto &beam=lab.editables().at(0);
    const auto &seat=lab.socketEntities().at(beam.socket).spec;
    beam.shape.resize(seat.dimensions);
    world.synchronize(lab,0);
    if(glm::distance(world.collisionDimensions(0),seat.dimensions)>.004f)throw std::runtime_error("Room 3 bridge stretch clearance");
    glm::vec3 eye=beam.position+glm::vec3(0,1.32f,1.05f);
    glm::vec3 aim=glm::normalize(beam.position-eye);
    world.aim(lab,ViewMode::Normal,eye,aim);
    world.carry(lab,ViewMode::Normal,eye,aim,true,true,false);
    if(!world.holding())throw std::runtime_error("Room 3 bridge pickup");
    const glm::vec3 nearDock(-.63f,2.02f,1.81f);
    auto advance=[&]{world.step(1.f/120);world.interpolate(lab,1);};
    Camera player;
    player.current=nearDock;player.flying=false;
    // Include the standing player capsule when testing socket clearance.
    world.walk(player,glm::vec3(0),1.f/120,false,false);
    const auto start=eye;
    for(int i=0;i<360;++i){
        // Lift clear of the deck, walk to the lit tread and lower the end into its channel.
        eye=glm::mix(start,nearDock,glm::clamp((i-45)/120.f,0.f,1.f));
        const glm::vec3 level(0,0,-1);
        aim=glm::normalize(glm::mix(level,glm::normalize(seat.position-eye),glm::clamp((i-165)/75.f,0.f,1.f)));
        world.carry(lab,ViewMode::Normal,eye,aim,true,false,false,i==0?10.f:0.f);
        advance();
    }
    if(!lab.canInsert){
        std::fprintf(stderr,"Bridge at %.2f %.2f %.2f when lowering to the socket\n",beam.position.x,beam.position.y,beam.position.z);
    }
    world.carry(lab,ViewMode::Normal,eye,aim,true,true,false);
    for(int i=0;i<45;++i)advance();
    if(!beam.seated || glm::distance(beam.position,seat.position)>.002f){
        std::fprintf(stderr,"Bridge centre after approach %.2f %.2f %.2f\n",beam.position.x,beam.position.y,beam.position.z);
        throw std::runtime_error("Room 3 bridge docking from playable near deck");
    }
    auto walkTo=[&](glm::vec2 target){
        for(int tick=0;tick<420;++tick){
            glm::vec2 delta=target-glm::vec2(player.current.x,player.current.z);
            if(glm::length(delta)<.07f)return;
            delta=glm::normalize(delta)*2.4f;
            world.walk(player,{delta.x,0,delta.y},1.f/120,false,false);
            advance();
            if(player.current.y < .9f)break;
        }
        throw std::runtime_error("Room 3 bridge walking route");
    };
    walkTo({0,1.43f});walkTo({0,-1.44f});walkTo({-.66f,-1.98f});
    walkTo({-.66f,-2.82f});walkTo({0,-3.5f});walkTo({0,-5.14f});
    if(lab.traversal.safePlatform!=1)throw std::runtime_error("Room 3 far landing");
    std::puts("PASS Jolt bridge placement, both landings and walking through the portal frame");
}
int puzzleTest(bool playthrough){
    const auto start=std::chrono::steady_clock::now();
    int roomNumber=1;
    try{
        const auto assets=resourceRoot()/"assets";
        struct Fixture {GeometryLab lab;Campaign game;};
        std::unique_ptr<Fixture> fixture;
        auto enterRoom=[&](Checkpoint point){
            roomNumber=point.room+1;fixture=std::make_unique<Fixture>();
            auto scene=loadLevel(assets,assets/"levels"/("room"+std::to_string(roomNumber)+".json"));
            fixture->lab.load(scene);fixture->game.load(assets/"levels/puzzles.json",fixture->lab,point.room);
            fixture->game.restore(point);
            if(!playthrough && roomNumber==3 && point.step==0){
                checkBridgeDock(scene,fixture->lab);
                fixture->game.restore(point);
            }
        };
        enterRoom({});
        auto require=[](bool ok,const char *why){if(!ok)throw std::runtime_error(why);};
        auto press=[&](std::string_view name,ViewMode mode,int order=0){
            for(size_t i=0;i<fixture->lab.props.controls.size();++i){
                auto &c=fixture->lab.props.controls[i];
                if((order?c.order==order:c.event==name)){fixture->lab.press(i,mode);fixture->game.update();return;}
            }
            throw std::runtime_error("Missing test control");
        };
        auto seat=[&](std::string_view name,bool correct){
            for(auto &o:fixture->lab.editables())if(o.spec.socket==name){
                auto &s=fixture->lab.socketEntities()[o.socket];
                o.shape.resize(s.spec.dimensions);o.shape.setShape(correct?s.shape:Shape::Cube);o.shape.advance(1);
                o.position=s.spec.position;o.seated=true;fixture->lab.evaluateSockets();fixture->game.update();return;
            }
            throw std::runtime_error("Missing socket test body");
        };
        auto normal=ViewMode::Normal,xray=ViewMode::Xray,wire=ViewMode::Wire,thermal=ViewMode::Thermal;
        fixture->game.restore({});
        if(!playthrough){
            fixture->game.requestHint(1);auto hint=fixture->game.hint(1);fixture->game.requestHint(2);
            require(hint && fixture->game.hint(2)==hint,"hint cooldown");
            fixture->game.requestHint(21);require(fixture->game.hint(21)!=hint,"hint escalation");
            press("DOOR_UNLOCKED",normal);press("KEY_TAKEN",normal);
            require(fixture->game.stepIndex()==0,"early door or hidden key accepted");
        }
        press("CABINET_TOGGLED",normal);press("KEY_TAKEN",xray);press("BUTTON_PRESSED",wire);
        seat("Gauge socket",true);require(fixture->game.stepIndex()==3,"pedestal");
        // Round-trip the real save codec through a test-only file. Leave the player save alone.
        auto path=resourceRoot()/"build"/("puzzle-test-"+std::to_string(GetCurrentProcessId())+".save");
        if(!playthrough){
            {CheckpointFile file(path);file.save(fixture->game.position());}
            {CheckpointFile file(path);enterRoom(file.read());}
            std::filesystem::remove(path);
            require(fixture->game.stepIndex()==3 && fixture->lab.props.signals[fixture->lab.props.slot("key_carried")] && fixture->lab.editables()[0].seated,"Continue");
        }
        press("DOOR_UNLOCKED",normal);require(fixture->game.roomIndex()==1,"archive exit");
        std::puts("PASS Room 1: key, wire contact, calibration socket and exit");
        enterRoom(fixture->game.position());if(!playthrough)press("",thermal,2);
        require(fixture->game.stepIndex()==0 && !fixture->lab.props.signals[fixture->lab.props.slot("interlock_complete")],"wrong switch order");
        for(int order:{1,2,3})press("",thermal,order);
        require(fixture->game.stepIndex()==1,"ordered switches");
        if(!playthrough){
            fixture->game.observe(thermal,"Induction cube");fixture->game.update();
            require(fixture->game.stepIndex()==1,"wrong inspection mode");
        }
        fixture->game.observe(xray,"Induction cube");fixture->game.update();
        if(!playthrough){seat("Generator socket",false);require(fixture->game.stepIndex()==2,"wrong generator shape");}
        seat("Generator socket",true);press("EXIT_USED",normal);require(fixture->game.roomIndex()==2,"generator exit");
        std::puts("PASS Room 2: thermal interlock, X-ray inspection, generator and exit");
        enterRoom(fixture->game.position());
        auto &t=fixture->lab.traversal;const auto front=t.centre+glm::vec3(0,0,.3),back=t.centre-glm::vec3(0,0,.3);
        if(!playthrough){
            fixture->lab.crossGate(front,back);fixture->game.update();
            require(fixture->game.stepIndex()==0,"inactive portal");
            t.recordLanding(t.platforms.at(1).spawn-glm::vec3(0,1.65f,0));t.recordLanding({0,-1,0});
            require(t.safePlatform==1,"remember last platform across a fall");
        }
        seat("Bridge socket",true);press("CONTAINER_TOGGLED",ViewMode::Depth);
        fixture->game.observe(thermal,"Field cell");fixture->game.update();if(!playthrough)press("CELL_TAKEN",thermal);
        require(fixture->game.stepIndex()==2 && !fixture->lab.props.signals[fixture->lab.props.slot("cell_taken")],"cell needs both signatures");
        fixture->game.observe(xray,"Field cell");fixture->game.update();press("CELL_TAKEN",xray);
        if(!playthrough){press("CELL_INSERTED",normal);require(!fixture->game.ended() && fixture->game.stepIndex()==4,"early insertion");}
        seat("Stabilizer socket",true);press("CELL_INSERTED",wire);fixture->lab.evaluateSockets();
        require(!fixture->game.ended() && fixture->lab.props.signals[t.power],"cell must power the aperture before escape");
        if(!playthrough){
            fixture->lab.crossGate(front+glm::vec3(2,0,0),back+glm::vec3(2,0,0));
            fixture->lab.crossGate(back,front);fixture->game.update();require(!fixture->game.ended(),"rim or reverse crossing");
        }
        fixture->lab.crossGate(front,back);fixture->game.update();
        require(fixture->game.ended() && fixture->lab.props.signals[fixture->lab.props.slot("Stabilizer socket")],"END");
        PlayOptions ending;ending.showEnding(fixture->game.stats);
        require(ending.page==PlayOptions::Page::Ending && ending.completed && !ending.hasSave,"ending menu");
        if(playthrough){
            std::printf("PASS Room 3: activated portal and walked through\nPASS playthrough total_time_s=%.3f\n",
                std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
            return 0;
        }
        {CheckpointFile file(path);file.save(fixture->game.position());}
        {CheckpointFile file(path);auto saved=file.read();require(saved.end && saved.stats.hints==2,"completed save and accepted hint count");}
        std::filesystem::remove(path);
        fixture->game.restore({2,0,false});require(!fixture->game.ended() && !fixture->lab.props.signals[fixture->lab.props.slot("cell_carried")] && !fixture->lab.editables()[0].seated,"room restart");
        enterRoom({});require(fixture->game.roomIndex()==0 && fixture->game.stepIndex()==0,"new game");
        std::puts("PASS Room 3: bridge, depth release, dual signatures, cylinder, cell, END and restart");
        return 0;
    }catch(const std::exception &e){std::fprintf(stderr,"FAIL %s room=%d total_time_s=%.3f %s\n",playthrough?"playthrough":"puzzle-test",roomNumber,std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count(),e.what());return 1;}
}
}
