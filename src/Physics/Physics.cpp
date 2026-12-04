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
#include "Geometry/GeometryLab.hpp"
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include "Renderer/Program.hpp"
#include "Levels/Level.hpp"
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Geometry/ConvexHullBuilder.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include "Physics/ShapeStorage.hpp"
#include "Core/Controls.hpp"
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <atomic>
#include <chrono>
#include <stdexcept>
#include <vector>
namespace rs {
using namespace JPH;
namespace {
struct Layers : BroadPhaseLayerInterface, ObjectLayerPairFilter, ObjectVsBroadPhaseLayerFilter {
    uint GetNumBroadPhaseLayers() const override { return 2; }
    BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer l) const override { return BroadPhaseLayer(uint8(l)); }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char *GetBroadPhaseLayerName(BroadPhaseLayer l) const override {
        return l.GetValue() ? "Moving" : "World";
    }
#endif
    bool ShouldCollide(ObjectLayer a, ObjectLayer b) const override { return a || b; }
    bool ShouldCollide(ObjectLayer a, BroadPhaseLayer b) const override { return a || b.GetValue(); }
};
Vec3 jv(glm::vec3 v) { return {v.x, v.y, v.z}; }
glm::vec3 gv(Vec3Arg v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
glm::quat gq(QuatArg q) { return {q.GetW(), q.GetX(), q.GetY(), q.GetZ()}; }
struct Pose {
    glm::vec3 pos{};
    glm::quat rot{1, 0, 0, 0};
};
struct Dynamic {
    BodyID id;
    Pose previous, current;
    MorphMesh accepted;
    bool kinematic = false, previewShape = false;
    RefConst<JPH::Shape> original,goal;
};
RefConst<JPH::Shape> meshHull(const Array<Vec3> &points, float density, int depth = 0) {
    ConvexHullShapeSettings hull(points, 0.f);
    hull.mHullTolerance = .0001f;
    hull.mDensity = density;
    auto result = hull.Create();
    if (result.HasError())
        return nullptr;
    auto *convex = static_cast<const ConvexHullShape *>(result.Get().GetPtr());
    if (convex->GetNumPoints() < ConvexHullShape::cMaxPointsInHull)
        return result.Get();
    // Jolt can silently simplify at 256 vertices. Clip the full convex polytope
    // through its interior; the two closed hulls tile the same volume exactly.
    ConvexHullBuilder builder(points);
    const char *error = nullptr;
    if (depth >= 6 ||
        builder.Initialize(INT_MAX, hull.mHullTolerance, error) != ConvexHullBuilder::EResult::Success)
        return nullptr;
    if (builder.GetNumVerticesUsed() <= ConvexHullShape::cMaxPointsInHull)
        return result.Get();
    Vec3 centre;
    float volume;
    builder.GetCenterOfMassAndVolume(centre, volume);
    int axis = depth % 3;
    Array<Vec3> halves[2];
    for (auto v : points) {
        if (v[axis] <= centre[axis])
            halves[0].push_back(v);
        if (v[axis] >= centre[axis])
            halves[1].push_back(v);
    }
    for (auto *face : builder.GetFaces()) {
        auto *edge = face->mFirstEdge;
        do {
            auto a = points[edge->mStartIdx], b = points[edge->mNextEdge->mStartIdx];
            if (a[axis] < centre[axis] && b[axis] > centre[axis]) {
                auto cut = a + (b - a) * ((centre[axis] - a[axis]) / (b[axis] - a[axis]));
                halves[0].push_back(cut);
                halves[1].push_back(cut);
            }
            edge = edge->mNextEdge;
        } while (edge != face->mFirstEdge);
    }
    StaticCompoundShapeSettings compound;
    for (auto &half : halves) {
        auto part = meshHull(half, density, depth + 1);
        if (!part)
            return nullptr;
        compound.AddShape(Vec3::sZero(), Quat::sIdentity(), part);
    }
    auto joined = compound.Create();
    if (joined.HasError())
        return nullptr;
    return joined.Get();
}
RefConst<JPH::Shape> collisionShape(const Editable &o) {
    auto &b = o.shape.collider();
    auto h = .5f * b.dimensions();
    Ref<ConvexShape> result;
    if (!b.sculpted && !b.transitioning) {
        if (b.shape == rs::Shape::Cube)
            result = new BoxShape(jv(h), 0.f);
        else if (b.shape == rs::Shape::Sphere && glm::length(h - glm::vec3(h.x)) < .0001f)
            result = new SphereShape(h.x);
        else if (b.shape == rs::Shape::Cylinder && std::abs(h.x - h.z) < .0001f)
            result = new CylinderShape(h.y, h.x, 0.f);
    }
    if (result) {
        result->SetDensity(o.spec.density);
        return result.GetPtr();
    }
    Array<Vec3> points;
    const auto &vertices = o.shape.geometry().vertices;
    points.reserve(vertices.size());
    for (const auto &vertex : vertices)
        points.push_back(jv(vertex.position));
    return meshHull(points, o.spec.density);
}
Quat jq(glm::quat q) { return {q.x, q.y, q.z, q.w}; }
} // namespace
struct ContactStats final : ContactListener {
    std::atomic<unsigned> pairs{0};
    std::atomic<float> peak{0};
    void sample(const ContactManifold &m) {
        float v = peak.load(std::memory_order_relaxed);
        while (v < m.mPenetrationDepth &&
               !peak.compare_exchange_weak(v, m.mPenetrationDepth, std::memory_order_relaxed)) {
        }
    }
    void OnContactAdded(const Body &, const Body &, const ContactManifold &m, ContactSettings &) override {
        ++pairs;
        sample(m);
    }
    void OnContactPersisted(const Body &, const Body &, const ContactManifold &m,
                            ContactSettings &) override {
        sample(m);
    }
    void OnContactRemoved(const SubShapeIDPair &) override { --pairs; }
};
struct Physics::Impl {
    ContactStats contacts;
    GLuint vao{}, vbo{}, shader{};
    int lineCount = 0;
    Layers layers;
    TempAllocatorImpl temp{8 * 1024 * 1024};
    JobSystemThreadPool jobs{cMaxPhysicsJobs, cMaxPhysicsBarriers, 2};
    PhysicsSystem world;
    Ref<CharacterVirtual> player;
    double characterMs = 0;
    float bobPhase = 0, grace = 0, stuck = 0, heldMass = 0;
    int held = -1;
    GeometryLab *lab=nullptr;
    bool upright=false;
    int snapping=-1;
    float snapTime=0;
    bool bridgeSnap=false;
    glm::quat carryRotation{1,0,0,0},snapRotation{1,0,0,0};
    float liftHeight=0;
    glm::vec3 snapPoint(float t) const {
        if(!bridgeSnap)return glm::mix(snapStart,snapEnd,t);
        glm::vec3 aboveStart=snapStart,aboveEnd=snapEnd;
        aboveStart.y=aboveEnd.y=liftHeight;
        if(t<.2f)return glm::mix(snapStart,aboveStart,t/.2f);
        if(t<.52f)return glm::mix(aboveStart,aboveEnd,(t-.2f)/.32f);
        if(t<.7f)return aboveEnd;
        return glm::mix(aboveEnd,snapEnd,(t-.7f)/.3f);
    }
    glm::quat snapFacing(float t) const {
        return glm::slerp(snapRotation,glm::quat(1,0,0,0),glm::smoothstep(.52f,.70f,t));
    }
    glm::vec3 snapStart{},snapEnd{},worldMin{},worldMax{};
    float distance=1.2f;
    glm::vec3 direction{0,0,-1};
    glm::vec3 holdTarget{}, eye{};
    std::vector<Dynamic> bodies;
    std::vector<BodyID> statics;
    struct HingeBody {BodyID body;int joint;glm::vec3 center;float phase=0;};
    std::vector<HingeBody> hinges;
    struct PickupCollider {BodyID id;int hide,mount;glm::vec3 center,offset;bool added=true,mounted=false;};
    std::vector<PickupCollider> pickups;
    Impl() {
        world.Init(2048, 0, 4096, 2048, layers, layers, layers);
        auto solver = world.GetPhysicsSettings();
        solver.mNumPositionSteps = 4;
        solver.mNumVelocitySteps = 12;
        solver.mPenetrationSlop = .002f;
        world.SetContactListener(&contacts);
        solver.mTimeBeforeSleep = .65f;
        world.SetPhysicsSettings(solver);
    }
    ~Impl() {
        player = nullptr;
        if (vao)
            glDeleteVertexArrays(1, &vao);
        if (vbo)
            glDeleteBuffers(1, &vbo);
        if (shader)
            glDeleteProgram(shader);
        auto &bi = world.GetBodyInterface();
        for (auto &b : bodies) {
            bi.RemoveBody(b.id);
            bi.DestroyBody(b.id);
        }
        for (auto id : statics) {
            if(bi.IsAdded(id))bi.RemoveBody(id);
            bi.DestroyBody(id);
        }
    }
};
// World objects are owned by the render thread. Jolt registration and its allocator
// hooks are process-wide and outlive every resident room and its worker pool.
static unsigned residentWorlds=0;
Physics::Physics() {
    if(residentWorlds++==0){
    RegisterDefaultAllocator();
    Factory::sInstance = new Factory;
    RegisterTypes();
    }
    p = std::make_unique<Impl>();
}
Physics::~Physics() {
    p.reset();
    if(--residentWorlds)return;
    UnregisterTypes();
    delete Factory::sInstance;
    Factory::sInstance = nullptr;
    ShapeStorage::uninstall();
}
glm::vec3 Physics::collisionDimensions(size_t index) const {
    const auto box = p->world.GetBodyInterface().GetShape(p->bodies.at(index).id)->GetLocalBounds();
    return gv(box.mMax - box.mMin);
}
void Physics::load(const Scene &scene, GeometryLab &lab, bool debugDrawing) {
    std::vector<glm::vec3> lines;
    p->lab=&lab;p->upright=!lab.developer;p->worldMin=scene.worldMin;p->worldMax=scene.worldMax;
    ShapeStorage::install(std::max<size_t>(12,lab.editables().size()+2));
    auto &bi = p->world.GetBodyInterface();
    for (auto &c : scene.colliders) {
        RefConst<JPH::Shape> shape;
        if (c.hull.empty())
            shape = new BoxShape(jv(c.size * .5f), std::min(.006f,.24f*std::min({c.size.x,c.size.y,c.size.z})));
        else {
            Array<Vec3> points;
            for (auto pt : c.hull)
                points.push_back(jv(pt));
            auto built = ConvexHullShapeSettings(points, .01f).Create();
            if (built.HasError())
                throw std::runtime_error("Invalid collider " + c.name);
            shape = built.Get();
        }
        BodyCreationSettings settings(shape, jv(c.center), Quat::sIdentity(), EMotionType::Static, 0);
        settings.mUserData=uint64_t(c.useControl+1);
        settings.mFriction = .75f;
        auto id = bi.CreateAndAddBody(settings, EActivation::DontActivate);
        if (id.IsInvalid())
            throw std::runtime_error("Cannot create " + c.name);
        p->statics.push_back(id);
        if(c.hide>=0)p->pickups.push_back({id,c.hide,c.mount,c.center,c.mountOffset});
        if(c.joint>=0)p->hinges.push_back({id,c.joint,c.center});
        if (!debugDrawing)
            continue;
        JPH::Shape::GetTrianglesContext context;
        shape->GetTrianglesStart(context, AABox::sBiggest(), jv(c.center) + shape->GetCenterOfMass(),
                                 Quat::sIdentity(), Vec3::sReplicate(1));
        Float3 vertices[96];
        int n;
        while ((n = shape->GetTrianglesNext(context, 32, vertices)))
            for (int k = 0; k < n; ++k)
                for (int j : {0, 1, 1, 2, 2, 0}) {
                    auto pt = vertices[3 * k + j];
                    lines.emplace_back(pt.x, pt.y, pt.z);
                }
    }
    for (auto &o : lab.editables()) {
        auto shape = collisionShape(o);
        BodyCreationSettings cfg(shape, jv(o.position), jq(o.rotation), EMotionType::Dynamic, 1);
        cfg.mAllowSleeping = true;
        cfg.mAngularDamping = .12f;
        cfg.mFriction = .76f;
        cfg.mRestitution = .02f;
        cfg.mMotionQuality = EMotionQuality::LinearCast;
        auto id = bi.CreateAndAddBody(cfg, EActivation::Activate);
        if (id.IsInvalid())
            throw std::runtime_error("Cannot create editable body");
        Pose pose{o.position, o.rotation};
        p->bodies.push_back({id, pose, pose, o.shape});
        auto &body=p->bodies.back();body.original=shape;
        auto goal=o;
        const auto &socket=lab.socketEntities()[o.socket];
        goal.shape.resize(socket.spec.dimensions);goal.shape.setShape(socket.shape);goal.shape.advance(1);
        body.goal=collisionShape(goal);
    }
    p->world.OptimizeBroadPhase();
    if (!debugDrawing)
        return;
    auto dir = resourceRoot() / "shaders";
    p->shader = loadProgram(dir / "collider.vert", dir / "collider.frag");
    glCreateVertexArrays(1, &p->vao);
    glCreateBuffers(1, &p->vbo);
    if (!lines.empty())
        glNamedBufferStorage(p->vbo, lines.size() * sizeof(glm::vec3), lines.data(), 0);
    glVertexArrayVertexBuffer(p->vao, 0, p->vbo, 0, sizeof(glm::vec3));
    glEnableVertexArrayAttrib(p->vao, 0);
    glVertexArrayAttribFormat(p->vao, 0, 3, GL_FLOAT, GL_FALSE, 0);
    glVertexArrayAttribBinding(p->vao, 0, 0);
    p->lineCount = int(lines.size());
}
void Physics::debugDraw(const glm::mat4 &vp) const {
    glUseProgram(p->shader);
    glProgramUniformMatrix4fv(p->shader, 0, 1, GL_FALSE, glm::value_ptr(vp));
    glBindVertexArray(p->vao);
    glDrawArrays(GL_LINES, 0, p->lineCount);
}
void Physics::restoreRoom(GeometryLab &lab){
    p->held=p->snapping=-1;p->distance=1.2f;
    if(p->player){p->player->SetLinearVelocity(Vec3::sZero());p->grace=0;}

    auto &bi=p->world.GetBodyInterface();
    for(size_t i=0;i<p->bodies.size();++i){
        auto &b=p->bodies[i];auto &o=lab.editables()[i];
        bi.SetMotionType(b.id,o.seated?EMotionType::Kinematic:EMotionType::Dynamic,EActivation::Activate);
        bi.SetShape(b.id,o.seated?b.goal:b.original,true,EActivation::Activate);
        bi.SetPositionAndRotation(b.id,jv(o.position),jq(o.rotation),EActivation::Activate);
        bi.SetLinearAndAngularVelocity(b.id,Vec3::sZero(),Vec3::sZero());
        b.kinematic=o.seated;b.previewShape=false;b.accepted=o.shape;
        b.previous=b.current={o.position,o.rotation};
    }
}
void Physics::warpPlayer(glm::vec3 eye){
    if(p->player){p->player->SetPosition(jv(eye-glm::vec3(0,1.65f,0)));p->player->SetLinearVelocity(Vec3::sZero());}
}
void Physics::interpolate(GeometryLab &lab, float alpha) {
    for (size_t i = 0; i < p->bodies.size(); ++i) {
        auto &b = p->bodies[i];
        if (b.kinematic && !(p->upright && (int(i)==p->held || int(i)==p->snapping || lab.editables()[i].seated)))
            continue;
        auto &o = lab.editables()[i];
        auto pos =
            b.previous.pos == b.current.pos ? b.current.pos : glm::mix(b.previous.pos, b.current.pos, alpha);
        auto rot = b.previous.rot == b.current.rot ? b.current.rot
                                                   : glm::slerp(b.previous.rot, b.current.rot, alpha);
        if (pos != o.position || rot != o.rotation) {
            o.position = pos;
            o.rotation = rot;
            o.moved = true;
        }
    }
}
void Physics::synchronize(GeometryLab &lab, int scripted) {
    auto &bi=p->world.GetBodyInterface();
    for(auto &c:p->pickups){
        bool mounted=c.mount>=0 && lab.props.signals[c.mount];
        bool added=mounted || !lab.props.signals[c.hide];
        if(mounted!=c.mounted)bi.SetPosition(c.id,jv(c.center+(mounted?c.offset:glm::vec3(0))),EActivation::DontActivate);
        if(added!=c.added){
            if(added)bi.AddBody(c.id,EActivation::DontActivate);else bi.RemoveBody(c.id);
        }
        c.added=added;c.mounted=mounted;
    }
    for(auto &h:p->hinges){
        const auto &j=lab.props.joints[h.joint];float t=j.phase;
        if(h.phase==t)continue;
        h.phase=t;auto q=glm::angleAxis(j.angle*t*t*(3-2*t),j.axis);
        p->world.GetBodyInterface().SetPositionAndRotationWhenChanged(h.body,jv(j.pivot+j.slide*j.eased()+q*(h.center-j.pivot)),jq(q),EActivation::Activate);
    }
    for (size_t i = 0; i < p->bodies.size(); ++i) {
        auto &b = p->bodies[i];
        auto &o = lab.editables()[i];
        if(p->upright && (int(i)==p->held || int(i)==p->snapping || o.seated))continue;
        bool edit = int(i) == lab.selectedIndex() || int(i) == scripted;
        const bool finishing = b.previewShape;
        // A drag/stroke is one transaction. Keep the last accepted solid in Jolt until
        // release; repeated render previews must not cook or allocate physics shapes.
        bool preview = lab.previewing(i) || o.shape.animating();
        edit |= preview;

        if (edit != b.kinematic) {
            bi.SetMotionType(b.id, edit ? EMotionType::Kinematic : EMotionType::Dynamic,
                             EActivation::Activate);
            bi.SetLinearAndAngularVelocity(b.id, Vec3::sZero(), Vec3::sZero());
            b.kinematic = edit;
            if (edit)
                o.moved = true;
        }
        if (preview) {
            b.previewShape |= o.shape.dirty() || o.moved;
            continue;
        }
        b.previewShape = false;
        bool rebuild = o.shape.dirty() || finishing;
        if (!rebuild && !(edit && o.moved))
            continue;
        auto shape = bi.GetShape(b.id);
        if (rebuild) {
            ShapeStorage storage;
            try {
                shape = storage.ready() ? collisionShape(o) : nullptr;
            } catch (const std::bad_alloc &) {
                shape = nullptr;
            }
        }
        bool blocked = !shape;
        if (shape) {
            auto transform = RMat44::sRotationTranslation(jq(o.rotation), jv(o.position))
                                 .PreTranslated(shape->GetCenterOfMass());
            ClosestHitCollisionCollector<CollideShapeCollector> hits;
            p->world.GetNarrowPhaseQuery().CollideShape(shape, Vec3::sReplicate(1), transform, {},
                                                        RVec3::sZero(), hits, {}, {},
                                                        IgnoreSingleBodyFilter(b.id));
            blocked = hits.HadHit() && hits.mHit.mPenetrationDepth > .004f;
        }
        if (blocked) {
            lab.rejected(i);
            o.shape = b.accepted;
            if (finishing) {
                o.shape.firstDirty = 0;
                o.shape.endDirty = o.shape.geometry().vertices.size();
            } else
                o.shape.uploaded();
            o.position = b.current.pos;
            o.rotation = b.current.rot;
            o.moved = true;
            continue;
        }
        if (rebuild) {
            bi.SetShape(b.id, shape, true, EActivation::Activate);
            b.accepted = o.shape;
            b.accepted.uploaded();
        }
        if (edit || finishing) {
            bi.SetPositionAndRotationWhenChanged(b.id, jv(o.position), jq(o.rotation), EActivation::Activate);
            b.previous = b.current = {o.position, o.rotation};
        }
    }
}
bool Physics::holding() const { return p->held >= 0; }
void Physics::aim(GeometryLab &lab, ViewMode mode, glm::vec3 eye, glm::vec3 dir) const {
    lab.observed={};lab.aimed = lab.pressTarget = -1;
    lab.canLift = false;lab.aimedSurface=lab.aimedDirect=false;
    IgnoreSingleBodyFilter ignore(p->player?p->player->GetInnerBodyID():BodyID{});
    auto &query=p->world.GetNarrowPhaseQuery();
    RayCastResult hit;
    bool found=query.CastRay(RRayCast(jv(eye),jv(dir*2.5f)),hit,{},{},ignore);
    lab.aimedSurface=found;
    float nearest=found?hit.mFraction*2.5f+.022f:2.5f;
    // Use one physical ray for objects. Only nearby control points need a second occlusion ray.
    for(int i=0;i<int(lab.buttons.size());++i){
        const auto offset=lab.buttons[i].position-eye;
        float d=glm::dot(offset,dir),length2=glm::dot(offset,offset);
        if(d<=0 || d>nearest || length2>6.25f || length2-d*d>.09f*.09f || !lab.buttons[i].modes.visible(mode))continue;
        RayCastResult wall;
        if(query.CastRay(RRayCast(jv(eye),jv(offset)),wall,{},{},ignore) &&
           (1.f-wall.mFraction)*std::sqrt(length2)>.022f)continue;
        if(lab.buttons[i].propControl>=0){
            const auto &c=lab.props.controls[lab.buttons[i].propControl];
            if((c.hideAfter<0 || !lab.props.signals[c.hideAfter]) && !c.subject.empty())lab.observed=c.subject;
        }
        if(lab.available(i,mode)){nearest=d;lab.pressTarget=i;}
    }
    if(!found)return;
    // A surface action belongs to the first solid the crosshair actually hits.
    // The same Jolt ray therefore handles lid movement, reach and occlusion.
    auto owner=p->world.GetBodyInterface().GetUserData(hit.mBodyID);
    if(owner && lab.pressTarget<0){
        int control=int(owner-1);
        const auto &c=lab.props.controls.at(control);
        if(c.modes.visible(mode) && (c.hideAfter<0 || !lab.props.signals[c.hideAfter]) &&
           (c.showWhen<0 || lab.props.signals[c.showWhen])){
            if(!c.subject.empty())lab.observed=c.subject;
            if(lab.available(control,mode))lab.pressTarget=control;
        }
    }
    if(lab.pressTarget>=0)return;
    for(int i=0;i<int(p->bodies.size());++i){
        if(hit.mBodyID!=p->bodies[i].id || !lab.editables()[i].spec.modes.canInteract(mode))continue;
        lab.observed=lab.editables()[i].spec.name;
        if(!lab.bodyAllowed(i) || i==p->snapping)return;
        lab.aimedDirect=true;lab.aimed=i;
        lab.canLift=(p->upright && lab.editables()[i].spec.tool!=EditTool::None) || p->world.GetBodyInterface().GetShape(hit.mBodyID)->GetMassProperties().mMass<=45;
        return;
    }
}
void Physics::carry(GeometryLab &lab, ViewMode mode, glm::vec3 eye, glm::vec3 dir, bool enabled, bool toggle,
                    bool toss,float wheel,bool rotate,bool allowDrop) {
    lab.bridgePreview=-1;lab.canInsert=false;lab.previewSocket=-1;
    p->direction=dir;p->distance=glm::clamp(p->distance+.12f*wheel,.65f,2.2f);
    p->eye = eye;
    p->holdTarget = eye + dir * 1.4f;
    auto &bi = p->world.GetBodyInterface();
    if (!enabled || lab.editing() || (holding() && !lab.editables()[p->held].spec.modes.canInteract(mode))) {
        p->held = -1;
        return;
    }
    if (holding()) {
        auto &body=lab.editables()[p->held];
        if(p->upright){
            const int index=p->held;
            auto &dyn=p->bodies[index];auto shape=bi.GetShape(dyn.id);
            const auto &bounds=body.shape.collider();
            const bool bridge=body.spec.tool==EditTool::StretchAxis;
            if(bridge)lab.bridgePreview=int(body.socket);
            float nearest=bridge?2.65f:.60001f;int choice=-1;
            IgnoreSingleBodyFilter ignore(dyn.id);
            // Check a quarter turn in 5-degree increments before rotating the carried beam.
            auto clearPose=[&](glm::vec3 pos,glm::quat q){
                ClosestHitCollisionCollector<CollideShapeCollector> hit;
                auto pose=RMat44::sRotationTranslation(jq(q),jv(pos)).PreTranslated(shape->GetCenterOfMass());
                p->world.GetNarrowPhaseQuery().CollideShape(shape,Vec3::sReplicate(1),pose,{},RVec3::sZero(),hit,{},{},ignore);
                return !hit.HadHit() || hit.mHit.mPenetrationDepth<.004f;
            };
            if(bridge && rotate){
                auto next=std::abs(p->carryRotation.w)>.9f?glm::angleAxis(glm::radians(90.f),glm::vec3(0,1,0)):glm::quat(1,0,0,0);
                bool clear=true;
                for(int i=1;i<=18 && clear;++i)clear=clearPose(dyn.current.pos,glm::slerp(p->carryRotation,next,i/18.f));
                if(clear){p->carryRotation=next;bi.SetRotation(dyn.id,jq(next),EActivation::Activate);}
            }
            for(size_t k=0;k<lab.socketEntities().size();++k){
                const auto &s=lab.socketEntities()[k];
                if(!lab.socketAllowed(int(k)) || (k!=body.socket && !s.spec.acceptAny) || s.matched || !s.spec.modes.canInteract(mode) ||
                   bounds.transitioning || bounds.shape!=s.shape ||
                   glm::any(glm::greaterThan(glm::abs(bounds.dimensions()-s.spec.dimensions),s.spec.tolerance+glm::vec3(.00001f))))continue;
                auto delta=s.spec.position-dyn.current.pos;float distance=glm::length(delta);
                if(distance>=nearest)continue;
                if(bridge){
                    const auto toDock=s.spec.position-eye;
                    // Magnetic docks take over the final reach from either lip. Require
                    // deliberate aim, correct dimensions and a clear lifted path.
                    if(glm::length(toDock)>3.75f || glm::dot(glm::normalize(toDock),dir)<.65f)continue;
                    p->bridgeSnap=true;p->snapStart=dyn.current.pos;p->snapEnd=s.spec.position;
                    p->snapRotation=p->carryRotation;
                    p->liftHeight=std::max(p->snapStart.y,s.spec.position.y+.65f);
                    bool clear=true;
                    // Translate above the dock, turn there, then lower. Each
                    // translation is a convex cast at its actual orientation.
                    auto clearLeg=[&](glm::vec3 from,glm::vec3 to,glm::quat q){
                        auto delta=to-from;
                        if(glm::dot(delta,delta)<1.e-9f)return true;
                        ClosestHitCollisionCollector<CastShapeCollector> hit;
                        auto cast=RShapeCast::sFromWorldTransform(shape,Vec3::sReplicate(1),
                            RMat44::sRotationTranslation(jq(q),jv(from)),jv(delta));
                        p->world.GetNarrowPhaseQuery().CastShape(cast,{},RVec3::sZero(),hit,{},{},ignore);
                        return !hit.HadHit() || hit.mHit.mFraction>=.999f ||
                               hit.mHit.mPenetrationAxis.Dot(jv(delta))<=.00001f;
                    };
                    auto lifted=p->snapPoint(.20f),above=p->snapPoint(.52f);
                    glm::quat aligned(1,0,0,0);
                    clear=clearLeg(p->snapStart,lifted,p->carryRotation) &&
                          clearLeg(lifted,above,p->carryRotation);
                    if(std::abs(p->carryRotation.w)<.99f)
                        for(int i=1;i<=18 && clear;++i)
                            clear=clearPose(above,glm::slerp(p->carryRotation,aligned,i/18.f));
                    clear=clear && clearLeg(above,p->snapEnd,aligned) && clearPose(p->snapEnd,aligned);
                    if(clear){nearest=distance;choice=int(k);}
                    continue;
                }
                // Sweep the whole held volume. Ignore shallow resting contacts parallel to the path.
                struct Blocker : CastShapeCollector {
                    Vec3 dir;bool blocked=false;
                    void AddHit(const ShapeCastResult &hit) override{
                        if(hit.mFraction<.997f && hit.mPenetrationAxis.Dot(dir)>.0001f){
                            blocked=true;ForceEarlyOut();
                        }
                    }
                } block;
                block.dir=jv(delta);
                if(distance>.0001f){
                    auto cast=RShapeCast::sFromWorldTransform(shape,Vec3::sReplicate(1),RMat44::sTranslation(jv(dyn.current.pos)),jv(delta));
                    p->world.GetNarrowPhaseQuery().CastShape(cast,{},RVec3::sZero(),block,{},{},ignore);
                }
                if(!block.blocked){nearest=distance;choice=int(k);}
            }
            lab.canInsert=choice>=0;lab.previewSocket=choice;
            if(toggle && (choice>=0 || allowDrop)){
                if(choice>=0){
                    p->bridgeSnap=bridge;p->snapRotation=p->carryRotation;
                    p->snapping=index;p->snapStart=dyn.current.pos;
                    p->snapEnd=lab.socketEntities()[choice].spec.position;p->snapTime=0;
                }else{
                    bi.SetMotionType(dyn.id,EMotionType::Dynamic,EActivation::Activate);dyn.kinematic=false;
                }
                bi.SetLinearAndAngularVelocity(dyn.id,Vec3::sZero(),Vec3::sZero());
                p->held=-1;lab.canInsert=false;lab.previewSocket=-1;
            }
            return;
        }
        const auto &socket=lab.socketEntities()[body.socket];
        auto &dyn=p->bodies[p->held];
        const auto &bounds=body.shape.collider();
        glm::vec3 to=socket.spec.position-eye;
        if(body.spec.tool!=EditTool::None && socket.spec.modes.canInteract(mode) &&
           !bounds.transitioning && bounds.shape==socket.shape && glm::length(to)<=2.5f &&
           glm::length(body.position-socket.spec.position)<.7f && glm::dot(to,dir)>0 &&
           glm::length(glm::cross(to,dir))<.38f &&
           glm::all(glm::lessThanEqual(glm::abs(bounds.dimensions()-socket.spec.dimensions),socket.spec.tolerance+glm::vec3(.00001f)))){
            RayCastResult hit;
            IgnoreSingleBodyFilter ignore(dyn.id);
            IgnoreSingleBodyFilterChained sight(p->player?p->player->GetInnerBodyID():BodyID{},ignore);
            bool blocked=p->world.GetNarrowPhaseQuery().CastRay(RRayCast(jv(eye),jv(to)),hit,{},{},sight);
            lab.canInsert=!blocked || (1.f-hit.mFraction)*glm::length(to)<.025f;
            if(lab.canInsert && toggle && !toss){
                auto shape=bi.GetShape(dyn.id);
                auto pose=RMat44::sTranslation(jv(socket.spec.position)).PreTranslated(shape->GetCenterOfMass());
                ClosestHitCollisionCollector<CollideShapeCollector> overlaps;
                p->world.GetNarrowPhaseQuery().CollideShape(shape,Vec3::sReplicate(1),pose,{},RVec3::sZero(),overlaps,{},{},ignore);
                if(!overlaps.HadHit() || overlaps.mHit.mPenetrationDepth<.004f){
                    body.position=socket.spec.position;body.rotation=glm::quat(1,0,0,0);
                    bi.SetPositionAndRotation(dyn.id,jv(body.position),Quat::sIdentity(),EActivation::Activate);
                    bi.SetLinearAndAngularVelocity(dyn.id,Vec3::sZero(),Vec3::sZero());
                    bi.DeactivateBody(dyn.id);
                    dyn.previous=dyn.current={body.position,body.rotation};body.moved=body.seated=true;
                    p->held=-1;lab.canInsert=false;return;
                }
            }
        }
        if (toss && !p->upright)
            bi.AddImpulse(p->bodies[p->held].id, jv(dir * (p->heldMass * 5.5f)));
        if (toggle || (toss && !p->upright))
            p->held = -1;
        return;
    }
    if (!toggle)
        return;
    if (lab.pressTarget >= 0) {
        lab.press(lab.pressTarget,mode);
        return;
    }
    if (lab.aimed >= 0 && p->snapping<0 && lab.canLift) {
        p->held = lab.aimed;lab.editables()[p->held].seated=false;lab.editables()[p->held].moved=true;
        auto id = p->bodies[p->held].id;
        p->heldMass = bi.GetShape(id)->GetMassProperties().mMass;
        p->stuck = 0;
        if(p->upright){
            bi.SetMotionType(id,EMotionType::Kinematic,EActivation::Activate);
            bi.SetLinearAndAngularVelocity(id,Vec3::sZero(),Vec3::sZero());
            auto &o=lab.editables()[p->held];
            bool sideways=o.spec.tool==EditTool::StretchAxis && std::abs((o.rotation*glm::vec3(0,0,1)).x)>.7071f;
            p->carryRotation=sideways?glm::angleAxis(glm::radians(90.f),glm::vec3(0,1,0)):glm::quat(1,0,0,0);
            bi.SetRotation(id,jq(p->carryRotation),EActivation::Activate);
            p->bodies[p->held].kinematic=true;
        }
        bi.ActivateBody(id);
    }
}
void Physics::character(Camera &camera, const Controls &input, float dt, bool jump, bool bob) {
    if (camera.flying) {
        p->characterMs = 0;
        camera.previousBob = camera.currentBob = 0;
        p->player = nullptr;
        p->grace = 0;
        camera.step(input, dt);
        return;
    }
    float yaw = glm::radians(camera.yaw);
    glm::vec3 f(std::cos(yaw), 0, std::sin(yaw)), r(-f.z, 0, f.x);
    auto wish = f * float(int(input.held(Action::Forward)) - int(input.held(Action::Back))) +
                r * float(int(input.held(Action::Right)) - int(input.held(Action::Left)));
    if (glm::dot(wish, wish) > 0)
        wish = glm::normalize(wish) * (input.held(Action::Fast) ? 6.f : 2.4f);
    walk(camera, wish, dt, jump, bob);
}
void Physics::walk(Camera &camera, glm::vec3 wish, float dt, bool jump, bool bob) {
    const auto characterStart = std::chrono::steady_clock::now();
    camera.previousBob = camera.currentBob;
    if (!p->player) {
        CharacterVirtualSettings cfg;
        cfg.mShape = new CapsuleShape(.55f, .35f);
        cfg.mShapeOffset = Vec3(0, .9f, 0);
        cfg.mMaxSlopeAngle = DegreesToRadians(45);
        cfg.mInnerBodyShape = cfg.mShape;
        cfg.mInnerBodyLayer = 1;
        cfg.mSupportingVolume = Plane(Vec3::sAxisY(), -.35f);
        p->player = new CharacterVirtual(&cfg, jv(camera.current - glm::vec3(0, 1.65f, 0)), Quat::sIdentity(),
                                         &p->world);
    }
    camera.previous = camera.current;
    auto &c = *p->player;
    c.UpdateGroundVelocity();
    auto velocity = gv(c.GetLinearVelocity());
    bool grounded = c.GetGroundState() == CharacterBase::EGroundState::OnGround && velocity.y <= .1f;
    p->grace = grounded ? .10f : std::max(0.f, p->grace - dt);
    glm::vec3 lateral(velocity.x, 0, velocity.z), delta = wish - lateral;
    lateral += delta * std::min(1.f, (grounded ? 22.f : 8.f) * dt / std::max(.0001f, glm::length(delta)));
    lateral.y = grounded ? c.GetGroundVelocity().GetY() : velocity.y;
    if (jump && p->grace > 0) {
        lateral.y = 4.2f;
        p->grace = 0;
    }
    lateral.y -= 9.81f * dt;
    c.SetLinearVelocity(jv(lateral));
    CharacterVirtual::ExtendedUpdateSettings walk;
    walk.mWalkStairsStepUp = Vec3(0, .35f, 0);
    c.ExtendedUpdate(dt, p->world.GetGravity(), walk, p->world.GetDefaultBroadPhaseLayerFilter(1),
                     p->world.GetDefaultLayerFilter(1), {}, {}, p->temp);
    float speed = glm::length(glm::vec2(lateral.x, lateral.z));
    p->bobPhase = std::fmod(p->bobPhase + speed * dt * 6.f, 6.2831853f);
    float desired = bob && grounded ? .018f * std::min(1.f, speed / 2.4f) * std::sin(p->bobPhase) : 0.f;
    camera.currentBob += std::min(1.f, dt * 14.f) * (desired - camera.currentBob);
    camera.current = gv(c.GetPosition()) + glm::vec3(0, 1.65f, 0);
    if(c.GetGroundState()==CharacterBase::EGroundState::OnGround)p->lab->traversal.recordLanding(gv(c.GetPosition()));
    p->characterMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - characterStart).count();
}
void Physics::beginDropStudy(GeometryLab &lab) {
    auto &bi = p->world.GetBodyInterface();
    int bar = -1;
    for (size_t i = 0; i < p->bodies.size(); ++i) {
        auto &o = lab.editables()[i];
        auto &b = p->bodies[i];
        o.shape.reset();
        o.position = o.spec.position;
        o.rotation = glm::quat(1, 0, 0, 0);
        o.moved = true;
        b.previous = b.current = {o.position, o.rotation};
        bi.SetPositionAndRotation(b.id, jv(o.position), Quat::sIdentity(), EActivation::Activate);
        bi.SetLinearAndAngularVelocity(b.id, Vec3::sZero(), Vec3::sZero());
        const auto &socket = lab.socketEntities()[o.socket].spec;
        if (socket.dimensions.x > 2.f) {
            bar = int(i);
            for (int k = 0; k < 3; ++k)
                o.shape.stretch(k, socket.dimensions[k] - o.spec.size[k]);
        }
    }
    if (bar < 0)
        throw std::runtime_error("Drop study requires a bar socket");
    synchronize(lab, -1);
}
void Physics::step(float dt) {
    auto start = std::chrono::steady_clock::now();
    p->contacts.peak.store(0);
    if(holding() && p->upright){
        auto &bi=p->world.GetBodyInterface();auto &b=p->bodies[p->held];
        auto shape=bi.GetShape(b.id);
        IgnoreSingleBodyFilter self(b.id);
        IgnoreSingleBodyFilterChained filter(p->player?p->player->GetInnerBodyID():BodyID{},self);
        auto sweep=[&](glm::vec3 from,glm::vec3 displacement){
            if(glm::dot(displacement,displacement)<1e-10f)return 1.f;
            struct SweepHit : ClosestHitCollisionCollector<CastShapeCollector>{
                Vec3 direction;
                void AddHit(const ShapeCastResult &h)override{
                    if(h.mFraction>0 || h.mPenetrationAxis.Dot(direction)>.000001f)
                        ClosestHitCollisionCollector<CastShapeCollector>::AddHit(h);
                }
            } hit;
            hit.direction=jv(displacement);
            auto cast=RShapeCast::sFromWorldTransform(shape,Vec3::sReplicate(1),RMat44::sRotationTranslation(jq(p->carryRotation),jv(from)),jv(displacement));
            p->world.GetNarrowPhaseQuery().CastShape(cast,{},RVec3::sZero(),hit,{},{},filter);
            return hit.HadHit()?glm::clamp(hit.mHit.mFraction-.002f/glm::length(displacement),0.f,1.f):1.f;
        };
        auto ray=p->direction*p->distance;
        auto target=p->eye+ray*sweep(p->eye,ray);
        auto delta=(target-b.current.pos)*float(-std::expm1(-18.f*dt));
        auto pos=b.current.pos+delta*sweep(b.current.pos,delta);
        // A carried core can touch the receiver's vertical lip before reaching its
        // top. Preserve the unblocked upward motion while maintaining clearance.
        auto lift=glm::vec3(0,std::max(0.f,b.current.pos.y+delta.y-pos.y),0);
        if(lift.y>.00001f)pos+=lift*sweep(pos,lift);
        bi.SetPositionAndRotation(b.id,jv(pos),jq(p->carryRotation),EActivation::Activate);
    }else if (holding()) {
        auto &bi = p->world.GetBodyInterface();
        auto id = p->bodies[p->held].id;
        auto pos = gv(bi.GetCenterOfMassPosition(id)), delta = p->holdTarget - pos;
        p->stuck = glm::length(delta) > .8f ? p->stuck + dt : 0;
        // Test the player capsule against the actual held shape, including in fly mode.
        struct OnlyBody : BodyFilter {
            BodyID wanted;
            bool ShouldCollide(const BodyID &id) const override { return id == wanted; }
        } filter;
        filter.wanted = id;
        CapsuleShape capsule(.55f, .35f);
        capsule.SetEmbedded();
        auto center = p->player ? p->player->GetCenterOfMassPosition() : jv(p->eye - glm::vec3(0, .75f, 0));
        AnyHitCollisionCollector<CollideShapeCollector> overlap;
        p->world.GetNarrowPhaseQuery().CollideShape(&capsule, Vec3::sReplicate(1),
                                                    RMat44::sTranslation(center), {}, RVec3::sZero(), overlap,
                                                    {}, {}, filter);
        if (overlap.HadHit() || p->stuck > .35f)
            p->held = -1;
        else {
            auto accel = delta * 95.f - gv(bi.GetLinearVelocity(id)) * 17.f - gv(p->world.GetGravity());
            accel *= std::min(1.f, 42.f / std::max(.001f, glm::length(accel)));
            bi.AddForce(id, jv(accel * p->heldMass));
        }
    }
    if(p->snapping>=0){
        auto &b=p->bodies[p->snapping];auto &o=p->lab->editables()[p->snapping];
        p->snapTime=std::min(1.f,p->snapTime+dt/(p->bridgeSnap?.35f:.20f));
        float t=p->snapTime*p->snapTime*(3-2*p->snapTime);
        auto pos=p->snapPoint(t);
        p->world.GetBodyInterface().SetPositionAndRotation(b.id,jv(pos),jq(p->snapFacing(t)),EActivation::Activate);
        if(p->snapTime==1){o.position=p->snapEnd;o.rotation={1,0,0,0};o.seated=o.moved=true;p->snapping=-1;}
    }
    for (auto &b : p->bodies)
        b.previous = b.current;
    if (p->world.Update(dt, 1, &p->temp, &p->jobs) != EPhysicsUpdateError::None)
        throw std::runtime_error("Jolt update capacity exceeded");
    auto &bi = p->world.GetBodyInterface();
    for (auto &b : p->bodies) {
        RVec3 x;
        Quat q;
        bi.GetPositionAndRotation(b.id, x, q);
        b.current = {gv(x), gq(q)};
        auto index=int(&b-p->bodies.data());auto &o=p->lab->editables()[index];
        if(p->upright && o.spec.tool!=EditTool::None &&
           (glm::any(glm::lessThan(b.current.pos,p->worldMin)) || glm::any(glm::greaterThan(b.current.pos,p->worldMax)))){
            if(p->held==index)p->held=-1;if(p->snapping==index)p->snapping=-1;
            o.shape.reset();o.rotation={1,0,0,0};o.position=o.spec.position;o.seated=false;o.moved=true;o.reveal=0;
            bi.SetPositionAndRotation(b.id,jv(o.position),Quat::sIdentity(),EActivation::Activate);
            bi.SetLinearAndAngularVelocity(b.id,Vec3::sZero(),Vec3::sZero());b.previous=b.current={o.position,o.rotation};
        }
    }
    stats.active = stats.sleeping = 0;
    for (auto &b : p->bodies) {
        if (bi.IsActive(b.id))
            ++stats.active;
        else if (!b.kinematic)
            ++stats.sleeping;
    }
    stats.penetration = p->contacts.peak.load();
    stats.contacts = p->contacts.pairs.load();
    stats.stepMs =
        p->characterMs +
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}
} // namespace rs
