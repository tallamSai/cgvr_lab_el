#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <windows.h>
namespace rs {
struct PlayOptions {
    float sensitivity = 1.f, fov = 80.f;
    bool invert = false, automatic = true, hints = true, paused = false, recapture = false;
    int cap = 90, seen = 0, row = 0, hint = -1;
    double hintEnd = 0;
    float roomFade=0;
    bool hud=true;
    const char *toast=nullptr;
    double toastEnd=0;
    int viewMode=0;
    static float hudScale(int width,int height){return std::clamp(std::min(width/1280.f,height/720.f),.65f,2.5f);}

    static constexpr int caps[] = {0, 60, 90, 120, 144};
    static constexpr const char *labels[] = {"Continue",           "Sensitivity",  "Invert Y",
                                             "Field of view",    "Auto quality", "Frame cap",
                                             "First time hints", "Quit","Restart room","New game"};
    void adjust(int direction) {
        switch (row) {
        case 1:
            sensitivity = std::clamp(sensitivity + direction * .1f, .1f, 3.f);
            break;
        case 2:
            invert = !invert;
            break;
        case 3:
            fov = std::clamp(fov + direction, 70.f, 100.f);
            break;
        case 4:
            automatic = !automatic;
            break;
        case 5: {
            constexpr int menuCaps[] = {0, 60, 90, 120};
            int i = 0;
            while (i < 3 && cap != menuCaps[i])
                ++i;
            cap = menuCaps[(i + direction + 4) % 4];
            break;
        }
        case 6:
            hints = !hints;
            break;
        }
    }
    void offer(int mechanic, double now) {
        if (hints && !(seen & (1 << mechanic)) && now >= hintEnd) {
            seen |= 1 << mechanic;
            hint = mechanic;
            hintEnd = now + 3.;
        }
    }
    void load(const std::filesystem::path &path) {
        if (!std::filesystem::exists(path))
            return;
        try {
            auto root = nlohmann::json::parse(std::ifstream(path));
            if (!root.contains("play"))
                return;
            const auto &j = root.at("play");
            sensitivity = std::clamp(j.value("sensitivity", 1.f), .1f, 3.f);
            invert = j.value("invertY", false);
            fov = std::clamp(j.value("fov", 80.f), 70.f, 100.f);
            automatic = j.value("autoQuality", true);
            hud=j.value("hud",true);
            hints = j.value("hints", true);
            seen = j.value("seenHints", 0) & 7;
            int c = j.value("cap", cap);
            if (std::find(std::begin(caps), std::end(caps), c) != std::end(caps))
                cap = c;
        } catch (const std::exception &e) {
            std::fprintf(stderr, "Play settings: %s\n", e.what());
        }
    }
    void save(const std::filesystem::path &path) const {
        auto temp = path;
        temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        try {
            auto j = std::filesystem::exists(path) ? nlohmann::json::parse(std::ifstream(path))
                                                   : nlohmann::json::object();
            j["play"] = {{"sensitivity", sensitivity}, {"invertY", invert}, {"fov", fov},
                         {"autoQuality", automatic},   {"cap", cap},        {"hints", hints},
                         {"hud",hud},{"seenHints", seen}};
            std::ofstream out(temp);
            out.exceptions(std::ios::badbit | std::ios::failbit);
            out << j.dump(2) << '\n';
            out.close();
            if (!MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                throw std::runtime_error("Cannot replace settings");
        } catch (const std::exception &e) {
            std::error_code ec;
            std::filesystem::remove(temp, ec);
            std::fprintf(stderr, "Play settings: %s\n", e.what());
        }
    }
};
} // namespace rs
