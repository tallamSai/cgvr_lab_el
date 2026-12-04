#pragma once
#include <glm/vec3.hpp>
struct GLFWwindow;
namespace rs {
struct Camera;
class Controls;
class GeometryLab;
class Physics;
class Campaign;
// Observes the running game. All actions go through the focused Windows window.
class BridgeInputTest {
    enum Phase { Take, Lift, Turn, Drop, Settle, Edit, Stretch, LeaveEdit, Retake,
                 Approach, AimDock, ReleaseMouse, Place, Recapture, Cross, CaseApproach, CaseNormal, CaseDepth, CaseOpen, CellThermal,
                 CellXray, TakeCell, CoreApproach, CoreEdit, CoreMorph, CoreDone, CoreLift, CoreSeat,
                 Charge, PortalApproach, PortalWalk, Results, Finished };
    Phase phase=Take;
    double started=-1,changed=0,lastMouse=-1;
    bool walking=false;
    int waypoint=0;
public:
    bool advance(GLFWwindow *,const Controls &,const Camera &,const GeometryLab &,const Physics &,const Campaign &,bool ending);
    bool passed()const{return phase==Finished;}
};
}
