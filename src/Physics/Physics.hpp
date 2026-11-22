#pragma once
#include <memory>
#include <glm/glm.hpp>
namespace rs {
class GeometryLab;struct Scene;struct Camera;class Controls;
class Physics {
    struct Impl;
    std::unique_ptr<Impl> p;
public:
    Physics();
    ~Physics();
    void load(const Scene &scene,GeometryLab &lab);
    void interpolate(GeometryLab &lab,float alpha);
    void synchronize(GeometryLab &lab,int scripted=-1);
    void debugDraw(const glm::mat4 &vp) const;
    void character(Camera &,const Controls &,float dt,bool jump);
    void step(float dt);
};
}
