#pragma once
#include "Core/GameEvents.hpp"
#include "Puzzle/Checkpoint.hpp"
#include "Scene/Scene.hpp"
#include <array>
namespace rs {
class GeometryLab;
int puzzleTest(bool playthrough=false);
class Campaign {
    enum class Kind { Event, Order, Socket, Inventory, Mode };
    struct Condition {
        Kind kind;std::string value,subject,reset;std::vector<int> order;
        int slot=-1,progress=0;bool seen=false;
    };
    struct Step {
        std::string id,emit,objective;
        std::vector<Condition> all;
        std::vector<std::string> controls,bodies;
        std::vector<std::pair<int,bool>> signals;
        std::vector<int> seats;
        std::array<std::string,3> hints;
    };
    struct Room {std::string id,label;glm::vec3 spawn;float yaw,pitch;std::vector<Step> steps;};
    std::vector<Room> rooms;
    GeometryLab *lab=nullptr;
    std::string exitEvent;
    int room=0,step=0;
    bool pending=false,finished=false;
    uint64_t revision=0;
    int hintLevel=0;
    double nextHint=0,hintUntil=0;
    const char *hintText=nullptr;
    void receive(const GameEvent &event);
    Step &current(){return rooms.at(room).steps.at(step);}
    void apply(const Step &completed);
public:
    void load(const fs::path &file,GeometryLab &world,int bindingRoom=-1);
    void observe(ViewMode mode,std::string_view subject);
    bool allowsControl(const PropControl &c)const;
    bool allowsBody(std::string_view socket)const;
    void update();
    void restore(Checkpoint point);
    RunStats stats{};
    Checkpoint position()const{return {room,step,finished,stats};}
    void requestHint(double now);
    const char *hint(double now)const{return now<hintUntil?hintText:nullptr;}
    int roomIndex()const{return room;}
    int stepIndex()const{return step;}
    bool ended()const{return finished;}
    uint64_t version()const{return revision;}
    glm::vec3 spawn()const{return rooms.at(room).spawn;}
    float yaw()const{return rooms.at(room).yaw;}
    float pitch()const{return rooms.at(room).pitch;}
    const char *objective()const{return finished?"Transit complete":rooms.at(room).steps.at(step).objective.c_str();}
    const char *label()const{return rooms.at(room).label.c_str();}
};
}
