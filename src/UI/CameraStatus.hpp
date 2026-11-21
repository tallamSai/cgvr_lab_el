#pragma once
#include <filesystem>
namespace rs {
class CameraStatus {
  public:
    explicit CameraStatus(const std::filesystem::path &root);
    ~CameraStatus();
    CameraStatus(const CameraStatus &) = delete;
    CameraStatus &operator=(const CameraStatus &) = delete;
    void draw(int width, int height, bool captured, bool flying) const;

  private:
    unsigned program{}, texture{}, vao{};
};
} // namespace rs
