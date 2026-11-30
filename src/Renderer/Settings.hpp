#pragma once
#include "Scene/ModeVisibility.hpp"
#include <array>
namespace rs {
struct RenderSettings {
    double physicsMs=0,interactionMs=0;unsigned activeBodies=0,contacts=0;
    bool colliders=false,headBob=false;
    bool steam=true,shimmer=true,furnace=true,wetFloor=true;
    bool governor=true, thermalSlow=false;
    float fov = 62.f;
    int tier=0;float renderScale=1.f, budgetMs=1000.f/90.f;

    ViewMode mode = ViewMode::Normal;
    float dissolve = 0.f;
    float wireWidth = 1.15f;
    int preset = 2, shadowView = 0;
    bool vignette = true, grain = true, aberration = true, grading = true;
    float vignetteAmount = .15f, grainAmount = .003f, aberrationPixels = .65f, gradeAmount = .6f;
    bool glass = true;
    bool ssr = true;
    bool fog = true;
    bool bloom = true, autoExposure = true;
    bool gtao = true, contact = true;
    float exposure = 0;
    bool msaa = true, tonemap = true, pbr = true, culling = true, lighting = true, shadows = true, ibl = true,
         probe = true;
    std::array<double, 13> gpu{};
};
} // namespace rs
