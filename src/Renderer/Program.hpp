#pragma once
#include <filesystem>
namespace rs {
unsigned loadProgram(const std::filesystem::path &vertex, const std::filesystem::path &fragment);
}
