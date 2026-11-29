#include "UI/Telemetry.hpp"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <numeric>
#ifdef RS_DEBUG
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#endif
namespace rs {
Telemetry::Telemetry(GLFWwindow *window) : window(window) {
    glGenQueries(static_cast<int>(queries.size()), queries.data());
#ifdef RS_DEBUG
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 450 core");
#else
    (void)window;
#endif
}
Telemetry::~Telemetry() {
#ifdef RS_DEBUG
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
#endif
    glDeleteQueries(static_cast<int>(queries.size()), queries.data());
}
void Telemetry::sample(double seconds) {
    if (seconds <= 0)
        return;
    sampling = true;
    times[head] = static_cast<float>(seconds * 1000);
    head = (head + 1) % capacity;
    count = std::min(capacity, count + 1);
}
Stats Telemetry::summarize() const {
    Stats s{};
    s.frames = count;
    s.gpuMs = gpuMs;
    s.draws = draws;
    s.triangles = triangles;
    if (gpuCount) {
        auto sortedGpu = gpuTimes;
        int p = static_cast<int>(std::ceil(gpuCount * 0.99)) - 1;
        std::nth_element(sortedGpu.data(), sortedGpu.data() + p, sortedGpu.data() + gpuCount);
        s.gpuP99Ms = sortedGpu[p];
    }
    if (!count)
        return s;
    auto sorted = times;
    const int tail = (count + 99) / 100;
    const int p99 = static_cast<int>(std::ceil(count * 0.99)) - 1;
    // Partition once. The worst ceil(N/100) frames occupy the tail in arbitrary order.
    // Using contiguous pointers also keeps Debug iterator checks out of the profiler.
    auto values = sorted.data();
    std::nth_element(values, values + p99, values + count);
    s.meanMs = std::accumulate(values, values + count, 0.0f) / count;
    s.p99Ms = values[p99];
    s.lowFps = 1000.0f * tail / std::accumulate(values + count - tail, values + count, 0.0f);
    return s;
}
void Telemetry::beginScene() {
    draws = triangles = 0;
    if (pending[slot]) {
        GLint ready = 0;
        glGetQueryObjectiv(queries[2 * slot + 1], GL_QUERY_RESULT_AVAILABLE, &ready);
        if (!ready)
            return;
        GLuint64 a, b;
        glGetQueryObjectui64v(queries[2 * slot], GL_QUERY_RESULT, &a);
        glGetQueryObjectui64v(queries[2 * slot + 1], GL_QUERY_RESULT, &b);
        gpuMs = static_cast<float>(static_cast<double>(b - a) * 1e-6);
        if (sampling) {
            gpuTimes[gpuHead] = gpuMs;
            gpuHead = (gpuHead + 1) % capacity;
            gpuCount = std::min(capacity, gpuCount + 1);
        }
        pending[slot] = false;
    }
    recording = true;
    glQueryCounter(queries[2 * slot], GL_TIMESTAMP);
}
void Telemetry::endScene() {
    if (recording) {
        glQueryCounter(queries[2 * slot + 1], GL_TIMESTAMP);
        pending[slot] = true;
        recording = false;
    }
    slot = (slot + 1) % pending.size();
}
bool Telemetry::wantsKeyboard() const {
#ifdef RS_DEBUG
    return uiInteractive && ImGui::GetIO().WantCaptureKeyboard;
#else
    return false;
#endif
}
bool Telemetry::wantsMouse() const {
#ifdef RS_DEBUG
    return uiInteractive && ImGui::GetIO().WantCaptureMouse;
#else
    return false;
#endif
}
void Telemetry::overlay(bool interactive) {
#ifdef RS_DEBUG
    if (uiInteractive != interactive) {
        auto &io = ImGui::GetIO();
        io.ClearEventsQueue();
        io.ClearInputKeys();
        io.SetAppAcceptingEvents(interactive);
        if (interactive) {
            io.ConfigFlags &= ~(ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange);
            io.AddFocusEvent(glfwGetWindowAttrib(window, GLFW_FOCUSED) != 0);
        } else {
            io.ConfigFlags |= ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange;
        }
        uiInteractive = interactive;
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    ImGui::SetNextWindowBgAlpha(0.9f);
    ImGui::SetNextWindowSize(ImVec2(345, 0), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Reality Shift | Foundation", nullptr,
                     ImGuiWindowFlags_AlwaysAutoResize | (interactive ? 0 : ImGuiWindowFlags_NoInputs))) {
        static Stats s{};
        static double next = 0;
        if (ImGui::GetTime() >= next) {
            s = summarize();
            next = ImGui::GetTime() + 0.25;
        }
        ImGui::TextUnformatted(reinterpret_cast<const char *>(glGetString(GL_RENDERER)));
        ImGui::Text("Frame %.2f ms   P99 %.2f ms", s.meanMs, s.p99Ms);
        ImGui::Text("1%% low %.1f FPS   GPU P99 %.3f ms", s.lowFps, s.gpuP99Ms);
        ImGui::PlotLines("##frame", times.data(), count, count == capacity ? head : 0, "frame time (ms)", 0,
                         33.3f, ImVec2(310, 55));
        ImGui::Text("%d scene draws   %d triangles", draws, triangles);
        ImGui::Checkbox("Asset preview pass", &preview);
        ImGui::Combo("Inspect", &channel,
                     "Shaded\0Base colour\0World normal\0AO / rough / metal\0Emissive\0");
        ImGui::Checkbox("VSync", &vsync);
        ImGui::SliderInt("Frame cap", &cap, 0, 240, "%d FPS");
        if (ImGui::CollapsingHeader("Renderer")) {
            ImGui::Combo("Preset", &settings.preset, "Low\0Medium\0High\0Ultra\0");
            ImGui::Text("Interaction %.3f ms",settings.interactionMs);
            ImGui::Text("Physics %.3f ms   Active %u   Contacts %u",settings.physicsMs,settings.activeBodies,settings.contacts);
            ImGui::Checkbox("Walking head bob",&settings.headBob);
            ImGui::Checkbox("Static collider outlines",&settings.colliders);
            ImGui::Checkbox("Adaptive quality",&settings.governor);
            ImGui::SliderFloat("GPU budget (ms)",&settings.budgetMs,6.94f,16.67f);
            ImGui::Text("Tier %d  Render scale %.0f%%",settings.tier,100.f*settings.renderScale);
            ImGui::SliderFloat("Exposure EV", &settings.exposure, -5.f, 5.f);
            ImGui::Checkbox("Vignette", &settings.vignette);
            ImGui::SliderFloat("Edge falloff", &settings.vignetteAmount, 0, .35f);
            ImGui::Checkbox("Film grain", &settings.grain);
            ImGui::SliderFloat("Grain amplitude", &settings.grainAmount, 0, .012f, "%.004f");
            ImGui::Checkbox("Chromatic aberration", &settings.aberration);
            ImGui::SliderFloat("Fringe pixels", &settings.aberrationPixels, 0, 1.5f);
            ImGui::Checkbox("Grading LUT", &settings.grading);
            ImGui::SliderFloat("Grade strength", &settings.gradeAmount, 0, 1);
            ImGui::Checkbox("Refractive glass", &settings.glass);
            ImGui::BeginDisabled(settings.preset == 0);
            ImGui::Checkbox("Floor SSR", &settings.ssr);
            ImGui::EndDisabled();
            ImGui::BeginDisabled(settings.preset < 2);
            ImGui::Checkbox("Volumetric fog", &settings.fog);
            ImGui::EndDisabled();
            ImGui::Checkbox("Bloom", &settings.bloom);
            ImGui::Checkbox("Auto exposure", &settings.autoExposure);
            ImGui::Checkbox("GTAO", &settings.gtao);
            ImGui::Checkbox("Contact shadows", &settings.contact);
            ImGui::Checkbox("MSAA", &settings.msaa);
            ImGui::Checkbox("ACES", &settings.tonemap);
            ImGui::Checkbox("PBR", &settings.pbr);
            ImGui::Checkbox("Direct lights", &settings.lighting);
            ImGui::Checkbox("Tile culling", &settings.culling);
            ImGui::Checkbox("Shadows", &settings.shadows);
            ImGui::Checkbox("Environment lighting", &settings.ibl);
            ImGui::Checkbox("Room reflections", &settings.probe);
            ImGui::Combo("Shadow view", &settings.shadowView, "Scene\0Spot depth\0Point radial depth\0");
            const char *names[] = {"shadow",      "light_culling", "opaque",        "resolve",
                                   "ssr",         "gtao",          "contact",       "ao_denoise_composite",
                                   "glass",       "volumetrics",   "auto_exposure", "bloom",
                                   "tonemap_lens"};
            for (int i = 0; i < 13; ++i)
                ImGui::Text("%s %.3f ms", names[i], settings.gpu[i]);
        }
        ImGui::TextUnformatted(interactive ? "Tab to capture mouse" : "Tab for controls | F11 fullscreen");
    }
    ImGui::End();
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
#else
    (void)interactive;
#endif
}
} // namespace rs
