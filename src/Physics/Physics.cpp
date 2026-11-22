#include "Physics/Physics.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <glm/gtc/quaternion.hpp>
#include <stdexcept>
#include <vector>
namespace rs {
using namespace JPH;
namespace {
struct Layers : BroadPhaseLayerInterface,ObjectLayerPairFilter,ObjectVsBroadPhaseLayerFilter {
    uint GetNumBroadPhaseLayers() const override{return 2;}
    BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer l)const override{return BroadPhaseLayer(uint8(l));}
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char *GetBroadPhaseLayerName(BroadPhaseLayer l)const override{return l.GetValue()?"Moving":"World";}
#endif
    bool ShouldCollide(ObjectLayer a,ObjectLayer b)const override{return a||b;}
    bool ShouldCollide(ObjectLayer a,BroadPhaseLayer b)const override{return a||b.GetValue();}
};
Vec3 jv(glm::vec3 v){return {v.x,v.y,v.z};}
glm::vec3 gv(Vec3Arg v){return {v.GetX(),v.GetY(),v.GetZ()};}
glm::quat gq(QuatArg q){return {q.GetW(),q.GetX(),q.GetY(),q.GetZ()};}
struct Pose {glm::vec3 pos{};glm::quat rot{1,0,0,0};};
struct Dynamic {BodyID id;Pose previous,current;};
}
struct Physics::Impl {
    Layers layers;
    TempAllocatorImpl temp{8*1024*1024};
    JobSystemThreadPool jobs{cMaxPhysicsJobs,cMaxPhysicsBarriers,2};
    PhysicsSystem world;
    std::vector<Dynamic> bodies;
    std::vector<BodyID> statics;
    Impl(){world.Init(2048,0,4096,2048,layers,layers,layers);}
    ~Impl(){auto &bi=world.GetBodyInterface();
        for(auto &b:bodies){bi.RemoveBody(b.id);bi.DestroyBody(b.id);}
        for(auto id:statics){bi.RemoveBody(id);bi.DestroyBody(id);}
    }
};
Physics::Physics(){RegisterDefaultAllocator();Factory::sInstance=new Factory;RegisterTypes();p=std::make_unique<Impl>();}
Physics::~Physics(){p.reset();UnregisterTypes();delete Factory::sInstance;Factory::sInstance=nullptr;}
void Physics::step(float dt){
    for(auto &b:p->bodies)b.previous=b.current;
    if(p->world.Update(dt,1,&p->temp,&p->jobs)!=EPhysicsUpdateError::None)throw std::runtime_error("Jolt update capacity exceeded");
    auto &bi=p->world.GetBodyInterface();
    for(auto &b:p->bodies){RVec3 x;Quat q;bi.GetPositionAndRotation(b.id,x,q);b.current={gv(x),gq(q)};}
}
}
