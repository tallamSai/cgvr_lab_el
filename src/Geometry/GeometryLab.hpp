#pragma once
#include <glm/gtc/quaternion.hpp>
#include "Geometry/EditHistory.hpp"
#include "Core/GameEvents.hpp"
namespace rs {
class Campaign;
class Controls;
class Preview;
struct Editable {
    EditableSpec spec;
    MorphMesh shape;
    size_t mesh, node, socket = 0;
    float reveal=1;
    bool moved = false,seated=false;
    glm::vec3 position = spec.position;
    glm::quat rotation{1,0,0,0};
};
struct Socket {
    SocketSpec spec;
    Shape shape;
    size_t mesh;
    bool matched = false, dimensionsMatched = false;
};
class GeometryLab {
  public:
    static int editTest();
    static int carryTest();
    void load(Scene &scene);
    void resetRoom();
    void controls(Controls &input, glm::vec3 eye, glm::vec3 dir, bool interactive, bool dab, ViewMode mode,
                  int height, float fov);
    size_t update(Preview &preview, float dt);
    void finishEdit(bool held);
    void rejected(size_t index);
    bool previewing(size_t index) const { return int(index) == selected && (stroke || dragSign); }
    void advance(float dt) {
        for(auto &seq:props.sequences)if(seq.flash>0){
            seq.flash=glm::max(0.f,seq.flash-dt);
            if(seq.flash==0 && seq.fault>=0)props.signals[seq.fault]=0;
        }
        matchFlash=glm::max(0.f,matchFlash-dt);
        deniedTime=glm::max(0.f,deniedTime-dt);
        for(auto &j:props.joints)j.phase=glm::clamp(j.phase+(props.signals[j.signal]?dt:-dt)*2.2f,0.f,1.f);
        for (size_t i = 0; i < objects.size(); ++i)
            if (!travel || int(i) != selected)
                objects[i].shape.advance(dt);
    }
    std::vector<Editable>& editables(){return objects;}
    int selectedIndex()const{return selected;}
    void scripted(double pathSeconds);
    const std::vector<Editable> &editables() const { return objects; }
    const std::vector<Socket> &socketEntities() const { return sockets; }
    bool editing() const { return selected >= 0; }
    void (*onDimensionsMatched)(const SocketSpec &) = nullptr;
    int aimed = -1, pressTarget = -1;
    int previewSocket=-1,bridgePreview=-1;
    Campaign *campaign=nullptr;
    bool socketAllowed(int i)const;
    bool bodyAllowed(int i)const;
    std::string_view observed;
    bool canInsert=false;
    Traversal traversal;
    void crossGate(glm::vec3 from,glm::vec3 to);
    bool developer=false, aimedSurface=false, aimedDirect=false;
    float deniedTime=0;
    ViewMode lastView=ViewMode::Normal;
    bool editableAim()const{return aimedDirect && aimed>=0 && objects[aimed].spec.tool!=EditTool::None;}
    bool axisAllowed(int k)const{
        if(!editing())return false;
        const auto &s=objects[selected].spec;
        return s.tool==EditTool::Resize || (s.tool==EditTool::StretchAxis && k==s.axis);
    }
    bool morphAllowed()const{return editing() && objects[selected].spec.tool==EditTool::Morph;}
    void cyclePuzzleShape();
    bool playerWheel(float ticks);
    float matchFlash=0;
    bool canLift = false;
    struct PressTarget {
        glm::vec3 position;
        ModeVisibility modes;
        bool pressed = false;
        int propControl=-1;
    };
    std::vector<PressTarget> buttons;
    void evaluateSockets();
    GameEvents events;
    PropRig props;
    const char *usePrompt() const;
    const char *discoveredHint() const;
    bool available(size_t index,ViewMode mode)const;
    void press(size_t index,ViewMode mode);
    bool help = false;
    SurfaceHit hit{};
    bool hasHit = false;
    float radius() const { return sigma; }
    bool enteringSize() const { return entry != nullptr; }
    bool brushing() const { return brush; }
    glm::vec3 face(int k, int sign) const;
    int faceSign(int k, glm::vec3 eye) const;
    int axisIndex() const { return axis; }
    float step = .01f;
    const char *toolHint() const;
    const char *toolHelp() const;
    void hud(char *text, size_t length) const;

  private:
    std::vector<EditHistory> history;
    int transaction = -1, travel = 0;
    void beginEdit();
    std::vector<Socket> sockets;
    std::vector<Editable> objects;
    bool checkMatches = true;
    int scriptCycle = -1, lastDab = -1;
    int selected = -1, axis = 0;
    bool morphHeld = false, morphTurned = false;
    int dragSign = 0;
    glm::vec3 dragOrigin{}, dragAxis{};
    float initialSize = 0, initialDistance = 0, wheelResidual = 0;
    const char *entry = nullptr;
    bool invalidEntry = false;
    bool enterSize(const char *);
    void resizeAxis(float value, int fixedSign, bool snap);
    void pullFace(float delta, bool snap);
    bool drag(Controls &, glm::vec3 eye, glm::vec3 dir, bool click, int height, float fov);
    bool stroke = false;
    glm::vec3 lastPoint{};
    bool brush = false;
    float sigma = .14f;
};
} // namespace rs
