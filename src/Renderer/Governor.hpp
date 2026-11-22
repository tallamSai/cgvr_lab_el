#pragma once
#include "Renderer/Settings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
namespace rs {
class Governor {
    std::array<double, 60> history{};
    unsigned count = 0, cursor = 0;
    double headroomSince = -1, nextDown = 0;

  public:
    void update(RenderSettings &s, double now, double gpu, bool fresh) {
        if (!s.governor) {
            s.tier = 0;
            s.renderScale = 1;
            count = cursor = 0;
            headroomSince = -1;
            return;
        }
        if (!fresh || gpu <= 0)
            return;
        history[cursor++ % 60] = gpu;
        count = std::min(60u, count + 1);
        if (count < 60)
            return;
        auto sorted = history;
        std::nth_element(sorted.begin(), sorted.begin() + 56, sorted.end());
        double p95 = sorted[56];
        if (p95 > s.budgetMs * (s.thermalSlow ? .91 : 1.) && now >= nextDown && s.tier < 10) {
            ++s.tier;
            nextDown = now + .75;
            headroomSince = -1;
            count = 0;
        } else if (p95 < s.budgetMs * .8 && s.tier > 0) {
            if (headroomSince < 0)
                headroomSince = now;
            if (now - headroomSince >= 3.) {
                --s.tier;
                headroomSince = -1;
                count = 0;
                nextDown = now + 1.;
            }
        } else
            headroomSince = -1;
        s.renderScale = std::max(.67f, 1.f - .05f * std::min(7, s.tier));
    }
};
} // namespace rs
