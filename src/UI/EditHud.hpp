#pragma once
#include <filesystem>
namespace rs {
class GeometryLab;
class EditHud {
    mutable int lastWidth = 0, lastHeight = 0, lastCount = 0;
    mutable char previous[220]{};
    unsigned vao{}, program{}, atlas{}, buffer{};

  public:
    explicit EditHud(const std::filesystem::path &root);
    ~EditHud();
    void draw(int width, int height, const GeometryLab &lab) const;
};
} // namespace rs
