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
        auto scene=loadLevel(assets,assets/"levels/foundation.json");GeometryLab lab;lab.load(scene);
        Campaign game;game.load(assets/"levels/puzzles.json",lab);
        auto require=[](bool ok,const char *why){if(!ok)throw std::runtime_error(why);};
        auto press=[&](std::string_view name,ViewMode mode,int order=0){
            for(size_t i=0;i<lab.props.controls.size();++i){
                auto &c=lab.props.controls[i];
                if((order?c.order==order:c.event==name)){lab.press(i,mode);game.update();return;}
            }
            throw std::runtime_error("Missing test control");
        };
        auto seat=[&](std::string_view name,bool correct){
            for(auto &o:lab.editables())if(o.spec.socket==name){
                auto &s=lab.socketEntities()[o.socket];
                o.shape.resize(s.spec.dimensions);o.shape.setShape(correct?s.shape:Shape::Cube);o.shape.advance(1);
                o.position=s.spec.position;o.seated=true;lab.evaluateSockets();game.update();return;
            }
            throw std::runtime_error("Missing socket test body");
        };
        auto normal=ViewMode::Normal,xray=ViewMode::Xray,wire=ViewMode::Wire,thermal=ViewMode::Thermal;
        game.restore({});
        game.requestHint(1);auto hint=game.hint(1);game.requestHint(2);
        require(hint && game.hint(2)==hint,"hint cooldown");
        game.requestHint(21);require(game.hint(21)!=hint,"hint escalation");
        press("DOOR_UNLOCKED",normal);press("KEY_TAKEN",normal);
        require(game.stepIndex()==0,"early door or hidden key accepted");
        press("CABINET_TOGGLED",normal);press("KEY_TAKEN",xray);press("BUTTON_PRESSED",wire);
        seat("Gauge socket",true);require(game.stepIndex()==3,"pedestal");
        // Round-trip the real save codec through a test-only file. Leave the player save alone.
        auto path=resourceRoot()/"build"/("puzzle-test-"+std::to_string(GetCurrentProcessId())+".save");
        {CheckpointFile file(path);file.save(game.position());}
        {CheckpointFile file(path);game.restore(file.read());}
        std::filesystem::remove(path);
        require(game.stepIndex()==3 && lab.props.signals[lab.props.slot("key_carried")] && lab.editables()[0].seated,"Continue");
        press("DOOR_UNLOCKED",normal);require(game.roomIndex()==1,"archive exit");
        std::puts("PASS Room 1: key, wire contact, calibration socket, save/Continue and exit");
        roomNumber=2;game.restore(game.position());press("",thermal,2);
        require(game.stepIndex()==0 && !lab.props.signals[lab.props.slot("interlock_complete")],"wrong switch order");
        for(int order:{1,2,3})press("",thermal,order);
        require(game.stepIndex()==1,"ordered switches");
        game.observe(thermal,"Induction cube");game.update();require(game.stepIndex()==1,"wrong inspection mode");
        game.observe(xray,"Induction cube");game.update();
        seat("Generator socket",false);require(game.stepIndex()==2,"wrong generator shape");
        seat("Generator socket",true);press("EXIT_USED",normal);require(game.roomIndex()==2,"generator exit");
        std::puts("PASS Room 2: rejected wrong order and wrong shape, X-ray inspection, generator and exit");
        roomNumber=3;game.restore(game.position());seat("Bridge socket",true);press("CONTAINER_TOGGLED",ViewMode::Depth);
        game.observe(thermal,"Field cell");game.update();press("CELL_TAKEN",thermal);
        require(game.stepIndex()==2 && !lab.props.signals[lab.props.slot("cell_taken")],"cell needs both signatures");
        game.observe(xray,"Field cell");game.update();press("CELL_TAKEN",xray);
        press("CELL_INSERTED",normal);require(!game.ended() && game.stepIndex()==4,"early insertion");
        seat("Stabilizer socket",true);press("CELL_INSERTED",normal);lab.evaluateSockets();
        require(game.ended() && lab.props.signals[lab.props.slot("Stabilizer socket")],"END");
        game.restore({2,0,false});require(!game.ended() && !lab.props.signals[lab.props.slot("cell_carried")] && !lab.editables()[2].seated,"room restart");
        game.restore({});require(game.roomIndex()==0 && game.stepIndex()==0,"new game");
        std::puts("PASS Room 3: bridge, depth release, dual signatures, cylinder, cell, END and restart");
        return 0;
    }catch(const std::exception &e){std::fprintf(stderr,"FAIL Room %d: %s\n",roomNumber,e.what());return 1;}
}
}
