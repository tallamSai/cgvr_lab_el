#pragma once
#include "Scene/ModeVisibility.hpp"
#include "Scene/Lighting.hpp"
#include <glm/glm.hpp>
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>
namespace rs {
namespace fs = std::filesystem;
struct Vertex {
    glm::vec3 position{}, normal{0, 1, 0};
    glm::vec4 tangent{1, 0, 0, 1};
    glm::vec2 uv[2]{};
};
struct Mesh {
    bool deformable=false;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    size_t material{};
};
enum class Pixels { Rgba, BC5, BC7 };
struct Mip {
    size_t offset{}, size{};
};
struct Image {
    std::string name;
    int width{}, height{};
    bool srgb{};
    Pixels format = Pixels::Rgba;
    std::vector<unsigned char> bytes;
    std::vector<Mip> levels;
};
enum Channel { Base, Normal, MetalRough, Occlusion, Emission, Channels };
struct Binding {
    int image = -1, uv = 0, wrapS = 10497, wrapT = 10497, minFilter = 9987, magFilter = 9729;
};
struct Material {
    glm::vec4 base{1};
    glm::vec3 emission{0};
    float metallic = 1, roughness = 1, normalScale = 1, occlusionStrength = 1, cutoff = 0.5f;
    std::array<Binding, Channels> maps{};
    std::string alpha = "OPAQUE";
    bool doubleSided = false;
};
struct Node {
    ModeVisibility modes;
    bool staticBatch = false;
    std::string name;
    int parent = -1;
    glm::mat4 local{1}, world{1};
    std::vector<size_t> meshes;
};
struct SocketSpec {std::string name,shape;glm::vec3 position{},dimensions{},tolerance{.002f};float blend=-1;};
struct EditableSpec { std::string name, socket; glm::vec3 position{}, size{};float density=160.f;ModeVisibility modes;float blend=0; };
struct StaticCollider {std::string name;glm::vec3 center{},size{};std::vector<glm::vec3> hull;};
struct Scene {
    std::vector<StaticCollider> colliders;
    std::vector<SocketSpec> sockets;
    std::vector<EditableSpec> editables;
    Lighting lighting;
    std::vector<Mesh> meshes;
    std::vector<Node> nodes;
    std::vector<Material> materials;
    std::vector<Image> images;
    glm::vec3 camera{0, 1.65f, 4};
};
} // namespace rs
