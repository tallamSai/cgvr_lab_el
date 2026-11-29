#pragma once
#include "Scene/ModeVisibility.hpp"
#include <filesystem>
#include <array>
#include <glm/glm.hpp>
#include <vector>
namespace rs {
inline constexpr const char *presets[] = {"Low", "Medium", "High", "Ultra"};
inline constexpr const char *passes[] = {
    "shadow",      "light_culling",        "opaque", "resolve",     "ssr",           "gtao",
    "contact",     "ao_denoise_composite", "glass",  "volumetrics", "auto_exposure", "bloom",
    "tonemap_lens"};
struct GpuTail {
    std::array<double,13> worstPasses{};
    glm::vec3 eye{};
    double worstMs{},p99Ms{};
    size_t frames{},above12{},worstFrame{};
};
class Bench {
    std::vector<double> times;
    size_t skippedLowFrames=0;
    double start = -1, previous = 0;

  public:
    int room=0;
    explicit Bench(bool enabled) {
        if (enabled)
            times.reserve(500000);
    }
    glm::mat4 view(double now, glm::vec3 &eye);
    std::array<double, 3> sections{};
    double morphSeconds=0, morphActiveSeconds=0, morphMaxSeconds=0;
    double interactionMs=0;
    size_t interactionFrames=0;
    size_t morphBytes=0, morphFrames=0;
    bool morphSequence=false;
    size_t physSteps=0,activeSum=0,contactSum=0;double physicsSum=0;float maxPenetration=0;unsigned sleeping=0;bool physSequence=false,governorEnabled=false;int peakTier=0;float minScale=1;
    int startTier=0, startSamples=1;
    float startScale=1.f;
    unsigned clockSamples=0,maxClock=0,maxTemp=0;unsigned long long clockSum=0,throttleFlags=0;
    double submitSeconds = 0, swapSeconds = 0;
    bool complete(double now);
    void write(const std::filesystem::path &, int preset, const std::array<double, 13> &gpu,
               double shadowMs,const GpuTail& tail={}, ViewMode mode=ViewMode::Normal) const;
};
} // namespace rs
