#pragma once
#include "Scene/Scene.hpp"
#include <map>
namespace rs {
class Import {
  public:
    void append(Scene &scene, const fs::path &model, const glm::mat4 &placement, const std::string &name);

  private:
    std::map<std::string, int> imageCache;
};
} // namespace rs
