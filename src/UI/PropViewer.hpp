#pragma once
#include <filesystem>
struct GLFWwindow;
namespace rs {
void runPropViewer(const std::filesystem::path &root, GLFWwindow *window, bool sheets);
}
