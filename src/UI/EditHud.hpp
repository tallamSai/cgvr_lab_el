#pragma once
#include <filesystem>
#include <glm/glm.hpp>
namespace rs {
class GeometryLab;
struct PlayOptions;
class EditHud {
    mutable int lastWidth = 0, lastHeight = 0, lastCount = 0;
    mutable char previous[220]{};
    unsigned vao{}, program{}, atlas{}, buffer{};

  public:
    explicit EditHud(const std::filesystem::path &root);
    ~EditHud();
    void draw(int width, int height, const GeometryLab &lab, bool captured, bool holding, const glm::mat4 &vp,
              glm::vec3 eye, const PlayOptions &play) const;
};
} // namespace rs
