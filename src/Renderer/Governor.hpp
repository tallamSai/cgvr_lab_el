#pragma once
#include "Renderer/Settings.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
namespace rs {
class Governor {
  std::array<double, 60> history{};
  unsigned count = 0, cursor = 0;
  int localTier=0;
  int environment=0;
  int activePreset = -1, loadMsaaLimit = 4;
  std::array<int, 4> stable{-1, -1, -1, -1}, saved = stable;
  double headroomSince = -1, unchangedSince = -1;
  void resetWindow() {
    count = cursor = 0;
    headroomSince = unchangedSince = -1;
  }
  void changeTier(RenderSettings &s, int tier) {
    s.tier=localTier=tier;
    s.renderScale = scaleFor(tier);
    resetWindow();
  }

public:
  static constexpr int fogTier = 8, ssrTier = 9, aoTier = 10, msaaTier = 11;
  void setEnvironment(int style){environment=style;}
  bool effectsFirst()const{return environment==2 || environment==3;}
  const char *profileName()const{return environment==3?"governorVoid":environment==2?"governorBoiler":"governor";}
  float scaleFor(int tier)const {
    if(effectsFirst())return 1.f-.4f*std::clamp((tier-4)/7.f,0.f,1.f);
    return (100 - 5 * std::min(tier, 8)) * .01f;
  }
  void load(const std::filesystem::path &, RenderSettings &);
  void save(const std::filesystem::path &) const;
  int sceneSamples(const RenderSettings &s) const {
    constexpr int samples[] = {1, 2, 2, 4};
    return s.msaa ? std::min(samples[s.preset], loadMsaaLimit) : 1;
  }
  void select(RenderSettings &s) {
    if (!s.governor) {
      if (activePreset >= 0)
        changeTier(s, 0);
      s.tier=0;s.renderScale=1;activePreset = -1;
      return;
    }
    if (activePreset != s.preset) {
      activePreset = s.preset;
      changeTier(s, std::max(0, stable[s.preset]));
    }else {s.tier=localTier;s.renderScale=scaleFor(localTier);}
  }
  void observe(RenderSettings &s, double now, double gpu) {
    if (!std::isfinite(gpu) || gpu <= 0)
      return;
    if (unchangedSince < 0)
      unchangedSince = now;
    history[cursor] = gpu;
    cursor = (cursor + 1) % history.size();
    count = std::min<unsigned>(count + 1, history.size());
    const double limit = s.budgetMs * (s.thermalSlow ? .91 : 1.);
    if (count >= 8 && s.tier < msaaTier) {
      int overloaded = 0;
      for (unsigned i = 1; i <= 8; ++i)
        overloaded += history[(cursor + history.size() - i) % history.size()] >
                      limit * 1.15;
      if (overloaded >= 6) {
        changeTier(s, s.tier + 1);
        return;
      }
    }
    if (count < history.size())
      return;
    auto sorted = history;
    std::nth_element(sorted.begin(), sorted.begin() + 56, sorted.end());
    double p95 = sorted[56];
    if (p95 > limit && s.tier < msaaTier) {
      changeTier(s, s.tier + 1);
      return;
    }
    if (p95 < s.budgetMs * .8 && s.tier > 0) {
      if (headroomSince < 0)
        headroomSince = now;
      if (now - headroomSince >= 3.)
        changeTier(s, s.tier - 1);
      return;
    }
    headroomSince = -1;
    // A saturated final tier also qualifies: it requests cheaper MSAA at the
    // next load.
    if (now - unchangedSince >= 2.)
      stable[s.preset] = s.tier;
  }
};
} // namespace rs
