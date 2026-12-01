#pragma once
#include <memory>
#include <glm/glm.hpp>
namespace rs {
class GeometryLab;
enum class ViewMode;
struct Scene;
struct Camera;
class Controls;
class Physics {
    struct Impl;
    std::unique_ptr<Impl> p;

  public:
    Physics();
    ~Physics();
    void load(const Scene &scene, GeometryLab &lab, bool debugDrawing = true);
    glm::vec3 collisionDimensions(size_t index) const;
    void warpPlayer(glm::vec3 eye);
    void restoreRoom(GeometryLab &lab);
    void interpolate(GeometryLab &lab, float alpha);
    void synchronize(GeometryLab &lab, int scripted = -1);
    void debugDraw(const glm::mat4 &vp) const;
    void aim(GeometryLab &, ViewMode, glm::vec3 eye, glm::vec3 dir) const;
    void carry(GeometryLab &, ViewMode, glm::vec3 eye, glm::vec3 direction, bool enabled, bool toggle,
               bool toss,float wheel=0,bool rotate=false,bool allowDrop=true);
    bool holding() const;
    void character(Camera &, const Controls &, float dt, bool jump, bool bob = false);
    void walk(Camera &, glm::vec3 desiredVelocity, float dt, bool jump, bool bob);
    struct Stats {
        double stepMs = 0;
        float penetration = 0;
        unsigned active = 0, contacts = 0, sleeping = 0;
    };
    Stats stats;
    void beginDropStudy(GeometryLab &lab);
    void step(float dt);
};
} // namespace rs
