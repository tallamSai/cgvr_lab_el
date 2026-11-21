#pragma once
#include <filesystem>
#include <array>
#include <glm/glm.hpp>
#include <vector>
namespace rs {
inline constexpr const char *presets[] = {"Low", "Medium", "High", "Ultra"};
inline constexpr const char *passes[] = {"shadow", "light_culling", "opaque", "resolve", "tonemap"};
class Bench {
    std::vector<double> times;
    double start = -1, previous = 0;

  public:
    explicit Bench(bool enabled) {
        if (enabled)
            times.reserve(500000);
    }
    glm::mat4 view(double now, glm::vec3 &eye);
    bool complete(double now);
    void write(const std::filesystem::path &, int preset, const std::array<double, 5> &gpu,double shadowMs) const;
};
} // namespace rs
