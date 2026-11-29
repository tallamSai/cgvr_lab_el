#include "Geometry/GeometryLab.hpp"
#include "Physics/Physics.hpp"
#include "Levels/Level.hpp"
#include <cstdio>
#include <cstring>
#include <stdexcept>
namespace rs {
int GeometryLab::editTest() {
    try {
        auto check = [](bool ok, const char *why) {
            if (!ok)
                throw std::runtime_error(why);
        };
        {
        Scene scene;
        scene.sockets.push_back({"goal", "cube", {}, {.4f, .3f, 2.4f}, glm::vec3(.002f)});
        scene.editables.push_back({"test", "goal", {}, {.7f, .7f, .7f}});
        GeometryLab lab;
        lab.developer=true;
        scene.editables.front().tool=EditTool::Resize;
        lab.load(scene);
        lab.selected = 0;
        auto &o = lab.objects[0];
        o.rotation = glm::angleAxis(.43f, glm::normalize(glm::vec3(1, 2, 3)));
        Physics physics;
        physics.load(scene, lab, false);
        auto &history = lab.history[0];
        struct Snapshot {
            std::vector<Vertex> vertices;
            glm::vec3 position;
        };
        std::vector<Snapshot> states;
        auto remember = [&] { states.push_back({o.shape.geometry().vertices, o.position}); };
        auto change = [&](auto action) {
            lab.beginEdit();
            action();
            auto desired = o.shape.parameters();
            physics.synchronize(lab);
            check(desired == o.shape.parameters(), "unobstructed collider rejected");
            check(glm::all(glm::lessThan(
                      glm::abs(physics.collisionDimensions(0) - o.shape.collider().dimensions()),
                      glm::vec3(.0005f))),
                  "collision bounds");
            o.shape.uploaded();
            lab.finishEdit(false);
            remember();
        };
        remember();
        const char *numbers[] = {"0.400", "0.300", "2.400"};
        glm::vec3 required(.4, .3, 2.4);
        for (int k = 0; k < 3; ++k) {
            lab.axis = k;
            change([&] { check(lab.enterSize(numbers[k]), "parse size"); });
            check(std::abs(o.shape.collider().dimensions()[k] - required[k]) < .0005f, "size error");
        }
        lab.axis = 0;
        check(lab.enterSize("40cm") && !lab.enterSize("40cm?"), "centimetre parser");
        std::puts("PASS numeric entry and local dimensions within 0.5 mm");
        for (float f : {0.f, .25f, .50f, .75f, 1.f, 1.5f, 2.f}) {
            if (o.shape.blend() != f)
                change([&] { o.shape.setBlend(f); });
            check(glm::all(
                      glm::lessThan(glm::abs(o.shape.collider().dimensions() - required), glm::vec3(.0005f))),
                  "blend bounds");
        }
        std::puts("PASS analytic blends and committed Jolt bounds");
        for (int sign : {-1, 1}) {
            auto opposite = o.position + o.rotation * lab.face(0, -sign);
            auto start = o.position + o.rotation * lab.face(0, sign);
            change([&] {
                lab.initialSize = o.shape.collider().dimensions().x;
                lab.dragSign = sign;
                lab.pullFace(.081f, true);
                lab.dragSign = 0;
            });
            check(glm::distance(opposite, o.position + o.rotation * lab.face(0, -sign)) < .0005f,
                  "opposite face drift");
            check(std::abs(glm::distance(start, o.position + o.rotation * lab.face(0, sign)) - .08f) < .0005f,
                  "pull distance");
        }
        std::puts("PASS rotated handle pulls and fixed opposite faces");
        for (float amount : {.02f, -.01f, .02f})
            change([&] {
                SurfaceHit hit;
                check(o.shape.pick({0, 0, 3}, {0, 0, -1}, hit), "surface hit");
                o.shape.sculpt(hit, .18f, amount);
            });
        lab.axis = 2;
        change([&] { check(lab.enterSize("3.8"), "sculpted resize"); });
        check(std::abs(o.shape.collider().dimensions().z - 3.8f) < .0005f, "sculpted extent");
        for (auto d : o.shape.displacements())
            check(glm::length(d * o.shape.parameters().size) <= .100001f, "brush displacement limit");
        std::puts("PASS push and pull strokes and sculpted resize");
        auto verify = [&](const Snapshot &s) {
            const auto &v = o.shape.geometry().vertices;
            check(s.position == o.position && v.size() == s.vertices.size() &&
                      std::memcmp(v.data(), s.vertices.data(), v.size() * sizeof(Vertex)) == 0,
                  "vertex or pose identity");
        };
        for (size_t i = states.size() - 1; i > 0; --i) {
            check(history.travel(o, false), "undo");
            verify(states[i - 1]);
        }
        for (size_t i = 1; i < states.size(); ++i) {
            check(history.travel(o, true), "redo");
            verify(states[i]);
        }
        for (int i = 0; i < 55; ++i) {
            history.begin(o);
            o.position.x += .01f;
            history.finish(o);
        }
        int count = 0;
        while (history.travel(o, false))
            ++count;
        check(count == 50, "history capacity");
        std::puts("PASS bit-identical undo and redo, 50 retained edits");
        }
        const auto assets=resourceRoot()/"assets";
        auto room=loadLevel(assets,assets/"levels/foundation.json");
        GeometryLab player;player.load(room);
        check(player.objects.size()==4,"expected four player puzzle objects");
        int resizeCount=0,stretchCount=0,sphereCount=0,cylinderCount=0;
        for(int i=0;i<4;++i){
            player.selected=i;
            auto &body=player.objects[i];
            check(room.nodes[body.node].outline,"missing editable outline");
            check(!player.enterSize("0.63"),"numeric input leaked to player");
            const auto before=body.shape.collider().dimensions();
            if(body.spec.tool==EditTool::Resize){
                check(player.playerWheel(-6),"uniform wheel");
                check(glm::length(body.shape.collider().dimensions()-glm::vec3(.4f))<.0001f,"cube exact fit");
            }else if(body.spec.tool==EditTool::StretchAxis){
                check(player.playerWheel(42),"bridge wheel");
                check(glm::length(body.shape.collider().dimensions()-glm::vec3(2.4f,before.y,before.z))<.0001f,"bridge exact span");
            }else check(!player.playerWheel(3),"wheel mutated morph-only object");
            player.cyclePuzzleShape();
            if(player.morphAllowed()){
                auto goal=player.sockets[body.socket].shape;
                check(body.shape.targetShape()==goal,"wrong morph target");
                sphereCount+=goal==Shape::Sphere;cylinderCount+=goal==Shape::Cylinder;
                player.cyclePuzzleShape();check(body.shape.targetShape()==Shape::Cube,"morph return");
            }else{
                check(body.shape.targetShape()==Shape::Cube,"resize can morph");
                resizeCount+=body.spec.tool==EditTool::Resize;stretchCount+=body.spec.tool==EditTool::StretchAxis;
            }
        }
        check(resizeCount==1 && stretchCount==1 && sphereCount==1 && cylinderCount==1,"tool inventory");
        auto &body=player.objects[0];auto &undo=player.history[0];
        for(int i=0;i<12;++i){undo.begin(body);body.position.x+=.01f;undo.finish(body);}
        int count=0;while(undo.travel(body,false))++count;
        check(count==10,"player history capacity");
        std::puts("PASS uniform scale, one-axis stretch, binary morphs, Normal outlines and ten player undo steps");
        // Start from the same loaded chamber contracts as a normal session.
        player.selected=-1;
        for(auto &o:player.objects){o.shape.reset();o.position=o.spec.position;o.rotation={1,0,0,0};}
        Physics gameplay;gameplay.load(room,player,false);
        auto control=[&](std::string_view event,int order=0){
            for(int i=0;i<int(player.props.controls.size());++i){
                const auto &c=player.props.controls[i];
                if(order?c.order==order:c.event==event)return i;
            }
            throw std::runtime_error("Missing interaction control");
        };
        auto use=[&](int id,ViewMode mode,glm::vec3 approach){
            auto point=player.buttons[id].position;
            auto eye=point+approach,dir=glm::normalize(-approach);
            gameplay.aim(player,mode,eye,dir);
            if(player.pressTarget!=id)return false;
            gameplay.carry(player,mode,eye,dir,true,true,false);
            return true;
        };
        auto flag=[&](const char *name){return bool(player.props.signals.at(player.props.slot(name)));};
        const glm::vec3 front(0,0,.84f);
        int key=control("KEY_TAKEN"),cell=control("CELL_TAKEN"),door=control("DOOR_UNLOCKED");
        player.pressTarget=door;
        check(std::string_view(player.usePrompt())=="Locked" && !*player.discoveredHint(),"undiscovered hint");
        check(use(door,ViewMode::Normal,front) && *player.discoveredHint() && !flag("door_open"),"locked reader hint");
        check(!use(key,ViewMode::Xray,front),"closed cabinet occlusion");
        check(use(control("CABINET_TOGGLED"),ViewMode::Normal,front),"cabinet handle");
        player.advance(.5f);gameplay.synchronize(player);
        check(!use(key,ViewMode::Normal,front) && use(key,ViewMode::Xray,front),"X-ray key pickup");
        check(use(door,ViewMode::Normal,front) && flag("door_open") && !flag("key_carried"),"door unlock");
        check(use(control("LOCKER_TOGGLED"),ViewMode::Normal,front),"locker handle");
        int wire=control("BUTTON_PRESSED");
        check(!use(wire,ViewMode::Depth,front) && use(wire,ViewMode::Wire,front),"wire-only use");
        int first=control("",1),second=control("",2),third=control("",3);
        check(!use(first,ViewMode::Normal,front) && use(second,ViewMode::Thermal,front),"thermal interlock input");
        check(player.events.recent().name=="SWITCH_ORDER_RESET" && player.props.sequences[0].flash>0,"wrong switch");
        for(auto id:{first,second,third})check(use(id,ViewMode::Thermal,front),"ordered switch");
        check(player.events.recent().name=="SWITCH_ORDER_OK" && flag("interlock_complete"),"switch completion");
        int lid=control("CONTAINER_TOGGLED");
        check(!use(lid,ViewMode::Wire,front) && use(lid,ViewMode::Depth,front),"depth release");
        player.advance(1.f);gameplay.synchronize(player);
        glm::vec3 above(0,.55f,0);
        check(!use(cell,ViewMode::Normal,above) && player.available(cell,ViewMode::Xray) &&
              use(cell,ViewMode::Thermal,above),"cell pickup through open lid");
        check(use(control("CELL_INSERTED"),ViewMode::Normal,front) && flag("cell_inserted") && !flag("cell_carried"),"cell insertion");
        check(!player.available(key,ViewMode::Xray) && !player.available(cell,ViewMode::Thermal),"consumed pickup");
        std::puts("PASS mode-aware Jolt aim/use, occlusion, inventory, lock hints, door, cabinet, locker, panel and cell events");
        // Put each body near its real socket then use the carry input route for the last placement.
        for(int i:{1,3}){
            auto &o=player.objects[i];auto &seat=player.sockets[o.socket];
            o.shape.setShape(seat.shape);o.shape.advance(1.f);
            o.position=seat.spec.position+glm::vec3(0,.38f,0);o.moved=true;
            gameplay.synchronize(player,i);
            check(glm::distance(o.position,seat.spec.position)<.41f,"socket staging");
            auto eye=o.position+glm::vec3(0,.25f,.95f);
            auto mode=i==1?ViewMode::Normal:ViewMode::Wire;
            auto dir=glm::normalize(o.position-eye);gameplay.aim(player,mode,eye,dir);
            gameplay.carry(player,mode,eye,dir,true,true,false);check(gameplay.holding(),"take shaped body");
            dir=glm::normalize(seat.spec.position-eye);
            if(i==3){gameplay.carry(player,ViewMode::Normal,eye,dir,true,false,false);check(!player.canInsert,"wire receiver gating");}
            gameplay.carry(player,mode,eye,dir,true,true,false);
            for(int tick=0;tick<30;++tick)gameplay.step(1.f/120);
            gameplay.interpolate(player,1.f);
            check(o.seated && !gameplay.holding(),"seat via E");
            player.evaluateSockets();check(player.props.signals[seat.spec.output],"socket power");
        }
        std::puts("PASS sphere insertion powers generator and wire cylinder insertion activates charged portal");
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL --edit-test: %s\n", e.what());
        return 1;
    }
}
int GeometryLab::carryTest(){
    try{
        Scene scene;
        ModeVisibility visible;visible.interactable.fill(true);
        scene.sockets.push_back({"seat","cube",{0,1,-1.5f},glm::vec3(.4f),glm::vec3(.002f),visible});
        scene.editables.push_back({"cube","seat",{0,1,0},glm::vec3(.4f),120,visible,EditTool::Resize});
        StaticCollider wall;wall.name="carry-test wall";wall.center={0,1,-2.25f};wall.size={5,4,.2f};
        scene.colliders.push_back(wall);
        GeometryLab lab;lab.load(scene);Physics physics;physics.load(scene,lab,false);
        glm::vec3 dir(0,0,-1),eye(0,1,1);
        physics.aim(lab,ViewMode::Normal,eye,dir);physics.carry(lab,ViewMode::Normal,eye,dir,true,true,false);
        if(!physics.holding())throw std::runtime_error("pickup");
        for(int i=0;i<120;++i){
            eye.z=1.f-1.32f*float(i)/119;
            physics.carry(lab,ViewMode::Normal,eye,dir,true,false,true);
            physics.step(1.f/120);physics.interpolate(lab,1);
        }
        auto &o=lab.objects[0];
        if(!physics.holding() || std::abs(o.position.z) <.9f)throw std::runtime_error("kinematic following or throw suppression");
        physics.carry(lab,ViewMode::Normal,eye,dir,true,true,false);
        for(int i=0;i<30;++i){physics.step(1.f/120);physics.interpolate(lab,1);}
        float error=glm::distance(o.position,scene.sockets[0].position),angle=glm::degrees(glm::angle(o.rotation));
        if(!o.seated || physics.holding() || error>=.002f || angle>=1.f)throw std::runtime_error("placement pose");
        physics.aim(lab,ViewMode::Normal,eye,dir);
        physics.carry(lab,ViewMode::Normal,eye,dir,true,true,false);
        for(int i=0;i<90;++i){
            physics.carry(lab,ViewMode::Normal,eye,dir,true,false,false,i==0?20.f:0.f);
            physics.step(1.f/120);physics.interpolate(lab,1);
        }
        if(!physics.holding() || o.position.z< -1.953f || o.position.z> -1.9f)throw std::runtime_error("hold distance or wall sweep");
        eye={2,1,1};
        for(int i=0;i<100;++i){physics.carry(lab,ViewMode::Normal,eye,dir,true,false,false);physics.step(1.f/120);physics.interpolate(lab,1);}
        physics.carry(lab,ViewMode::Normal,eye,dir,true,true,false);
        if(o.seated || physics.holding())throw std::runtime_error("gentle drop");
        bool respawned=false;
        for(int i=0;i<240 && !respawned;++i){physics.synchronize(lab);physics.step(1.f/120);physics.interpolate(lab,1);
            respawned=o.reveal==0 && glm::distance(o.position,o.spec.position)<.002f;}
        if(!respawned)throw std::runtime_error("out-of-bounds respawn");
        std::printf("PASS wall sweep, drop, respawn, upright pickup, movement and eased placement: %.4f mm, %.4f degrees\n",error*1000,angle);
        return 0;
    }catch(const std::exception &ex){std::fprintf(stderr,"FAIL --carry-test: %s\n",ex.what());return 1;}
}
} // namespace rs
