#include "Core/Controls.hpp"
#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>
#include <glm/gtc/matrix_transform.hpp>
#include <windows.h>
#include <timeapi.h>
#include <stdexcept>
#include <vector>
#include <cstring>
#include <algorithm>
#include <cmath>
namespace rs {
namespace {
constexpr std::array keys{GLFW_KEY_W,
                          GLFW_KEY_S,
                          GLFW_KEY_A,
                          GLFW_KEY_D,
                          GLFW_KEY_R,
                          GLFW_KEY_LEFT_CONTROL,
                          GLFW_KEY_LEFT_SHIFT,
                          GLFW_KEY_TAB,
                          GLFW_KEY_F11,
                          GLFW_KEY_ESCAPE,
                          GLFW_KEY_G,
                          GLFW_KEY_V,
                          GLFW_KEY_C,
                          GLFW_KEY_Q,
                          GLFW_KEY_1,
                          GLFW_KEY_2,
                          GLFW_KEY_3,
                          GLFW_KEY_4,
                          GLFW_KEY_LEFT_BRACKET,
                          GLFW_KEY_RIGHT_BRACKET,
                          GLFW_KEY_F,
                          GLFW_KEY_X,
                          GLFW_KEY_Y,
                          GLFW_KEY_Z,
                          GLFW_KEY_M,
                          GLFW_KEY_B,
                          GLFW_KEY_BACKSPACE,
                          GLFW_KEY_T,
                          GLFW_KEY_SPACE,
                          GLFW_KEY_E,
                          GLFW_KEY_H,
                          GLFW_KEY_UP,
                          GLFW_KEY_DOWN,
                          GLFW_KEY_LEFT,
                          GLFW_KEY_RIGHT,
                          GLFW_KEY_ENTER};
static_assert(keys.size() == static_cast<size_t>(Action::Count));
Controls &controls(GLFWwindow *w) { return *static_cast<Controls *>(glfwGetWindowUserPointer(w)); }
// glfwRawMouseMotionSupported() reports platform capability. Verify the actual
// mouse TLC registration against this HWND once per capture, including remote sessions.
bool ownsRawMouse(GLFWwindow *window) {
    UINT count = 0;
    if (GetRegisteredRawInputDevices(nullptr, &count, sizeof(RAWINPUTDEVICE)) == UINT(-1) || count == 0)
        return false;
    std::vector<RAWINPUTDEVICE> devices(count);
    const UINT actual = GetRegisteredRawInputDevices(devices.data(), &count, sizeof(RAWINPUTDEVICE));
    if (actual == UINT(-1))
        return false;
    for (UINT i = 0; i < actual; ++i) {
        const auto &device = devices[i];
        if (device.usUsagePage == 1 && device.usUsage == 2 && device.hwndTarget == glfwGetWin32Window(window))
            return true;
    }
    return false;
}
} // namespace
Controls::Controls(GLFWwindow *w) : window(w) {
    glfwSetWindowUserPointer(w, this);
    glfwSetKeyCallback(w, [](GLFWwindow *w, int key, int, int state, int) {
        auto &c = controls(w);
        if (c.locked && c.sizeContext && (key == GLFW_KEY_ENTER || key == GLFW_KEY_KP_ENTER)) {
            if (state == GLFW_PRESS) {
                if (c.typing && key != GLFW_KEY_TAB && key != GLFW_KEY_F11) {
                    c.confirmSize = true;
                    c.typing = false;
                } else {
                    c.number[0] = 0;
                    c.typing = true;
                }
            }
            return;
        }
        if (c.typing && key != GLFW_KEY_TAB && key != GLFW_KEY_F11) {
            if (key == GLFW_KEY_ESCAPE && state == GLFW_PRESS)
                c.typing = false;
            if (key == GLFW_KEY_BACKSPACE && state != GLFW_RELEASE && c.number[0])
                c.number[std::strlen(c.number) - 1] = 0;
            return;
        }
        const auto it = std::find(keys.begin(), keys.end(), key);
        if (it == keys.end() || state == GLFW_REPEAT)
            return;
        const auto index = it - keys.begin();
        auto &input = controls(w);
        if (state == GLFW_PRESS) {
            // Several presses can arrive in one glfwPollEvents batch. Keep the last
            // view request in arrival order, independent of its numeric hotkey.
            if (index >= int(Action::Normal) && index <= int(Action::Depth))
                std::fill(input.edge.begin()+int(Action::Normal), input.edge.begin()+int(Action::Depth)+1, false);
            input.edge[index] = true;
        }
    });
    glfwSetCharCallback(w, [](GLFWwindow *w, unsigned cp) {
        auto &c = controls(w);
        if (!c.typing || cp < 32 || cp > 126)
            return;
        auto n = std::strlen(c.number);
        if (n + 1 < sizeof(c.number)) {
            c.number[n] = char(cp);
            c.number[n + 1] = 0;
        }
    });
    glfwSetScrollCallback(w, [](GLFWwindow *w,double,double y){
        auto &c=controls(w); if(c.locked)c.wheel+=float(y);
    });
    glfwSetMouseButtonCallback(w, [](GLFWwindow *w,int button,int state,int){
        auto &c=controls(w); if(c.locked && button==GLFW_MOUSE_BUTTON_LEFT && state==GLFW_PRESS)c.dab=true;
    });
    glfwSetCursorPosCallback(w, [](GLFWwindow *w, double x, double y) {
        auto &input = controls(w);
        const glm::dvec2 next{x, y};
        if (input.locked && input.baseline)
            input.delta += next - input.cursor;
        input.cursor = next;
        input.baseline = true;
    });
    glfwSetWindowIconifyCallback(w, [](GLFWwindow *w,int minimized){
        if(minimized){auto &input=controls(w);input.discardEdges();input.capture(false);}
    });
    glfwSetWindowFocusCallback(w, [](GLFWwindow *w, int focus) {
        if (focus)
            return;
        auto &input = controls(w);
        input.edge.fill(false);
        input.capture(false);
    });
    capture(false);
}
void Controls::capture(bool enable) {
    typing = confirmSize = false;
    locked = false;
    raw = false;
    delta = {};
    baseline = false;
    const bool takeMouse = enable && glfwGetWindowAttrib(window, GLFW_FOCUSED);
    if (!takeMouse && glfwRawMouseMotionSupported())
        glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
    glfwSetInputMode(window, GLFW_CURSOR, takeMouse ? GLFW_CURSOR_DISABLED : GLFW_CURSOR_NORMAL);
    locked = takeMouse && glfwGetInputMode(window, GLFW_CURSOR) == GLFW_CURSOR_DISABLED;
    if (!locked)
        return;
    if (glfwRawMouseMotionSupported()) {
        glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_TRUE);
        raw = glfwGetInputMode(window, GLFW_RAW_MOUSE_MOTION) && ownsRawMouse(window);
        if (!raw)
            glfwSetInputMode(window, GLFW_RAW_MOUSE_MOTION, GLFW_FALSE);
    }
    // GLFW's disabled-cursor coordinates are virtual and unbounded. Seeding here
    // preserves even the first relative packet without a warp or smoothing filter.
    glfwGetCursorPos(window, &cursor.x, &cursor.y);
    baseline = true;
}
bool Controls::shift() const {
    return glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) || glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT);
}
bool Controls::ctrl() const {
    return glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) || glfwGetKey(window, GLFW_KEY_RIGHT_CONTROL);
}
bool Controls::alt() const {
    return glfwGetKey(window, GLFW_KEY_LEFT_ALT) || glfwGetKey(window, GLFW_KEY_RIGHT_ALT);
}
bool Controls::rightButton() const {
    return locked && glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS;
}
bool Controls::leftButton() const {
    return locked && glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
}
bool Controls::held(Action a) const {
    return locked && !typing && !(editContext && a == Action::Down && ctrl()) &&
           glfwGetKey(window, keys[static_cast<size_t>(a)]) == GLFW_PRESS;
}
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
    eye.y+=glm::mix(previousBob,currentBob,alpha);
    return glm::lookAt(eye, eye + direction(), glm::vec3(0, 1, 0));
}
FramePacer::FramePacer() {
    timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                   TIMER_MODIFY_STATE | SYNCHRONIZE);
    highResolution = timer != nullptr;
    if (!timer)
        timer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
}
FramePacer::~FramePacer() {
    reset();
    if (timer)
        CloseHandle(timer);
}
void FramePacer::reset() {
    if (periodGranted) {
        timeEndPeriod(1);
        periodGranted = false;
    }
    previousCap = 0;
    deadline = 0;
    wakeGuard = 0.00035;
}
void FramePacer::wait(double start, int cap) {
    if (cap <= 0) {
        if (previousCap)
            reset();
        return;
    }
    if (!timer)
        throw std::runtime_error("Cannot create a Windows frame pacing timer");
    const double period = 1.0 / cap;
    if (previousCap != cap) {
        reset();
        previousCap = cap;
        // The high-resolution timer has its own precision. Scope the multimedia timer
        // request to active capping on Windows versions that require the legacy fallback.
        periodGranted = !highResolution && timeBeginPeriod(1) == TIMERR_NOERROR;
    }
    // Carry the deadline across ordinary wake jitter. A long stall starts a fresh cadence
    // so we never submit a burst of replay frames to catch up with an obsolete deadline.
    if (deadline == 0 || start > deadline + period * 0.25)
        deadline = start;
    deadline += period;
    const double beforeWait = glfwGetTime();
    const double remaining = deadline - beforeWait;
    if (remaining <= 0) {
        deadline = 0;
        return;
    }
    const double guard = std::min(wakeGuard, period * 0.1);
    if (remaining > guard) {
        LARGE_INTEGER due;
        due.QuadPart = -std::max<LONGLONG>(1, static_cast<LONGLONG>((remaining - guard) * 1e7));
        if (!SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) ||
            WaitForSingleObject(timer, INFINITE) != WAIT_OBJECT_0)
            throw std::runtime_error("Windows frame wait failed");
        // Measure only kernel wake overshoot. Keep spin time bounded even after preemption.
        const double over = glfwGetTime() - (deadline - guard);
        const double target = std::clamp(over + 0.00008, 0.00012, 0.00045);
        wakeGuard = std::max(target, 0.97 * wakeGuard + 0.03 * target);
    }
    while (glfwGetTime() < deadline)
        YieldProcessor();
}
} // namespace rs
