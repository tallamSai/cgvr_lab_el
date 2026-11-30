#pragma once
#include <array>
#include <glm/glm.hpp>
#include <string>
namespace rs {
// std430 layout shared by the compute and fragment stages. Type 0/1/2 = point/spot/directional.
struct alignas(16) Light {
    glm::vec4 positionRange{}, colorIntensity{}, directionType{}, cone{};
};
struct RoomLook {
    glm::vec3 grade{1},emission{1},surface{1},bloom{1};
    float exposure=0,fog=1,grain=1,vignette=1,shimmer=0;
    int window=0,emitters=0;
    struct Emitter {glm::vec3 center{},extent{},tint{};int kind=0,count=0;};
    std::array<Emitter,8> sources{};
};
struct Lighting {
    RoomLook look;
    glm::vec3 aperture{};glm::vec2 apertureRadii{1};int apertureLight=-1;
    std::array<Light, 64> lights{};
    glm::vec4 pane{}, glass{};
    std::array<int,3> auxiliarySpots{{-1,-1,-1}};
    int auxiliaryCount=0;
    int count = 0, spot = -1, point = -1;
    glm::vec3 boxMin{-6, 0, -6}, boxMax{6, 3.5, 7}, probe{0, 1.7, 0};
    std::string environment = "environments/workshop/workshop_1k.hdr";
};
} // namespace rs
