#include "Levels/Level.hpp"
#include "Assets/Import.hpp"
#include <nlohmann/json.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <windows.h>
#include <fstream>
#include <stdexcept>
namespace rs {
fs::path resourceRoot() {
    std::wstring executable(32768, L'\0');
    auto len = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (!len || len == executable.size())
        throw std::runtime_error("Cannot resolve executable path");
    executable.resize(len);
    for (auto p = fs::path(executable).parent_path();; p = p.parent_path()) {
        if (fs::is_directory(p / "shaders") && fs::is_directory(p / "assets"))
            return p;
        if (p == p.root_path())
            break;
    }
    throw std::runtime_error("Place assets and shaders beside the executable or in its project tree");
}
Scene loadLevel(const fs::path &assets, const fs::path &level) {
    std::ifstream input(level);
    if (!input)
        throw std::runtime_error("Cannot open level: " + level.string());
    nlohmann::json j;
    input >> j;
    Scene scene;
    Import loader;
    auto v = [](const nlohmann::json &a) {
        auto f = a.get<std::array<float, 3>>();
        return glm::vec3(f[0], f[1], f[2]);
    };
    scene.camera = v(j.at("camera"));
    for (const auto &item : j.at("models")) {
        glm::mat4 m = glm::translate(glm::mat4(1), v(item.at("position")));
        if (item.contains("rotation")) {
            auto r = glm::radians(v(item["rotation"]));
            m = glm::rotate(m, r.z, {0, 0, 1});
            m = glm::rotate(m, r.y, {0, 1, 0});
            m = glm::rotate(m, r.x, {1, 0, 0});
        }
        if (item.contains("scale"))
            m = glm::scale(m, v(item.at("scale")));
        loader.append(scene, assets / fs::u8path(item.at("file").get<std::string>()), m, item.at("name"));
    }
    return scene;
}
} // namespace rs
