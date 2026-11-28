#pragma once
#include "Scene/Scene.hpp"
namespace rs {
fs::path resourceRoot();
Scene loadPropStudio(const fs::path &assets);
Scene loadLevel(const fs::path &assets, const fs::path &level,bool developer=false);
} // namespace rs
