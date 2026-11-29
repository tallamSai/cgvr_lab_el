#include <atomic>
#pragma once
#include <filesystem>
struct GLFWwindow;
namespace rs {
bool runRoomTour(const std::filesystem::path &root,GLFWwindow *window,const std::atomic_int &errors);
void runPropViewer(const std::filesystem::path &root, GLFWwindow *window, bool sheets);
}
