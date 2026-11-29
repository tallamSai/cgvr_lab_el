#include "Puzzle/Campaign.hpp"
#include "Geometry/GeometryLab.hpp"
#include "Levels/Level.hpp"
#include <cstdio>
#include <stdexcept>
#include <windows.h>
namespace rs {
int puzzleTest(){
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
        fixture->game.requestHint(1);auto hint=fixture->game.hint(1);fixture->game.requestHint(2);
        require(hint && fixture->game.hint(2)==hint,"hint cooldown");
        fixture->game.requestHint(21);require(fixture->game.hint(21)!=hint,"hint escalation");
        press("DOOR_UNLOCKED",normal);press("KEY_TAKEN",normal);
        require(fixture->game.stepIndex()==0,"early door or hidden key accepted");
        press("CABINET_TOGGLED",normal);press("KEY_TAKEN",xray);press("BUTTON_PRESSED",wire);
        seat("Gauge socket",true);require(fixture->game.stepIndex()==3,"pedestal");
        // Round-trip the real save codec through a test-only file. Leave the player save alone.
        auto path=resourceRoot()/"build"/("puzzle-test-"+std::to_string(GetCurrentProcessId())+".save");
        {CheckpointFile file(path);file.save(fixture->game.position());}
        {CheckpointFile file(path);enterRoom(file.read());}
        std::filesystem::remove(path);
        require(fixture->game.stepIndex()==3 && fixture->lab.props.signals[fixture->lab.props.slot("key_carried")] && fixture->lab.editables()[0].seated,"Continue");
        press("DOOR_UNLOCKED",normal);require(fixture->game.roomIndex()==1,"archive exit");
        std::puts("PASS Room 1: key, wire contact, calibration socket, save/Continue and exit");
        enterRoom(fixture->game.position());press("",thermal,2);
        require(fixture->game.stepIndex()==0 && !fixture->lab.props.signals[fixture->lab.props.slot("interlock_complete")],"wrong switch order");
        for(int order:{1,2,3})press("",thermal,order);
        require(fixture->game.stepIndex()==1,"ordered switches");
        fixture->game.observe(thermal,"Induction cube");fixture->game.update();require(fixture->game.stepIndex()==1,"wrong inspection mode");
        fixture->game.observe(xray,"Induction cube");fixture->game.update();
        seat("Generator socket",false);require(fixture->game.stepIndex()==2,"wrong generator shape");
        seat("Generator socket",true);press("EXIT_USED",normal);require(fixture->game.roomIndex()==2,"generator exit");
        std::puts("PASS Room 2: rejected wrong order and wrong shape, X-ray inspection, generator and exit");
        enterRoom(fixture->game.position());seat("Bridge socket",true);press("CONTAINER_TOGGLED",ViewMode::Depth);
        fixture->game.observe(thermal,"Field cell");fixture->game.update();press("CELL_TAKEN",thermal);
        require(fixture->game.stepIndex()==2 && !fixture->lab.props.signals[fixture->lab.props.slot("cell_taken")],"cell needs both signatures");
        fixture->game.observe(xray,"Field cell");fixture->game.update();press("CELL_TAKEN",xray);
        press("CELL_INSERTED",normal);require(!fixture->game.ended() && fixture->game.stepIndex()==4,"early insertion");
        seat("Stabilizer socket",true);press("CELL_INSERTED",normal);fixture->lab.evaluateSockets();
        require(fixture->game.ended() && fixture->lab.props.signals[fixture->lab.props.slot("Stabilizer socket")],"END");
        fixture->game.restore({2,0,false});require(!fixture->game.ended() && !fixture->lab.props.signals[fixture->lab.props.slot("cell_carried")] && !fixture->lab.editables()[2].seated,"room restart");
        enterRoom({});require(fixture->game.roomIndex()==0 && fixture->game.stepIndex()==0,"new game");
        std::puts("PASS Room 3: bridge, depth release, dual signatures, cylinder, cell, END and restart");
        return 0;
    }catch(const std::exception &e){std::fprintf(stderr,"FAIL Room %d: %s\n",roomNumber,e.what());return 1;}
}
}
