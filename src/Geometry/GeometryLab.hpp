#pragma once
#include <glm/gtc/quaternion.hpp>
#include "Geometry/MorphMesh.hpp"
namespace rs {
class Controls;
class Preview;
struct Editable {
    EditableSpec spec;
    MorphMesh shape;
    size_t mesh, node, socket = 0;
    bool moved = false;
    glm::vec3 position = spec.position;
    glm::quat rotation{1,0,0,0};
};
struct Socket {
    SocketSpec spec;
    Shape shape;
    size_t mesh;
    bool matched = false, dimensionsMatched=false;
};
class GeometryLab {
  public:
    void load(Scene &scene);
    void controls(Controls &input, glm::vec3 eye, glm::vec3 dir, bool interactive,bool dab,ViewMode mode,int height,float fov);
    size_t update(Preview &preview, float dt);
    void advance(float dt){for(auto &o:objects)o.shape.advance(dt);}
    std::vector<Editable>& editables(){return objects;}
    int selectedIndex()const{return selected;}
    void scripted(double pathSeconds);
    const std::vector<Editable> &editables() const { return objects; }
    const std::vector<Socket> &socketEntities() const { return sockets; }
    bool editing() const { return selected >= 0; }
    void (*onDimensionsMatched)(const SocketSpec &)=nullptr;
    bool help=false;
    SurfaceHit hit{};
    bool hasHit=false;
    float radius()const{return sigma;}
    bool brushing()const{return brush;}
    glm::vec3 face(int k,int sign) const;
    int faceSign(int k,glm::vec3 eye) const;
    int axisIndex()const{return axis;}
    float step=.01f;
    void hud(char *text, size_t length) const;

  private:
    std::vector<Socket> sockets;
    std::vector<Editable> objects;
    bool checkMatches = true;
    int scriptCycle = -1, lastDab = -1;
    int selected = -1, axis = 0;
    bool morphHeld=false,morphTurned=false;
    int dragSign=0;
    glm::vec3 dragOrigin{},dragAxis{};
    float initialSize=0,initialDistance=0,wheelResidual=0;
    const char *entry=nullptr;
    bool invalidEntry=false;
    bool enterSize(const char *);
    void resizeAxis(float value,int fixedSign,bool snap);
    bool drag(Controls &,glm::vec3 eye,glm::vec3 dir,bool click,int height,float fov);
    bool stroke=false;
    glm::vec3 lastPoint{};
    bool brush = false;
    float sigma = .14f;
};
} // namespace rs
