#include "Geometry/GeometryLab.hpp"
#include "Physics/Physics.hpp"
#include <cstdio>
#include <cstring>
#include <stdexcept>
namespace rs {
namespace {
void check(bool ok,const char *label){if(!ok)throw std::runtime_error(label);}
struct ExpectedEdit {
    std::vector<Vertex> vertices;
    glm::vec3 position;
    int anchor;
};
}
int GeometryLab::editTest(){
    try {
        Scene scene;
        scene.sockets.push_back({"test","cube",{},{.4f,.3f,2.4f}});
        scene.editables.push_back({"editable","test",{},{.7f,.7f,.7f}});
        GeometryLab lab;
        lab.load(scene);lab.selected=0;
        auto &object=lab.objects[0];
        object.rotation=glm::angleAxis(.67f,glm::normalize(glm::vec3(1,2,3)));
        Physics physics;
        physics.load(scene,lab,false);
        auto &history=lab.histories[0];
        std::vector<ExpectedEdit> states;
        auto remember=[&]{states.push_back({object.shape.geometry().vertices,object.position,lab.anchor});};
        auto change=[&](auto action){
            lab.beginEdit();action();
            auto intended=object.shape.parameters();
            physics.synchronize(lab);
            check(intended==object.shape.parameters(),"collider rejected an unobstructed edit");
            auto error=glm::abs(physics.collisionDimensions(0)-object.shape.collider().dimensions());
            check(glm::all(glm::lessThan(error,glm::vec3(.0005f))),"collider bounds differ from mesh");
            object.shape.uploaded();
            lab.finishHistory(false);remember();
        };
        remember();
        const char *entries[]={"0.400","0.300","2.400"};
        const glm::vec3 wanted(.4f,.3f,2.4f);
        for(int k=0;k<3;++k){
            lab.axis=k;
            change([&]{lab.cycleAnchor();});
            auto fixed=object.position+object.rotation*lab.anchorPoint();
            change([&]{check(lab.enterSize(entries[k]),"numeric entry");});
            check(glm::distance(fixed,object.position+object.rotation*lab.anchorPoint())<.00001f,"rotated anchor moved");
            check(std::abs(object.shape.collider().dimensions()[k]-wanted[k])<.0005f,"numeric dimension");
        }
        check(!lab.enterSize("40cm?") && !lab.enterSize("nan"),"malformed entry");
        lab.axis=0;check(lab.enterSize("40cm"),"cm entry");
        std::puts("PASS numeric metres/cm, local dimensions and all rotated anchors");
        for(float value:{0.f,.25f,.5f,.75f,1.f,1.5f,2.f}){
            if(value!=object.shape.blend())change([&]{object.shape.setBlend(value);});
            check(object.shape.blend()==value && glm::all(glm::lessThan(glm::abs(object.shape.collider().dimensions()-wanted),glm::vec3(.0005f))),"blend altered bounds");
        }
        std::puts("PASS reproducible blend endpoints and intermediate dimensions");
        SurfaceHit hit;
        check(object.shape.pick({0,0,3},{0,0,-1},hit),"brush missed cylinder");
        check(!object.shape.pick({.19f,2,1.18f},{0,-1,0},hit),"picked empty bounding-box corner");
        for(auto mode:{BrushMode::Push,BrushMode::Pull,BrushMode::Push,BrushMode::Smooth,BrushMode::Flatten}){
            change([&]{
                check(object.shape.pick({0,0,3},{0,0,-1},hit),"lost surface");
                object.shape.sculpt(hit,.2f,.018f,mode,0,.10f);
            });
        }
        std::puts("PASS triangle picking, mirrored brush tools and committed Jolt bounds");
        auto verify=[&](const ExpectedEdit &state){
            const auto &v=object.shape.geometry().vertices;
            check(v.size()==state.vertices.size() && std::memcmp(v.data(),state.vertices.data(),v.size()*sizeof(Vertex))==0,"vertex arrays differ");
            check(object.position==state.position && lab.anchor==state.anchor,"history pose or anchor");
        };
        for(size_t i=states.size()-1;i>0;--i){
            check(history.travel(object,lab.anchor,false),"undo stack ended early");verify(states[i-1]);
        }
        check(!history.travel(object,lab.anchor,false),"unexpected undo");
        for(size_t i=1;i<states.size();++i){
            check(history.travel(object,lab.anchor,true),"redo stack ended early");verify(states[i]);
        }
        object.shape.reset();
        lab.axis=0;lab.anchor=1;lab.uniform=true;
        check(lab.enterSize("0.350") && glm::distance(object.shape.collider().dimensions(),glm::vec3(.35f))<.0005f,"uniform scale");
        lab.uniform=false;lab.preserveVolume=true;
        float volume=.35f*.35f*.35f;
        check(lab.enterSize("0.700"),"constant-volume resize");
        auto d=object.shape.collider().dimensions();
        check(std::abs(d.x*d.y*d.z-volume)<.000001f,"volume changed");
        lab.preserveVolume=false;
        check(lab.resizeSelected(.396f) && std::abs(object.shape.collider().dimensions().x-.4f)<.00001f,"5 mm assist");
        check(lab.enterSize("0.397") && std::abs(object.shape.collider().dimensions().x-.397f)<.00001f,"numeric override");
        std::puts("PASS uniform scale, preserved volume and snap override");
        for(int i=0;i<140;++i){
            lab.beginEdit();lab.cycleAnchor();lab.finishHistory(false);
        }
        int count=0;while(history.travel(object,lab.anchor,false))++count;
        check(count==128,"history capacity");
        std::puts("PASS bit-identical undo and redo of every vertex, 128 retained edits");
        return 0;
    }catch(const std::exception &e){
        std::fprintf(stderr,"FAIL --edit-test: %s\n",e.what());return 1;
    }
}
}
