#pragma once
#include <filesystem>
#include <glad/gl.h>
namespace rs {
inline constexpr int probeSize = 128, specLevels = 8;
GLuint colorCube(int size, int levels);
class Environment {
    GLuint program{}, diffuse{}, spec{}, lut{}, local{};

  public:
    explicit Environment(const std::filesystem::path &shaders);
    ~Environment();
    void load(const std::filesystem::path &hdr, const std::filesystem::path &cache, bool cacheOnly = false);
    void filterRoom(GLuint source);
    void bind(bool useRoom) const;

  private:
    void bake(int mode, GLuint target);
};
} // namespace rs
