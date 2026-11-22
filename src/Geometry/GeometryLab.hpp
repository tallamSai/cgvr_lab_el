#pragma once
#include "Geometry/MorphMesh.hpp"
namespace rs {
class Controls; class Preview;
struct Editable {
    EditableSpec spec;
    MorphMesh shape;
    size_t mesh, node, socket=0; bool moved=false;
};
class GeometryLab {
public:
    void load(Scene &scene);
    void controls(Controls &input, glm::vec3 eye, glm::vec3 dir, bool interactive);
    void update(Preview &preview,float dt);
    bool editing() const {return selected>=0;}
    void hud(char *text,size_t length) const;
private:
    struct Socket {SocketSpec spec;Shape shape;size_t mesh;bool matched=false;};
    std::vector<Socket> sockets;
    std::vector<Editable> objects;
    bool checkMatches=true;
    int selected=-1,axis=0;
    bool brush=false;
    float sigma=.14f;
};
}
