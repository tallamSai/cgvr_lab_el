#include "Renderer/Governor.hpp"
#include "Core/Bench.hpp"
#include <cstdio>
#include <fstream>
#include <nlohmann/json.hpp>
#include <windows.h>
namespace rs {
using Json = nlohmann::json;
static Json readSettings(const std::filesystem::path &path) {
  if (!std::filesystem::exists(path))
    return Json::object();
  return Json::parse(std::ifstream(path));
}
void Governor::load(const std::filesystem::path &path, RenderSettings &s) {
  if (!s.governor)
    return;
  try {
    auto root = readSettings(path);
    if (root.contains(boiler?"governorBoiler":"governor")) {
      const auto &profiles = root.at(boiler?"governorBoiler":"governor");
      for (int i = 0; i < 4; ++i) {
        if (!profiles.contains(presets[i]))
          continue;
        const auto &v = profiles.at(presets[i]);
        if (!v.is_object() || !v.contains("tier") ||
            !v.at("tier").is_number_integer() || !v.contains("render_scale") ||
            !v.at("render_scale").is_number())
          continue;
        auto t = v.at("tier").get<double>();
        if (t >= 0 && t <= msaaTier &&
            std::abs(v.at("render_scale").get<double>() - scaleFor(int(t))) <
                .001)
          stable[i] = int(t);
      }
    }
  } catch (const std::exception &e) {
    std::fprintf(stderr, "Governor settings: %s\n", e.what());
  }
  saved = stable;
  select(s);
  if (s.tier == msaaTier)
    loadMsaaLimit = s.preset == 3 ? 2 : 1;
}
void Governor::save(const std::filesystem::path &path) const {
  if (saved == stable)
    return;
  auto temp = path;
  temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
  try {
    auto root = readSettings(path);
    for (int i = 0; i < 4; ++i)
      if (stable[i] != saved[i]) {
        auto &p = root[boiler?"governorBoiler":"governor"][presets[i]];
        p["tier"] = stable[i];
        p["render_scale"] = scaleFor(stable[i]);
      }
    std::ofstream out(temp);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out << root.dump(2) << '\n';
    out.close();
    if (!MoveFileExW(temp.c_str(), path.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
      throw std::runtime_error("Cannot replace settings.json");
  } catch (const std::exception &e) {
    std::error_code ec;
    std::filesystem::remove(temp, ec);
    std::fprintf(stderr, "Governor settings: %s\n", e.what());
  }
}
} // namespace rs
