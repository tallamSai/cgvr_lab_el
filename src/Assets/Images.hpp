#pragma once
#include "Scene/Scene.hpp"
namespace rs {
Image decodeImage(const unsigned char *bytes, size_t length, bool srgb, const std::string &name);
Image readImage(const fs::path &source, bool srgb, bool normal);
} // namespace rs
