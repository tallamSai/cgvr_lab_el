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
#include "Core/Controls.hpp"
#include <Jolt/Physics/Character/CharacterVirtual.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/RayCast.h>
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
    bool kinematic = false;
};
RefConst<JPH::Shape> collisionShape(const Editable &o) {
    auto &b = o.shape.collider();
    auto h = .5f * b.dimensions();
    Ref<ConvexShape> result;
    if (!b.sculpted && !b.transitioning) {
        if (b.shape == rs::Shape::Cube)
            result = new BoxShape(jv(h), std::min(.015f, .3f * std::min({h.x, h.y, h.z})));
        else if (b.shape == rs::Shape::Sphere && glm::length(h - glm::vec3(h.x)) < .0001f)
            result = new SphereShape(h.x);
        else if (b.shape == rs::Shape::Cylinder && std::abs(h.x - h.z) < .0001f)
            result = new CylinderShape(h.y, h.x, .01f);
    }
    if (result) {
        result->SetDensity(o.spec.density);
        return result.GetPtr();
    }
    // Deterministic support samples, including exact extrema on each coordinate axis.
    Array<Vec3> points;
    points.reserve(64);
    for (int i = 0; i < 64; ++i) {
        glm::vec3 d{};
        if (i < 6)
            d[i / 2] = i % 2 ? -1.f : 1.f;
        else {
            float y = 1.f - 2.f * (i - 5.5f) / 58.f, r = std::sqrt(std::max(0.f, 1 - y * y));
            d = {r * std::cos(i * 2.399963f), y, r * std::sin(i * 2.399963f)};
        }
        float best = -FLT_MAX;
        glm::vec3 support{};
        for (auto &v : o.shape.geometry().vertices) {
            float dot = glm::dot(v.position, d);
            if (dot > best) {
                best = dot;
                support = v.position;
            }
        }
        points.push_back(jv(support));
    }
    ConvexHullShapeSettings hull(points, .008f);
    hull.mDensity = o.spec.density;
    auto built = hull.Create();
    if (built.HasError())
        return nullptr;
    return built.Get();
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
    glm::vec3 holdTarget{}, eye{};
    std::vector<Dynamic> bodies;
    std::vector<BodyID> statics;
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
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteProgram(shader);
        auto &bi = world.GetBodyInterface();
        for (auto &b : bodies) {
            bi.RemoveBody(b.id);
            bi.DestroyBody(b.id);
        }
        for (auto id : statics) {
            bi.RemoveBody(id);
            bi.DestroyBody(id);
        }
    }
};
Physics::Physics() {
    RegisterDefaultAllocator();
    Factory::sInstance = new Factory;
    RegisterTypes();
    p = std::make_unique<Impl>();
}
Physics::~Physics() {
    p.reset();
    UnregisterTypes();
    delete Factory::sInstance;
    Factory::sInstance = nullptr;
}
void Physics::load(const Scene &scene, GeometryLab &lab) {
    std::vector<glm::vec3> lines;
    auto &bi = p->world.GetBodyInterface();
    for (auto &c : scene.colliders) {
        RefConst<JPH::Shape> shape;
        if (c.hull.empty())
            shape = new BoxShape(jv(c.size * .5f), .01f);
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
        settings.mFriction = .75f;
        auto id = bi.CreateAndAddBody(settings, EActivation::DontActivate);
        if (id.IsInvalid())
            throw std::runtime_error("Cannot create " + c.name);
        p->statics.push_back(id);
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
    }
    p->world.OptimizeBroadPhase();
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
void Physics::interpolate(GeometryLab &lab, float alpha) {
    for (size_t i = 0; i < p->bodies.size(); ++i) {
        auto &b = p->bodies[i];
        if (b.kinematic)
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
    auto &bi = p->world.GetBodyInterface();
    for (size_t i = 0; i < p->bodies.size(); ++i) {
        auto &b = p->bodies[i];
        auto &o = lab.editables()[i];
        bool edit = int(i) == lab.selectedIndex() || int(i) == scripted;
        if (edit != b.kinematic) {
            bi.SetMotionType(b.id, edit ? EMotionType::Kinematic : EMotionType::Dynamic,
                             EActivation::Activate);
            bi.SetLinearAndAngularVelocity(b.id, Vec3::sZero(), Vec3::sZero());
            b.kinematic = edit;
            if (edit)
                o.moved = true;
        }
        if (!o.shape.dirty() && !(edit && o.moved))
            continue;
        auto shape = o.shape.dirty() ? collisionShape(o) : bi.GetShape(b.id);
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
            o.shape.uploaded();
            o.position = b.current.pos;
            o.rotation = b.current.rot;
            o.moved = true;
            continue;
        }
        if (o.shape.dirty()) {
            bi.SetShape(b.id, shape, true, EActivation::Activate);
            b.accepted = o.shape;
            b.accepted.uploaded();
        }
        if (edit) {
            bi.SetPositionAndRotationWhenChanged(b.id, jv(o.position), jq(o.rotation), EActivation::Activate);
            b.previous = b.current = {o.position, o.rotation};
        }
    }
}
bool Physics::holding() const { return p->held >= 0; }
void Physics::carry(GeometryLab &lab, ViewMode mode, glm::vec3 eye, glm::vec3 dir, bool enabled, bool toggle,
                    bool toss) {
    p->eye = eye;
    p->holdTarget = eye + dir * 1.4f;
    auto &bi = p->world.GetBodyInterface();
    if (!enabled || lab.editing() || (holding() && !lab.editables()[p->held].spec.modes.canInteract(mode))) {
        p->held = -1;
        return;
    }
    if (holding()) {
        if (toss)
            bi.AddImpulse(p->bodies[p->held].id, jv(dir * (p->heldMass * 5.5f)));
        if (toggle || toss)
            p->held = -1;
        return;
    }
    if (!toggle)
        return;
    RayCastResult hit;
    IgnoreSingleBodyFilter ignore(p->player ? p->player->GetInnerBodyID() : BodyID{});
    if (!p->world.GetNarrowPhaseQuery().CastRay(RRayCast(jv(eye), jv(dir * 3.f)), hit, {}, {}, ignore))
        return;
    for (size_t i = 0; i < p->bodies.size(); ++i) {
        auto &o = lab.editables()[i];
        auto id = p->bodies[i].id;
        if (id != hit.mBodyID || !o.spec.modes.canInteract(mode))
            continue;
        float mass = bi.GetShape(id)->GetMassProperties().mMass;
        if (mass > 45.f)
            return;
        p->held = int(i);
        p->heldMass = mass;
        p->stuck = 0;
        bi.ActivateBody(id);
        return;
    }
}
void Physics::character(Camera &camera, const Controls &input, float dt, bool jump, bool bob) {
    auto characterStart = std::chrono::steady_clock::now();
    p->characterMs = 0;
    camera.previousBob = camera.currentBob;
    if (camera.flying) {
        camera.previousBob = camera.currentBob = 0;
        p->player = nullptr;
        p->grace = 0;
        camera.step(input, dt);
        return;
    }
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
    float yaw = glm::radians(camera.yaw);
    glm::vec3 f(std::cos(yaw), 0, std::sin(yaw)), r(-f.z, 0, f.x);
    auto wish = f * float(int(input.held(Action::Forward)) - int(input.held(Action::Back))) +
                r * float(int(input.held(Action::Right)) - int(input.held(Action::Left)));
    if (glm::dot(wish, wish) > 0)
        wish = glm::normalize(wish) * (input.held(Action::Fast) ? 6.f : 2.4f);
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
    p->characterMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - characterStart).count();
}
void Physics::beginDropStudy(GeometryLab &lab) {
    if (lab.editables().size() != 3)
        throw std::runtime_error("--phys requires the three chamber tests");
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
    if (holding()) {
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
