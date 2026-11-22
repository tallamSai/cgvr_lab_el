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
    void stretch(int axis, float metres);
    void cycle();
    void setShape(Shape shape);
    bool advance(float seconds);
    bool brushRay(glm::vec3 origin, glm::vec3 direction, float sigma, float amount);
    Shape targetShape() const { return target; }
    bool animating() const { return phase < 1.f; }
    bool dirty() const { return firstDirty < endDirty; }
    size_t firstDirty=0, endDirty=0;
    void uploaded() { firstDirty=mesh.vertices.size(); endDirty=0; }
private:
    static constexpr int cells=16, row=cells+1, faceSize=row*row;
    Mesh mesh;
    std::vector<Vertex> original;
    std::vector<std::array<glm::vec3,3>> targets;
    glm::vec3 initialSize, size, weights{1,0,0}, startWeights{1,0,0};
    Shape target = Shape::Cube;
    float phase = 1.f;
    std::vector<glm::vec3> offsets;
    struct Seam { std::array<int,3> copy{}; int count=0; };
    std::vector<Seam> seams;
    std::vector<glm::vec3> tangentU, previousNormals;
    void rebuildFrames();
    void evaluate();
    void changed(size_t index);
};
}
