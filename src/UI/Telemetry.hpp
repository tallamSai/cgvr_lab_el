#pragma once
#include "Renderer/Settings.hpp"
#include <array>
#include <cstdint>
struct GLFWwindow;
namespace rs {
struct Stats {
    float meanMs{}, p99Ms{}, lowFps{}, gpuMs{}, gpuP99Ms{};
    int frames{}, draws{}, triangles{};
};
class Telemetry {
  public:
    explicit Telemetry(GLFWwindow *window);
    ~Telemetry();
    void sample(double seconds);
    void beginScene();
    void endScene();
    void overlay(bool interactive);
    bool wantsKeyboard() const;
    bool wantsMouse() const;
    Stats summarize() const;
    float lastSceneGpuMs() const { return gpuMs; }
    RenderSettings settings;
    bool preview = true, vsync = true;
    int cap = 0, draws = 0, triangles = 0, channel = 0;

  private:
    static constexpr int capacity = 2048;
    std::array<float, capacity> times{}, gpuTimes{};
    int gpuHead = 0, gpuCount = 0;
    bool sampling = false;
    bool uiInteractive = true;
    GLFWwindow* window = nullptr;
    int head = 0, count = 0;
    // Separate start/end timestamps let the CPU poll an older pair without blocking on this frame.
    std::array<unsigned, 16> queries{};
    std::array<bool, 8> pending{};
    unsigned slot = 0;
    bool recording = false;
    float gpuMs = 0;
};
} // namespace rs
