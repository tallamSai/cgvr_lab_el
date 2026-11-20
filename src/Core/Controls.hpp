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
    Count
};
class Controls {
  public:
    explicit Controls(GLFWwindow *window, bool capture);
    bool held(Action action) const;
    bool pressed(Action action);
    glm::vec2 mouseDelta();
    void capture(bool enable);
    void fullscreen();
    bool captured() const { return locked; }

  private:
    GLFWwindow *window;
    std::array<bool, static_cast<size_t>(Action::Count)> down{}, edge{};
    glm::dvec2 cursor{}, delta{};
    bool locked = false, baseline = false, borderless = false, maximized = false;
    int x{}, y{}, width{}, height{};
};
struct Camera {
    glm::vec3 previous{0, 1.65f, 4}, current = previous;
    float yaw = -90, pitch = 0;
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
    void wait(double deadline) const;

  private:
    void *timer = nullptr;
};
} // namespace rs
