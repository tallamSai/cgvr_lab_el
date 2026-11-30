#pragma once
#include "Renderer/FrameStream.hpp"
#include "Renderer/Targets.hpp"
#include "Renderer/PassTimers.hpp"
#include "Renderer/Settings.hpp"
#include "Scene/Lighting.hpp"
#include <filesystem>
#include <glm/glm.hpp>
namespace rs {
struct Surface {
    GLuint id{};
    int w{}, h{};
    ~Surface() { glDeleteTextures(1, &id); }
    void size(int, int);
};
class Post {
    struct Frame {
        glm::mat4 proj, invProj, view, invView, spotVP;
        glm::vec4 spot, point, spotColor, pointColor, axisCone, params, look, grade, pane, glass, boundsLo,
            boundsHi, center;
    } frame{};
    FrameStream uniformStream;
    GLuint aoProgram{}, bilateral{}, compose{};
    GLuint glassProgram{}, ssr{};
    Surface fogRaw, reflectionHits,depthTiles;
    GLuint tileDepthProgram{};
    GLuint fog{};
    GLuint bloom{}, adapt{}, meter{};
    double lastTime = 0;
    Surface down[6], up[6];
    Surface contactMask;
    Surface ping[2], occlusion;
    GLuint current{}, boundProgram{};
    int next{}, width{}, height{};
    void run(GLuint program, Surface &dst, int mode = 0);
    void composite(GLuint program, int mode = 0);

  public:
    GLuint displayBloom=0;
    explicit Post(const std::filesystem::path &);
    ~Post();
    GLuint apply(const Targets &, const RenderSettings &, const Lighting &, const glm::mat4 &,
                 const glm::mat4 &, const glm::mat4 &, int, int, PassTimers &);
};
} // namespace rs
