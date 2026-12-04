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
    int scenery=0;
    glm::vec4 base{1};
    glm::vec3 emission{0};
    float metallic = 1, roughness = 1, normalScale = 1, occlusionStrength = 1, cutoff = 0.5f;
    std::array<Binding, Channels> maps{};
    std::string alpha = "OPAQUE";
    bool doubleSided = false;
};
struct Node {
    float reveal=1;
    bool pressable = false, enabled=true, outline=false;
    int lod=-1,viewerGroup=-1;
    glm::vec3 lodOrigin{};
    float lodRadius=1,drawDistance=0;
    ModeVisibility modes;
    bool staticBatch = false;
    std::string name;
    int parent = -1;
    glm::mat4 local{1}, world{1};
    std::vector<size_t> meshes;
};
struct SocketSpec {std::string name,shape;glm::vec3 position{},dimensions{},tolerance{.002f};ModeVisibility modes{};bool acceptAny=false;int prerequisite=-1,output=-1;bool requireUse=false;};
enum class EditTool { None, Resize, StretchAxis, Morph };
struct EditableSpec { std::string name, socket; glm::vec3 position{}, size{};float density=160.f;ModeVisibility modes; EditTool tool=EditTool::None;int axis=0; };
struct PropJoint {int signal=-1;glm::vec3 pivot{},axis{0,1,0};float angle=0,phase=0;glm::vec3 slide{};
    float eased()const{return phase*phase*(3-2*phase);}};
struct PropNode {size_t node;glm::mat4 rest;int joint=-1,signal=-1;bool when=true;int hide=-1,mount=-1;float appliedPhase=0;};
enum class UseVerb { Use, Open, Press, Take, Insert };
struct PropControl {glm::vec3 point;ModeVisibility modes;int signal=-1,order=0,joint=-1,sequence=-1;
    UseVerb verb=UseVerb::Press;
    int hideAfter=-1,needs=-1,grant=-1,consume=-1,hint=-1;
    bool latched=false;
    int showWhen=-1;
    std::string hintText,event,subject;};
struct PropRig {
    std::vector<std::string> names;
    std::vector<unsigned char> signals;
    std::vector<PropJoint> joints;
    std::vector<PropNode> nodes;
    std::vector<PropControl> controls;
    struct Mount {size_t root;glm::mat4 rest;glm::vec3 offset;int signal;bool mounted=false;};
    std::vector<Mount> mounts;
    struct Sequence {int output,length,next=1,fault=-1;float flash=0;};
    std::vector<Sequence> sequences;
    int slot(const std::string &name){
        if(name.empty())return -1;
        for(size_t i=0;i<names.size();++i)if(names[i]==name)return int(i);
        names.push_back(name);signals.push_back(0);return int(names.size()-1);
    }
};
struct StaticCollider {int joint=-1,hide=-1,mount=-1;glm::vec3 mountOffset{};std::string name;glm::vec3 center{},size{};std::vector<glm::vec3> hull;int useControl=-1;};
struct Traversal {
    struct Platform {glm::vec3 low{},high{},spawn{};};
    std::vector<Platform> platforms;
    float fallY=-4;
    glm::vec3 centre{};glm::vec2 radii{1};int power=-1;std::string enterEvent;
    size_t safePlatform=0;
    void recordLanding(glm::vec3 feet){
        for(size_t i=0;i<platforms.size();++i){
            auto &area=platforms[i];
            if(glm::all(glm::greaterThanEqual(feet,area.low)) && glm::all(glm::lessThanEqual(feet,area.high)))safePlatform=i;
        }
    }
    bool crossed(glm::vec3 previous,glm::vec3 current)const{
        if(previous.z<=centre.z || current.z>centre.z)return false;
        float t=(previous.z-centre.z)/(previous.z-current.z);
        auto xy=(glm::vec2(glm::mix(previous,current,t))-glm::vec2(centre))/radii;
        return glm::dot(xy,xy)<1.f;
    }
};
struct Scene {
    Traversal traversal;
    struct ViewItem {std::string id;};
    std::vector<ViewItem> viewItems;
    PropRig props;
    std::vector<StaticCollider> colliders;
    std::vector<SocketSpec> sockets;
    std::vector<EditableSpec> editables;
    Lighting lighting;
    std::vector<Mesh> meshes;
    std::vector<Node> nodes;
    std::vector<Material> materials;
    std::vector<Image> images;
    glm::vec3 worldMin{-12,-4,-11},worldMax{12,8,14};
    float cameraPitch=0;
    glm::vec3 camera{0, 1.65f, 4};
};
} // namespace rs
