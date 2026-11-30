#pragma once
#include "Renderer/Governor.hpp"
#include "Renderer/Environment.hpp"
#include "Renderer/Targets.hpp"
#include "Renderer/PassTimers.hpp"
#include "Renderer/Settings.hpp"
#include "Renderer/Post.hpp"
#include "Scene/Lighting.hpp"
namespace rs {
class Preview;
class Telemetry;
class Pipeline {
    Targets targets;
    Post post;
    Environment environment;
    Governor governor;
    PassTimers timers;
    Lighting rig;
    GLuint cull{}, depthProgram{}, tone{}, sky{}, atmosphere{}, vao{}, lightBuffer{}, tileBuffer{};
    GLuint lut{},steamFbo{},apertureProgram{};float apertureIntensity=0;bool apertureLive=false;
    Surface steamLayer;
    void drawSteam(const glm::mat4 &,const glm::mat4 &,int,int,int);
    unsigned noiseFrame = 0;
    GLuint compareSampler{};
    GLuint shadowQuery{};
    bool shadowPending = false;
    double refreshMs = 0;
    GLuint shadowFbo{}, spotMap{}, pointMap{};
    int shadowSize = 0, tiles = 0;
    glm::mat4 spotMatrix{1};
    bool pendingProbe = false, loaded = false;
    unsigned shadowDirty = 3, dynamicFaces=127;
    GLuint staticSpot{},staticPoint{},spotLayers{},cachedLayers{};
    std::array<glm::mat4,3> auxiliaryVP{};
    void resizeShadows(int size);
    void shadows(Preview &, int count);
    void cullLights(const glm::mat4 &, const glm::mat4 &, int, int, int);
    void materials(Preview &, const RenderSettings &, glm::vec3, int, int, bool);
    void captureProbe(Preview &, Telemetry &, int);

  public:
    explicit Pipeline(const std::filesystem::path &root);
    ~Pipeline();
    void powerAperture(bool powered);
    void refreshStudio(){pendingProbe=true;shadowDirty=3;dynamicFaces=127;}
    void updateLight(int index, const Light &light);
    void load(const Lighting &, const std::filesystem::path &root);
    void render(Preview &, Telemetry &, int w, int h, const glm::mat4 &view, glm::vec3 eye, bool measure);
    std::array<double, 3> cpuSections{};
    double shadowRefreshMs() const { return refreshMs; }
    void finishDisplay(Telemetry &ui);
    void loadGovernor(const std::filesystem::path &p, RenderSettings &s,int style=0){governor.setEnvironment(style);governor.load(p,s);}
    int sceneSamples(const RenderSettings &s) const { return governor.effectsFirst() && s.preset==2?1:governor.sceneSamples(s); }
    void saveGovernor(const std::filesystem::path &p)const{governor.save(p);}
    void prepareBenchmark(){timers.prepareBenchmark();}
    const GpuTail& tailReport()const{return timers.tailReport();}
    auto mean() { return timers.mean(); }
};
} // namespace rs
