#pragma once
#include "Scene/Scene.hpp"
namespace rs {
enum class Shape { Cube, Sphere, Cylinder };
inline constexpr const char *shapeNames[] = {"Cube", "Sphere", "Cylinder"};
struct ColliderDescription {
    Shape shape = Shape::Cube;
    glm::vec3 lo{}, hi{};
    bool transitioning = false, sculpted = false;
    glm::vec3 maxBrushOffset{};
    glm::vec3 dimensions() const { return hi - lo; }
    float rayDistance(glm::vec3 origin, glm::vec3 direction) const;
};
enum class BrushMode {Push,Pull,Smooth,Flatten};
struct SurfaceHit {glm::vec3 point{}, normal{};};
class MorphMesh {
  public:
    struct Parameters {
        glm::vec3 size;float blend,startBlend,phase;Shape target;
        bool operator==(const Parameters &b) const {return size==b.size && blend==b.blend && startBlend==b.startBlend && phase==b.phase && target==b.target;}
    };
    Parameters parameters() const {return {size,blendValue,startBlend,phase,target};}
    const auto &displacements() const { return offsets; }
    void restore(const Parameters &params,const glm::vec3 *displacement);
    explicit MorphMesh(glm::vec3 dimensions);
    const Mesh &geometry() const { return mesh; }
    void reset();
    bool resize(glm::vec3 dimensions);
    void stretch(int axis, float metres);
    void cycle();
    float blend() const {return blendValue;}
    void setBlend(float value);
    void setShape(Shape shape);
    bool advance(float seconds);
    bool pick(glm::vec3 origin,glm::vec3 direction,SurfaceHit &hit) const;
    void sculpt(const SurfaceHit &,float radius,float strength,BrushMode,int mirrorAxis,float limit);
    bool brushRay(glm::vec3 origin, glm::vec3 direction, float sigma, float amount);
    const ColliderDescription &collider() const { return bounds; }
    Shape targetShape() const { return target; }
    bool animating() const { return phase < 1.f; }
    bool dirty() const { return firstDirty < endDirty; }
    size_t firstDirty = 0, endDirty = 0;
    void uploaded() {
        firstDirty = mesh.vertices.size();
        endDirty = 0;
    }

  private:
    static constexpr int cells = 8, row = cells + 1, faceSize = row * row;
    ColliderDescription bounds;
    Mesh mesh;
    std::vector<Vertex> original;
    std::vector<std::array<glm::vec3, 3>> targets;
    glm::vec3 initialSize, size, weights{1, 0, 0}, startWeights{1, 0, 0};
    Shape target = Shape::Cube;
    float phase = 1.f,blendValue=0,startBlend=0;
    void sampleBlend(float value);
    std::vector<glm::vec3> offsets;
    struct Seam {
        std::array<int, 3> copy{};
        int count = 0;
    };
    std::vector<Seam> seams;
    std::vector<glm::vec3> tangentU, previousNormals;
    void rebuildFrames();
    void evaluate();
    void changed(size_t index);
};
} // namespace rs
