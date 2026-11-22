#pragma once
#include <memory>
#include <glm/glm.hpp>
namespace rs {
class Physics {
    struct Impl;
    std::unique_ptr<Impl> p;
public:
    Physics();
    ~Physics();
    void step(float dt);
};
}
