#pragma once
#include "Scene/Scene.hpp"
namespace rs {
fs::path resourceRoot();
Scene loadLevel(const fs::path &assets, const fs::path &level);
} // namespace rs
