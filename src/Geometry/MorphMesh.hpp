#pragma once
#include "Scene/Scene.hpp"
namespace rs {
enum class Shape { Cube, Sphere, Cylinder };
inline constexpr const char *shapeNames[] = {"Cube","Sphere","Cylinder"};
class MorphMesh {
public:
    explicit MorphMesh(glm::vec3 dimensions);
    const Mesh &geometry() const { return mesh; }
    void reset();
private:
    static constexpr int cells=16, row=cells+1, faceSize=row*row;
    Mesh mesh;
    std::vector<Vertex> original;
    std::vector<std::array<glm::vec3,3>> targets;
    glm::vec3 initialSize;
};
}
