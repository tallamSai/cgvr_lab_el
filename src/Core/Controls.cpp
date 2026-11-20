#include "Core/Controls.hpp"
#include <GLFW/glfw3.h>
#include <glm/gtc/matrix_transform.hpp>
#include <windows.h>
#include <algorithm>
#include <cmath>
namespace rs {
namespace {
constexpr std::array keys{GLFW_KEY_W, GLFW_KEY_S,          GLFW_KEY_A,   GLFW_KEY_D,   GLFW_KEY_E,
                          GLFW_KEY_Q, GLFW_KEY_LEFT_SHIFT, GLFW_KEY_TAB, GLFW_KEY_F11, GLFW_KEY_ESCAPE,
                          GLFW_KEY_G, GLFW_KEY_V,          GLFW_KEY_F};
static_assert(keys.size() == static_cast<size_t>(Action::Count));
Controls &controls(GLFWwindow *w) { return *static_cast<Controls *>(glfwGetWindowUserPointer(w)); }
} // namespace
Controls::Controls(GLFWwindow *w, bool captureMouse) : window(w) {
    glfwSetWindowUserPointer(w, this);
    glfwSetKeyCallback(w, [](GLFWwindow *w, int key, int, int state, int) {
        const auto it = std::find(keys.begin(), keys.end(), key);
        if (it == keys.end() || state == GLFW_REPEAT)
            return;
        const auto index = it - keys.begin();
        auto &input = controls(w);
        input.down[index] = state == GLFW_PRESS;
        if (state == GLFW_PRESS)
            input.edge[index] = true;
    });
    glfwSetCursorPosCallback(w, [](GLFWwindow *w, double x, double y) {
        auto &input = controls(w);
        const glm::dvec2 next{x, y};
        if (input.locked && input.baseline)
            input.delta += next - input.cursor;
        input.cursor = next;
        input.baseline = true;
    });
    glfwSetWindowFocusCallback(w, [](GLFWwindow *w, int focus) {
        if (focus)
            return;
        auto &input = controls(w);
        input.down.fill(false);
        input.edge.fill(false);
        input.capture(false);
    });
    capture(captureMouse);
}
void Controls::capture(bool enable) {
    locked = enable && glfwGetWindowAttrib(window, GLFW_FOCUSED);
    glfwSetInputMode(window, GLFW_CURSOR, locked ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    if (glfwRawMouseMotionSupported())
        glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, locked ? GLFW_TRUE : GLFW_FALSE);
    delta = {};
    baseline = false;
}
bool Controls::held(Action a) const { return locked && down[static_cast<size_t>(a)]; }
bool Controls::pressed(Action a) {
    auto &value = edge[static_cast<size_t>(a)];
    bool result = value;
    value = false;
    return result;
}
glm::vec2 Controls::mouseDelta() {
    glm::vec2 d(delta);
    delta = {};
    return d;
}
void Controls::fullscreen() {
    if (!borderless) {
        maximized = glfwGetWindowAttrib(window, GLFW_MAXIMIZED) != 0;
        if (maximized)
            glfwRestoreWindow(window);
        glfwGetWindowPos(window, &x, &y);
        glfwGetWindowSize(window, &width, &height);
        int count = 0;
        auto monitors = glfwGetMonitors(&count);
        GLFWmonitor *chosen = glfwGetPrimaryMonitor();
        int best = 0;
        for (int i = 0; i < count; ++i) {
            int mx, my;
            glfwGetMonitorPos(monitors[i], &mx, &my);
            auto mode = glfwGetVideoMode(monitors[i]);
            if (!mode)
                continue;
            int area = std::max(0, std::min(x + width, mx + mode->width) - std::max(x, mx)) *
                       std::max(0, std::min(y + height, my + mode->height) - std::max(y, my));
            if (area > best) {
                best = area;
                chosen = monitors[i];
            }
        }
        if (!chosen)
            return;
        int mx, my;
        glfwGetMonitorPos(chosen, &mx, &my);
        auto mode = glfwGetVideoMode(chosen);
        if (!mode)
            return;
        glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_FALSE);
        glfwSetWindowMonitor(window, nullptr, mx, my, mode->width, mode->height, GLFW_DONT_CARE);
    } else {
        glfwSetWindowAttrib(window, GLFW_DECORATED, GLFW_TRUE);
        glfwSetWindowMonitor(window, nullptr, x, y, width, height, GLFW_DONT_CARE);
        if (maximized)
            glfwMaximizeWindow(window);
    }
    borderless = !borderless;
    baseline = false;
}
glm::vec3 Camera::direction() const {
    float y = glm::radians(yaw), p = glm::radians(pitch);
    return {std::cos(y) * std::cos(p), std::sin(p), std::sin(y) * std::cos(p)};
}
void Camera::look(glm::vec2 d) {
    yaw = std::remainder(yaw + d.x * 0.08f, 360.f);
    pitch = std::clamp(pitch - d.y * 0.08f, -89.f, 89.f);
}
void Camera::step(const Controls &in, float dt) {
    previous = current;
    auto axis = [&](Action a, Action b) { return float(in.held(a)) - float(in.held(b)); };
    auto forward = direction();
    const glm::vec3 up(0, 1, 0);
    auto right = glm::normalize(glm::cross(forward, up));
    if (!flying)
        forward = glm::normalize(glm::cross(up, right));
    auto travel = forward * axis(Action::Forward, Action::Back) + right * axis(Action::Right, Action::Left);
    if (flying)
        travel += up * axis(Action::Up, Action::Down);
    if (glm::dot(travel, travel) > 0)
        current += glm::normalize(travel) * dt * (in.held(Action::Fast) ? 7.f : 2.4f);
}
glm::mat4 Camera::view(float alpha) const {
    // Translation follows fixed simulation ticks. Orientation uses this frame's raw mouse event.
    auto eye = glm::mix(previous, current, alpha);
    return glm::lookAt(eye, eye + direction(), glm::vec3(0, 1, 0));
}
FramePacer::FramePacer() {
    timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer)
        timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
}
FramePacer::~FramePacer() {
    if (timer)
        CloseHandle(timer);
}
void FramePacer::wait(double deadline) const {
    double remaining = deadline - glfwGetTime();
    if (remaining <= 0)
        return;
    if (remaining > 0.00045 && timer) {
        LARGE_INTEGER delay;
        delay.QuadPart = -static_cast<LONGLONG>((remaining - 0.00035) * 1e7);
        if (SetWaitableTimer(timer, &delay, 0, nullptr, nullptr, FALSE))
            WaitForSingleObject(timer, INFINITE);
    }
    while (glfwGetTime() < deadline)
        YieldProcessor();
}
} // namespace rs
