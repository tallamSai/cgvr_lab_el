#pragma once
#include <filesystem>
namespace rs {
unsigned loadCompute(const std::filesystem::path &file);
unsigned loadProgram(const std::filesystem::path &vertex, const std::filesystem::path &fragment,
                     const std::filesystem::path &geometry = {});
}
