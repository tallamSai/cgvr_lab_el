#pragma once
#include <memory>
#include <glm/glm.hpp>
namespace rs {
struct Scene;
class Physics {
    struct Impl;
    std::unique_ptr<Impl> p;
public:
    Physics();
    ~Physics();
    void load(const Scene &scene);
    void debugDraw(const glm::mat4 &vp) const;
    void step(float dt);
};
}
