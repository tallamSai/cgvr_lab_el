#pragma once
#include <glm/glm.hpp>
#include <array>
struct GLFWwindow;
namespace rs {
enum class Action {
    Forward,
    Back,
    Left,
    Right,
    Up,
    Down,
    Fast,
    Mouse,
    Fullscreen,
    Quit,
    Walk,
    Vsync,
    Cap,
    Normal,
    Wire,
    Thermal,
    Xray,
    Depth,
    Thinner,
    Thicker,
    Edit,
    AxisX,
    AxisY,
    AxisZ,
    Morph,
    Brush,
    Reset,
    Translate,
    Jump,
    Carry,
    Help,
    MenuUp,
    MenuDown,
    MenuLeft,
    MenuRight,
    Confirm,
    Count
};
class Controls {
  public:
    explicit Controls(GLFWwindow *window);
    void discardEdges() {
        edge.fill(false);
        wheel = 0;
        dab = false;
        delta = {};
    }
    bool sizeContext=false;
    bool editContext = false, typing = false, confirmSize = false;
    char number[32]{};
    bool shift() const;
    bool ctrl() const;
    bool alt() const;
    bool rightButton() const;
    bool leftButton() const;
    bool held(Action action) const;
    bool pressed(Action action);
    glm::vec2 mouseDelta();
    float takeWheel() { float n=wheel; wheel=0; return n; }
    bool brushPressed() {bool b=dab;dab=false;return b;}
    void capture(bool enable);
    void fullscreen();
    bool captured() const { return locked; }
    bool rawActive() const { return raw; }

  private:
    float wheel=0; bool dab=false;
    GLFWwindow *window;
    std::array<bool, static_cast<size_t>(Action::Count)> edge{};
    glm::dvec2 cursor{}, delta{};
    bool locked = false, raw = false, baseline = false, borderless = false, maximized = false;
    int x{}, y{}, width{}, height{};
};
struct Camera {
    glm::vec3 previous{0, 1.65f, 4}, current = previous;
    float yaw = -90, pitch = 0;
    float previousBob=0,currentBob=0;
    bool flying = true;
    void look(glm::vec2 delta);
    void step(const Controls &input, float dt);
    glm::mat4 view(float alpha) const;

  private:
    glm::vec3 direction() const;
};
class FramePacer {
  public:
    FramePacer();
    ~FramePacer();
    FramePacer(const FramePacer &) = delete;
    FramePacer &operator=(const FramePacer &) = delete;
    void wait(double frameStart, int cap);
    void reset();
    bool highResolutionTimer() const { return highResolution; }
    bool periodActive() const { return periodGranted; }

  private:
    void *timer = nullptr;
    bool highResolution = false, periodGranted = false;
    int previousCap = 0;
    double deadline = 0;
    double wakeGuard = 0.00035;
};
} // namespace rs
