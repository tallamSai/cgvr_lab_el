#pragma once
#include "Renderer/FrameStream.hpp"
#include "Scene/Scene.hpp"
#include <array>
namespace rs {
class Telemetry;
class MorphMesh;
class Preview {
  public:
    explicit Preview(const fs::path &shaders);
    ~Preview();
    Preview(const Preview &) = delete;
    Preview &operator=(const Preview &) = delete;
    int placementGhost=-1,storyGhost=-1,bridgeGhost=-1;
    bool storyGhosts=false;
    void outline(size_t node,bool visible){nodes[node].outline=visible;}
    void reveal(size_t i,float v){nodes[i].reveal=v;}
    int viewerGroup=-1;
    bool viewerBeauty=false;
    void studioBounds(glm::vec3 &low,glm::vec3 &high) const;
    unsigned materialProgram() const { return program; }
    void shadow(unsigned shader, const glm::mat4 &vp, glm::vec4 originRange,bool dynamic=false) const;
    void relocateProp(size_t root,const glm::mat4 &pose,glm::vec3 delta);
    void setEnabled(size_t node,bool enabled);
    void setNodeLocal(size_t node, const glm::mat4 &local);
    unsigned consumeCasterChanges(const Lighting &rig);
    void upload(Scene scene);
    void socketState(size_t mesh,glm::vec3 position,bool matched,ModeVisibility modes);
    void drawSockets(const glm::mat4 &vp,glm::vec3 eye,unsigned depth,Telemetry &stats,int width,int height,ViewMode mode) const;
    size_t uploadDeformation(size_t meshIndex, MorphMesh &shape);
    void draw(const glm::mat4 &viewProjection, int channel, Telemetry &stats, ViewMode mode = ViewMode::Normal,
              glm::vec4 eyeTime = {}, int layer = 0) const;

  private:
    struct Geometry {
        unsigned vao{}, vbo{}, ebo{};
        glm::vec3 lo{}, hi{};
        int count{}; bool dynamic=false;
        size_t material{};
    };
    struct Surface {
        Material material;
        std::array<unsigned, Channels> samplers{};
        std::array<bool, Channels> xyNormal{};
    };
    std::vector<unsigned> textures, samplers;
    std::vector<Geometry> geometry;
    std::vector<Surface> surfaces;
    std::vector<Node> nodes;
    struct Instance {
        size_t mesh, node;
        glm::vec3 center, extent;
        bool flipped;
        bool moved = false;
        glm::vec3 oldCenter{}, oldExtent{};
    };
    bool castersChanged = false;
    std::vector<unsigned char> touched;
    std::vector<Instance> instances;
    // Mode eligibility is immutable level data. Spatial culling remains per draw.
    std::array<std::vector<size_t>,9> candidates;
    std::array<std::vector<size_t>,2> casterLists;
    mutable std::vector<size_t> visible;
    mutable FrameStream matrices;
    void updateBounds(Instance &);
    struct Ghost {size_t mesh;glm::vec3 position;bool matched;ModeVisibility modes;};
    std::vector<Ghost> ghosts;
    std::vector<size_t> outlined;
    unsigned outlineProgram{},ghostProgram{},program{}, wireProgram{}, diagnosticProgram{};
};
void captureFrame(const fs::path &filename, int width, int height);
} // namespace rs
