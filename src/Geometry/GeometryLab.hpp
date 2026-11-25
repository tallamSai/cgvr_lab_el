#pragma once
#include <glm/gtc/quaternion.hpp>
#include "Geometry/EditHistory.hpp"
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
    bool matched = false;
};
class GeometryLab {
  public:
    static int editTest();
    void load(Scene &scene);
    void controls(Controls &input, glm::vec3 eye, glm::vec3 dir, bool interactive,bool dab,ViewMode mode,int height);
    size_t update(Preview &preview, float dt);
    void advance(float dt){
        for(size_t i=0;i<objects.size();++i)
            if(int(i)!=selected || travelDirection==0)objects[i].shape.advance(dt);
    }
    bool previewing(size_t i)const{return int(i)==selected && (dragging() || stroke);}
    std::vector<Editable>& editables(){return objects;}
    void finishHistory(bool held);
    void rejected(size_t index);
    int selectedIndex()const{return selected;}
    void scripted(double pathSeconds);
    const std::vector<Editable> &editables() const { return objects; }
    const std::vector<Socket> &socketEntities() const { return sockets; }
    int axisIndex() const {return axis;}
    bool rulerEnabled()const{return ruler;}
    bool brushHit() const {return brush && hasHit;}
    const SurfaceHit &surfaceHit()const{return hit;}
    float brushRadius()const{return sigma;}
    bool dragging() const {return dragSign!=0;}
    int anchorMode() const {return anchor;}
    glm::vec3 anchorPoint() const;
    bool editing() const { return selected >= 0; }
    void hud(char *text, size_t length) const;

  private:
    std::vector<EditHistory> histories;
    int transaction=-1,travelDirection=0,priorAnchor=0;
    void beginEdit();
    std::vector<Socket> sockets;
    std::vector<Editable> objects;
    bool checkMatches = true;
    int scriptCycle = -1, lastDab = -1;
    int selected = -1, axis = 0;
    const char *entry=nullptr;
    bool invalidEntry=false;
    void cycleAnchor(){anchor=(anchor+1)%3;}
    bool enterSize(const char *text);
    bool resizeSelected(float metres,bool assist=true);
    bool snap=true,ruler=false,help=false;
    int dragSign=0, dragAnchor=0;
    glm::vec3 dragOrigin{},dragAxis{};
    float dragDistance=0,dragSize=0;
    bool handleDrag(Controls &,glm::vec3 eye,glm::vec3 dir,bool click,int height);
    bool morphHeld=false, morphScrolled=false;
    bool uniform=false, preserveVolume=false;
    int anchor=0;
    float step=.01f, wheelRemainder=0;
    bool brush = false;
    bool mirror=false,hasHit=false,stroke=false;
    glm::vec3 lastDabPoint{};
    SurfaceHit hit{};
    BrushMode brushMode=BrushMode::Push;
    float strength=.025f,maxDisplacement=.10f;
    float sigma = .14f;
};
} // namespace rs
