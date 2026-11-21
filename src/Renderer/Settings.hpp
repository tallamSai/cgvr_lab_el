#pragma once
#include <array>
namespace rs {
struct RenderSettings {
    int preset = 2, shadowView = 0;
    bool bloom=true,autoExposure=true;
    bool gtao=true,contact=true;
    float exposure = 0;
    bool msaa = true, tonemap = true, pbr = true, culling = true, lighting = true, shadows = true, ibl = true,
         probe = true;
    std::array<double, 5> gpu{};
};
} // namespace rs
