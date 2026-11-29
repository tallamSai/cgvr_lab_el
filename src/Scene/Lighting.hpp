#pragma once
#include <array>
#include <glm/glm.hpp>
#include <string>
namespace rs {
// std430 layout shared by the compute and fragment stages. Type 0/1/2 = point/spot/directional.
struct alignas(16) Light {
    glm::vec4 positionRange{}, colorIntensity{}, directionType{}, cone{};
};
struct Lighting {
    std::array<Light, 64> lights{};
    glm::vec4 pane{}, glass{};
    std::array<int,3> auxiliarySpots{{-1,-1,-1}};
    int auxiliaryCount=0;
    int count = 0, spot = -1, point = -1;
    glm::vec3 boxMin{-6, 0, -6}, boxMax{6, 3.5, 7}, probe{0, 1.7, 0};
    std::string environment = "environments/workshop/workshop_1k.hdr";
};
} // namespace rs
