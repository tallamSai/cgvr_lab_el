#pragma once
#include <array>
namespace rs {
enum class ViewMode { Normal, Wire, Thermal, Xray, Depth };
inline constexpr std::array<const char *, 5> modeNames{"normal", "wire", "thermal", "xray", "depth"};
struct ModeVisibility {
    bool xrayReveal=false;
    float temperature = 18.f;
    bool xrayHidden = false, xrayTransparent = false, wireOnly = false, depthOnly = false;
    std::array<bool, 5> interactable{};
    bool visible(ViewMode mode) const {
        return (!wireOnly || mode == ViewMode::Wire) && (!depthOnly || mode == ViewMode::Depth) &&
               (!xrayHidden || mode == ViewMode::Xray);
    }
    bool canInteract(ViewMode mode) const { return visible(mode) && interactable[static_cast<int>(mode)]; }
    bool plain() const {
        return !xrayReveal && temperature == 18.f && !xrayHidden && !xrayTransparent && !wireOnly && !depthOnly &&
               interactable == std::array<bool, 5>{};
    }
};
}
