#include "Physics/Physics.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <glm/gtc/quaternion.hpp>
#include "Scene/Scene.hpp"
#include "Renderer/Program.hpp"
#include "Levels/Level.hpp"
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include "Core/Controls.hpp"
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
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
    GLuint vao{},vbo{},shader{};int lineCount=0;
    Layers layers;
    TempAllocatorImpl temp{8*1024*1024};
    JobSystemThreadPool jobs{cMaxPhysicsJobs,cMaxPhysicsBarriers,2};
    PhysicsSystem world;
    Ref<CharacterVirtual> player;
    float grace=0;
    std::vector<Dynamic> bodies;
    std::vector<BodyID> statics;
    Impl(){world.Init(2048,0,4096,2048,layers,layers,layers);}
    ~Impl(){player=nullptr;glDeleteVertexArrays(1,&vao);glDeleteBuffers(1,&vbo);glDeleteProgram(shader);auto &bi=world.GetBodyInterface();
        for(auto &b:bodies){bi.RemoveBody(b.id);bi.DestroyBody(b.id);}
        for(auto id:statics){bi.RemoveBody(id);bi.DestroyBody(id);}
    }
};
Physics::Physics(){RegisterDefaultAllocator();Factory::sInstance=new Factory;RegisterTypes();p=std::make_unique<Impl>();}
Physics::~Physics(){p.reset();UnregisterTypes();delete Factory::sInstance;Factory::sInstance=nullptr;}
void Physics::load(const Scene &scene){
    std::vector<glm::vec3> lines;
    auto &bi=p->world.GetBodyInterface();
    for(auto &c:scene.colliders){
        RefConst<JPH::Shape> shape;
        if(c.hull.empty())shape=new BoxShape(jv(c.size*.5f),.01f);
        else{
            Array<Vec3> points;for(auto pt:c.hull)points.push_back(jv(pt));
            auto built=ConvexHullShapeSettings(points,.01f).Create();
            if(built.HasError())throw std::runtime_error("Invalid collider "+c.name);
            shape=built.Get();
        }
        BodyCreationSettings settings(shape,jv(c.center),Quat::sIdentity(),EMotionType::Static,0);
        settings.mFriction=.75f;
        auto id=bi.CreateAndAddBody(settings,EActivation::DontActivate);
        if(id.IsInvalid())throw std::runtime_error("Cannot create "+c.name);
        p->statics.push_back(id);
        JPH::Shape::GetTrianglesContext context;
        shape->GetTrianglesStart(context,AABox::sBiggest(),jv(c.center)+shape->GetCenterOfMass(),Quat::sIdentity(),Vec3::sReplicate(1));
        Float3 vertices[96];int n;
        while((n=shape->GetTrianglesNext(context,32,vertices)))for(int k=0;k<n;++k)
            for(int j:{0,1,1,2,2,0}){auto pt=vertices[3*k+j];lines.emplace_back(pt.x,pt.y,pt.z);}
    }
    p->world.OptimizeBroadPhase();
    auto dir=resourceRoot()/"shaders";
    p->shader=loadProgram(dir/"collider.vert",dir/"collider.frag");
    glCreateVertexArrays(1,&p->vao);glCreateBuffers(1,&p->vbo);
    if(!lines.empty())glNamedBufferStorage(p->vbo,lines.size()*sizeof(glm::vec3),lines.data(),0);
    glVertexArrayVertexBuffer(p->vao,0,p->vbo,0,sizeof(glm::vec3));glEnableVertexArrayAttrib(p->vao,0);
    glVertexArrayAttribFormat(p->vao,0,3,GL_FLOAT,GL_FALSE,0);glVertexArrayAttribBinding(p->vao,0,0);
    p->lineCount=int(lines.size());
}
void Physics::debugDraw(const glm::mat4 &vp)const{
    glUseProgram(p->shader);glProgramUniformMatrix4fv(p->shader,0,1,GL_FALSE,glm::value_ptr(vp));
    glBindVertexArray(p->vao);glDrawArrays(GL_LINES,0,p->lineCount);
}
void Physics::character(Camera &camera,const Controls &input,float dt,bool jump){
    if(camera.flying){
        p->player=nullptr;p->grace=0;camera.step(input,dt);return;
    }
    if(!p->player){
        CharacterVirtualSettings cfg;cfg.mShape=new CapsuleShape(.55f,.35f);cfg.mShapeOffset=Vec3(0,.9f,0);
        cfg.mMaxSlopeAngle=DegreesToRadians(45);cfg.mInnerBodyShape=cfg.mShape;cfg.mInnerBodyLayer=1;
        cfg.mSupportingVolume=Plane(Vec3::sAxisY(),-.35f);
        p->player=new CharacterVirtual(&cfg,jv(camera.current-glm::vec3(0,1.65f,0)),Quat::sIdentity(),&p->world);
    }
    camera.previous=camera.current;
    float yaw=glm::radians(camera.yaw);
    glm::vec3 f(std::cos(yaw),0,std::sin(yaw)),r(-f.z,0,f.x);
    auto wish=f*float(int(input.held(Action::Forward))-int(input.held(Action::Back)))+
              r*float(int(input.held(Action::Right))-int(input.held(Action::Left)));
    if(glm::dot(wish,wish)>0)wish=glm::normalize(wish)*(input.held(Action::Fast)?6.f:2.4f);
    auto &c=*p->player;c.UpdateGroundVelocity();auto velocity=gv(c.GetLinearVelocity());
    bool grounded=c.GetGroundState()==CharacterBase::EGroundState::OnGround && velocity.y<=.1f;
    p->grace=grounded?.10f:std::max(0.f,p->grace-dt);
    glm::vec3 lateral(velocity.x,0,velocity.z),delta=wish-lateral;
    lateral+=delta*std::min(1.f,(grounded?22.f:8.f)*dt/std::max(.0001f,glm::length(delta)));
    lateral.y=grounded?c.GetGroundVelocity().GetY():velocity.y;
    if(jump && p->grace>0){lateral.y=4.2f;p->grace=0;}
    lateral.y-=9.81f*dt;c.SetLinearVelocity(jv(lateral));
    CharacterVirtual::ExtendedUpdateSettings walk;walk.mWalkStairsStepUp=Vec3(0,.35f,0);
    c.ExtendedUpdate(dt,p->world.GetGravity(),walk,p->world.GetDefaultBroadPhaseLayerFilter(1),
        p->world.GetDefaultLayerFilter(1),{},{},p->temp);
    camera.current=gv(c.GetPosition())+glm::vec3(0,1.65f,0);
}
void Physics::step(float dt){
    for(auto &b:p->bodies)b.previous=b.current;
    if(p->world.Update(dt,1,&p->temp,&p->jobs)!=EPhysicsUpdateError::None)throw std::runtime_error("Jolt update capacity exceeded");
    auto &bi=p->world.GetBodyInterface();
    for(auto &b:p->bodies){RVec3 x;Quat q;bi.GetPositionAndRotation(b.id,x,q);b.current={gv(x),gq(q)};}
}
}
