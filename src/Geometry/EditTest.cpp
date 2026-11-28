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
        const auto assets=resourceRoot()/"assets";
        auto room=loadLevel(assets,assets/"levels/foundation.json");
        GeometryLab player;player.load(room);
        check(player.objects.size()==4,"expected four player puzzle objects");
        int resizeCount=0,stretchCount=0,sphereCount=0,cylinderCount=0;
        for(int i=0;i<4;++i){
            player.selected=i;
            auto &body=player.objects[i];
            check(room.nodes[body.node].outline,"missing editable outline");
            for(int k=0;k<3;++k){
                player.axis=k;auto before=body.shape.parameters();
                bool allowed=body.spec.tool==EditTool::Resize || (body.spec.tool==EditTool::StretchAxis && k==body.spec.axis);
                check(player.enterSize("0.63")==allowed,"axis permission");
                if(!allowed)check(body.shape.parameters()==before,"denied axis mutated mesh");
            }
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
        count=0;while(undo.travel(body,false))++count;
        check(count==10,"player history capacity");
        std::puts("PASS four puzzle tools, restricted axes, binary morphs, Normal outlines and ten player undo steps");
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL --edit-test: %s\n", e.what());
        return 1;
    }
}
} // namespace rs
