#include "UI/Telemetry.hpp"
#include "Core/Controls.hpp"
#include "Levels/Level.hpp"
#include "Renderer/Preview.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <future>
#include <fstream>
#include <chrono>
#include <algorithm>
#include <atomic>
#include <string>
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
}
static std::atomic_int errors{0};
static void GLAPIENTRY debugMessage(GLenum, GLenum type, GLuint, GLenum severity, GLsizei, const GLchar *msg,
                                    const void *) {
    if (type == GL_DEBUG_TYPE_ERROR)
        ++errors;
    if (severity != GL_DEBUG_SEVERITY_NOTIFICATION)
        std::fprintf(stderr, "OpenGL: %s\n", msg);
}
int main(int argc, char **argv) {
    glfwSetErrorCallback([](int code, const char *msg) { std::fprintf(stderr, "GLFW %d: %s\n", code, msg); });
    if (!glfwInit())
        return 1;
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 5);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
    glfwWindowHint(GLFW_SRGB_CAPABLE, GLFW_TRUE);
    int limit = 0, cap = 0, widthHint = 1280, heightHint = 720, inspect = 0, warmup = 90;
    bool sync = true, screenshot = false, borderless = false, profile = false;
    std::string levelName = "foundation.json";
    try {
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if (a == "--no-vsync") {
                sync = false;
                continue;
            }
            if (a == "--profile") {
                profile = true;
                continue;
            }
            if (a == "--borderless") {
                borderless = true;
                continue;
            }
            if (a == "--capture") {
                screenshot = true;
                continue;
            }
            if (a == "--level" && i + 1 < argc) {
                levelName = argv[++i];
                continue;
            }
            if (i + 1 >= argc)
                throw std::runtime_error("Option needs a value");
            int n = std::stoi(argv[++i]);
            if (n < 0)
                throw std::runtime_error("Expected a nonnegative value");
            if (a == "--frames")
                limit = n;
            else if (a == "--cap")
                cap = n;
            else if (a == "--channel" && n <= 4)
                inspect = n;
            else if (a == "--warmup")
                warmup = n;
            else if (a == "--width")
                widthHint = n;
            else if (a == "--height")
                heightHint = n;
            else
                throw std::runtime_error("Unknown option " + a);
        }
    } catch (const std::exception &e) {
        std::fprintf(stderr, "%s\n", e.what());
        glfwTerminate();
        return 2;
    }
    GLFWwindow *w =
        glfwCreateWindow(widthHint, heightHint, "REALITY SHIFT | Asset inspection", nullptr, nullptr);
    if (!w) {
        glfwTerminate();
        return 1;
    }
    int status = 0;
    try {
        glfwMakeContextCurrent(w);
        if (!gladLoadGL(glfwGetProcAddress) || !GLAD_GL_VERSION_4_5)
            throw std::runtime_error("OpenGL 4.5 core required");
        glEnable(GL_DEBUG_OUTPUT);
#ifdef RS_DEBUG
        glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
#endif
        glDebugMessageCallback(debugMessage, nullptr);
        std::printf("GPU %s | GL %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
        const auto root = rs::resourceRoot();
        const auto assets = root / "assets";
        auto loading = std::async(std::launch::async, rs::loadLevel, assets, assets / "levels" / levelName);
        rs::Preview preview(root / "shaders");
        glfwSetWindowTitle(w, "REALITY SHIFT | Loading inspection assets");
        rs::Controls input(w, !limit);
        if (borderless)
            input.fullscreen();
        rs::Camera camera;
        rs::FramePacer pacer;
        rs::Telemetry telemetry(w);
        telemetry.cap = cap;
        telemetry.vsync = sync;
        glfwSwapInterval(sync);
        telemetry.channel = inspect;
        constexpr double tick = 1.0 / 120.0;
        int64_t rendered = 0;
        int fbw = 0, fbh = 0;
        const int64_t stopFrame = int64_t(limit) + warmup;
        std::array<std::array<double, 5>, 2048> trace{};
        size_t traceFrames = 0;
        bool ready = false, snapHeld = false;
        double previous = glfwGetTime(), accumulator = 0;
        while (!glfwWindowShouldClose(w) && (!limit || rendered < stopFrame)) {
            const double pollStart = profile ? glfwGetTime() : 0;
            glfwPollEvents();
            if (input.pressed(rs::Action::Quit))
                break;
            if (input.pressed(rs::Action::Mouse))
                input.capture(!input.captured());
            if (input.pressed(rs::Action::Fullscreen))
                input.fullscreen();
            if (input.pressed(rs::Action::Walk))
                camera.flying = !camera.flying;
            if (input.pressed(rs::Action::Vsync))
                telemetry.vsync = !telemetry.vsync;
            if (input.pressed(rs::Action::Cap)) {
                constexpr int caps[] = {60, 90, 120, 144, 0};
                auto p =
                    std::find_if(std::begin(caps), std::end(caps), [&](int n) { return n > telemetry.cap; });
                telemetry.cap = p == std::end(caps) ? 0 : *p;
            }
            if (sync != telemetry.vsync) {
                sync = telemetry.vsync;
                glfwSwapInterval(sync);
            }
            int width, height;
            glfwGetFramebufferSize(w, &width, &height);
            if (!width || !height || glfwGetWindowAttrib(w, GLFW_ICONIFIED)) {
                glfwWaitEventsTimeout(0.1);
                previous = glfwGetTime();
                continue;
            }
            const double now = glfwGetTime(), elapsed = now - previous;
            previous = now;
            fbw = width;
            fbh = height;
            if (!ready && loading.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                auto scene = loading.get();
                camera.previous = camera.current = scene.camera;
                size_t cooked = 0;
                for (const auto &im : scene.images)
                    if (im.format != rs::Pixels::Rgba)
                        ++cooked;
                std::printf("level=%s nodes=%zu meshes=%zu materials=%zu textures=%zu BC=%zu\n",
                            levelName.c_str(), scene.nodes.size(), scene.meshes.size(),
                            scene.materials.size(), scene.images.size(), cooked);
                preview.upload(std::move(scene));
                ready = true;
                glfwSetWindowTitle(w, "REALITY SHIFT | Asset inspection");
            }
            if (ready && rendered >= warmup && rendered > 0)
                telemetry.sample(elapsed);
            // Limit recovery after a breakpoint or window drag to eight physics steps.
            accumulator = std::min(accumulator + elapsed, 8 * tick);
            camera.look(input.mouseDelta());
            while (accumulator >= tick) {
                camera.step(input, static_cast<float>(tick));
                accumulator -= tick;
            }
            const auto view = camera.view(static_cast<float>(accumulator / tick));
            auto projection = glm::perspective(glm::radians(62.f), float(width) / height, 0.05f, 150.f);
            glViewport(0, 0, width, height);
            telemetry.beginScene();
            glClearColor(0.035f, 0.05f, 0.07f, 1);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            if (ready && telemetry.preview)
                preview.draw(projection * view, telemetry.channel, telemetry);
            telemetry.endScene();
            const double overlayStart = profile ? glfwGetTime() : 0;
            telemetry.overlay(!input.captured());
            if (ready)
                ++rendered;
            bool snap = glfwGetKey(w, GLFW_KEY_F12) == GLFW_PRESS;
            if ((snap && !snapHeld) ||
                (ready && screenshot && rendered == (limit ? stopFrame : int64_t(warmup) + 1))) {
                const auto file = root / "build" / "screenshots" /
                                  ("inspection-" +
                                   std::to_string(static_cast<long long>(
                                       std::chrono::system_clock::now().time_since_epoch().count())) +
                                   ".png");
                rs::captureFrame(file, width, height);
                std::printf("capture=%s\n", file.string().c_str());
            }
            snapHeld = snap;
            const double swapStart = profile ? glfwGetTime() : 0;
            glfwSwapBuffers(w);
            const double capStart = profile ? glfwGetTime() : 0;
            if (telemetry.cap > 0)
                pacer.wait(now + 1.0 / telemetry.cap);
            if (profile && ready && rendered > warmup) {
                trace[traceFrames++ % trace.size()] = {now - pollStart, overlayStart - now,
                                                       swapStart - overlayStart, capStart - swapStart,
                                                       glfwGetTime() - capStart};
            }
        }
        std::printf("framebuffer=%dx%d warmup=%d vsync=%d cap=%d\n", fbw, fbh, warmup, int(sync),
                    telemetry.cap);
        std::printf("camera_m=(%.3f,%.3f,%.3f) raw_mouse_available=%d\n", camera.current.x, camera.current.y,
                    camera.current.z, glfwRawMouseMotionSupported());
        if (profile && traceFrames) {
            auto path =
                root / "build" /
                ("frame-trace-" +
                 std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + ".csv");
            std::ofstream output(path);
            output.exceptions(std::ios::badbit | std::ios::failbit);
            output << "poll_ms,scene_cpu_ms,overlay_and_capture_ms,swap_ms,limiter_ms\n";
            for (size_t i = traceFrames - std::min(traceFrames, trace.size()); i < traceFrames; ++i) {
                const auto &sample = trace[i % trace.size()];
                for (size_t c = 0; c < sample.size(); ++c)
                    output << (c ? "," : "") << 1000.0 * sample[c];
                output << '\n';
            }
            std::printf("trace=%s\n", path.string().c_str());
        }
        auto s = telemetry.summarize();
        std::printf("frames=%d mean_ms=%.3f p99_ms=%.3f low_1pct_fps=%.2f scene_gpu_ms=%.4f gpu_p99_ms=%.4f "
                    "draws=%d triangles=%d gl_errors=%d\n",
                    s.frames, s.meanMs, s.p99Ms, s.lowFps, s.gpuMs, s.gpuP99Ms, s.draws, s.triangles,
                    errors.load());
    } catch (const std::exception &e) {
        std::fprintf(stderr, "%s\n", e.what());
        status = 1;
    }
    glfwDestroyWindow(w);
    glfwTerminate();
    return errors ? 1 : status;
}
