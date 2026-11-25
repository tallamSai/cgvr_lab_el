#include "Geometry/GeometryLab.hpp"
#include "Core/Controls.hpp"
#include "Renderer/Preview.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <charconv>
#include <string_view>
#include <glm/gtc/matrix_transform.hpp>
#include <stdexcept>
namespace rs {
void GeometryLab::load(Scene &scene) {
    // The renderer may already have presented idle frames during async import.
    checkMatches = true;
    for (const auto &spec : scene.sockets) {
        if (std::any_of(sockets.begin(), sockets.end(),
                        [&](const Socket &s) { return s.spec.name == spec.name; }))
            throw std::runtime_error("Duplicate socket name: " + spec.name);
        Shape target = Shape::Cube;
        if (spec.shape == "sphere")
            target = Shape::Sphere;
        else if (spec.shape == "cylinder")
            target = Shape::Cylinder;
        else if (spec.shape != "cube")
            throw std::runtime_error("Unknown socket shape: " + spec.shape);
        MorphMesh ghost(spec.dimensions);
        if(spec.blend!=-1 && !(spec.blend>=0 && spec.blend<=2))throw std::runtime_error("Invalid socket blend");
        ghost.setBlend(spec.blend<0?float(int(target)):spec.blend);
        sockets.push_back({spec, target, scene.meshes.size()});
        Mesh mesh = ghost.geometry();
        mesh.material = 0;
        scene.meshes.push_back(std::move(mesh)); // No opaque instance or shadow caster.
    }
    for (auto &spec : scene.editables) {
        Editable object{spec, MorphMesh(spec.size), scene.meshes.size(), scene.nodes.size()};
        if(!(spec.blend>=0 && spec.blend<=2))throw std::runtime_error("Invalid editable blend");
        object.shape.setBlend(spec.blend);
        auto it = std::find_if(sockets.begin(), sockets.end(),
                               [&](const auto &s) { return s.spec.name == spec.socket; });
        if (it == sockets.end())
            throw std::runtime_error("Missing edit socket: " + spec.socket);
        object.socket = size_t(it - sockets.begin());
        Mesh mesh = object.shape.geometry();
        mesh.deformable = true;
        mesh.material = scene.materials.size();
        Material material;
        material.base = {.15f, .42f, .51f, 1};
        material.metallic = .38f;
        material.roughness = .36f;
        scene.materials.push_back(material);
        Node node;
        node.name = spec.name;
        node.local = node.world = glm::translate(glm::mat4(1), spec.position);
        node.modes=spec.modes;
        node.meshes.push_back(object.mesh);
        scene.meshes.push_back(std::move(mesh));
        scene.nodes.push_back(std::move(node));
        histories.emplace_back(object.shape.geometry().vertices.size());
        objects.push_back(std::move(object));
    }
}
void GeometryLab::beginEdit(){
    transaction=selected;
    histories[selected].begin(objects[selected],anchor);
}
void GeometryLab::finishHistory(bool held){
    if(transaction>=0 && (transaction!=selected || (!(held && (stroke || dragging())) && !objects[transaction].shape.animating()))){
        histories[transaction].finish(objects[transaction],anchor);
        transaction=-1;
    }
    travelDirection=0;
}
void GeometryLab::rejected(size_t index){
    if(int(index)==selected && travelDirection){
        histories[index].rejectTravel(travelDirection>0);anchor=priorAnchor;travelDirection=0;
    }
}
static bool parseDimension(std::string_view text,float &out){
    double scale=1000.,value=0.;
    if(text.size()>=2 && text.substr(text.size()-2)=="cm"){text.remove_suffix(2);scale=10.;}
    auto end=text.data()+text.size();
    auto parsed=std::from_chars(text.data(),end,value);
    if(parsed.ec!=std::errc{} || parsed.ptr!=end || !std::isfinite(value) || value*scale<100. || value*scale>4000.)return false;
    out=float(std::round(value*scale)/1000.);
    return true;
}
bool GeometryLab::enterSize(const char *text){
    float metres;
    if(!parseDimension(text,metres))return false;
    auto current=objects[selected].shape.collider().dimensions()[axis];
    return std::abs(current-metres)<.000001f || resizeSelected(metres,false);
}
glm::vec3 GeometryLab::anchorPoint() const{
    const auto &o=objects[selected];
    const auto &b=o.shape.collider();
    auto p=(b.lo+b.hi)*.5f;
    if(anchor)p[axis]=anchor==1?b.lo[axis]:b.hi[axis];
    return p;
}
bool GeometryLab::resizeSelected(float metres,bool assist){
    auto &o=objects[selected];
    auto d=o.shape.collider().dimensions();
    const float required=sockets[o.socket].spec.dimensions[axis];
    if(assist && snap && std::abs(metres-required)<=.005001f)metres=required;
    float ratio=metres/d[axis];
    if(ratio<=0)return false;
    if(uniform)d*=ratio;
    else if(preserveVolume)d*=1.f/std::sqrt(ratio);
    d[axis]=metres;
    auto fixed=anchorPoint();
    if(!o.shape.resize(d))return false;
    o.position+=o.rotation*(fixed-anchorPoint());
    o.moved=true;
    return true;
}
bool GeometryLab::handleDrag(Controls &input,glm::vec3 eye,glm::vec3 dir,bool click,int height){
    if(!input.leftButton()){dragSign=0;return false;}
    auto &o=objects[selected];
    auto &b=o.shape.collider();
    if(!dragSign && click){
        float nearest=1e20f;
        for(int k=0;k<3;++k)for(int sign:{-1,1}){
            auto face=.5f*(b.lo+b.hi);face[k]=sign>0?b.hi[k]:b.lo[k];
            auto world=o.position+o.rotation*face;
            float along=glm::dot(world-eye,dir);
            if(along<=0 || along>=nearest)continue;
            auto direction=glm::vec3(0);direction[k]=1;
            auto unit=o.rotation*direction;
            if(std::abs(glm::dot(unit,dir))>.999f)continue; // End-on axes have no projected length.
            if(glm::length(world-eye-dir*along)>along*12.f*std::tan(glm::radians(31.f))/height)continue;
            nearest=along;axis=k;dragSign=sign;dragOrigin=world;dragAxis=unit;dragSize=b.dimensions()[k];
            dragAnchor=anchor==(sign>0?2:1)?(sign>0?1:2):anchor;
        }
    }
    if(!dragSign)return false;
    // Closest point of the viewing ray on the immutable world-space handle axis.
    auto offset=eye-dragOrigin;
    float dot=glm::dot(dir,dragAxis),den=1-dot*dot;
    if(den<.002f)return true;
    float distance=(glm::dot(offset,dragAxis)-dot*glm::dot(offset,dir))/den;
    if(click)dragDistance=distance;
    float metres=dragSize+(distance-dragDistance)*dragSign*(dragAnchor?1.f:2.f);
    if(!input.alt())metres=dragSize+std::round((metres-dragSize)/step)*step;
    int saved=anchor;anchor=dragAnchor;
    resizeSelected(glm::clamp(metres,.1f,4.f),!input.alt());
    anchor=saved;
    return true;
}
void GeometryLab::controls(Controls &input, glm::vec3 eye, glm::vec3 dir, bool interactive,bool dab,ViewMode mode,int height) {
    const bool toggle = input.pressed(Action::Edit), cycle = input.pressed(Action::Morph),
               tool = input.pressed(Action::Brush);
    const bool reset = input.pressed(Action::Reset);
    const float wheel = input.takeWheel();
    const bool axes[] = {input.pressed(Action::AxisX), input.pressed(Action::AxisY),
                         input.pressed(Action::AxisZ)};
    bool toggleHelp=input.pressed(Action::EditHelp);
    bool toggleRuler=input.pressed(Action::Ruler);
    bool option=input.pressed(Action::ToolOption),flipMirror=input.pressed(Action::Mirror);
    bool toggleUniform=input.pressed(Action::Uniform);
    if (!interactive || !input.captured()) {
        selected = -1;dragSign=0;stroke=morphHeld=false;wheelRemainder=0;
        return;
    }
    entry=input.typing?input.number:nullptr;
    if(editing() && input.confirmSize){
        beginEdit();
        input.confirmSize=false;
        invalidEntry=!enterSize(input.number);
        if(invalidEntry){input.typing=true;entry=input.number;}
        return;
    }
    if(input.typing)return;
    if (toggle) {
        if (editing()) {
            selected = -1;dragSign=0;stroke=morphHeld=false;wheelRemainder=0;
            return;
        }
        float best = 8.f;
        for (int i = 0; i < int(objects.size()); ++i) {
            auto &o = objects[i];
            if(!o.spec.modes.canInteract(mode))continue;
            float t = o.shape.collider().rayDistance(glm::inverse(o.rotation)*(eye-o.position),glm::inverse(o.rotation)*dir);
            if (t >= 0 && t < best) {
                best = t;
                selected = i;
            }
        }
        brush=stroke=morphHeld=false;dragSign=0;wheelRemainder=0;invalidEntry=false;
        input.pressed(Action::Left);
    }
    if (!editing())
        return;
    if(!objects[selected].spec.modes.canInteract(mode)){selected=-1;return;}
    auto &o = objects[selected];
    if(input.ctrl() && (axes[2] || axes[1])){
        histories[selected].finish(o,anchor);transaction=-1;dragSign=0;stroke=false;morphHeld=false;
        priorAnchor=anchor;
        if(histories[selected].travel(o,anchor,axes[1]))travelDirection=axes[1]?1:-1;
        return;
    }
    bool anchorKey=input.pressed(Action::Left);
    if(wheel || dab || reset || anchorKey || cycle || morphHeld || dragging() || (brush && input.leftButton())){
        if(transaction>=0 && !dragging() && !stroke && (wheel || reset || cycle || anchorKey))histories[selected].finish(o,anchor);
        beginEdit();
    }
    for (int k = 0; k < 3; ++k)
        if (axes[k])
            axis = k;
    if(toggleHelp)help=!help;
    if(toggleRuler)ruler=!ruler;
    if(option && !brush)snap=!snap;
    if(toggleUniform){uniform=!uniform;if(uniform)preserveVolume=false;}
    if(input.pressed(Action::Vsync)){preserveVolume=!preserveVolume;if(preserveVolume)uniform=false;}
    if(anchorKey)cycleAnchor();
    step=input.shift()?.001f:input.ctrl()?.100f:.010f;
    if(!input.leftButton())stroke=false;
    if(!brush && handleDrag(input,eye,dir,dab,height))return;
    if (reset) {
        if(input.shift()){
            bool u=uniform,v=preserveVolume;uniform=preserveVolume=false;
            resizeSelected(o.spec.size[axis],false);uniform=u;preserveVolume=v;return;
        }
        snap=true;ruler=help=false;axis=0;stroke=morphHeld=false;dragSign=0;wheelRemainder=0;
        anchor=0;uniform=preserveVolume=mirror=false;brushMode=BrushMode::Push;sigma=.14f;strength=.025f;maxDisplacement=.1f;
        o.shape.reset();o.shape.setBlend(o.spec.blend);
        o.position = o.spec.position;
        o.rotation = glm::quat(1,0,0,0);
        o.moved = true;
        brush = false;
        return;
    }
    if(cycle){morphHeld=true;morphScrolled=false;}
    if(morphHeld && wheel && input.held(Action::Morph)){
        o.shape.setBlend(std::round((o.shape.blend()+wheel*(input.shift()?.01f:.05f))*100.f)/100.f);
        morphScrolled=true;return;
    }
    if(morphHeld && !input.held(Action::Morph)){
        if(!morphScrolled)o.shape.cycle();
        morphHeld=false;
    }
    if (tool){brush=!brush;stroke=false;hasHit=false;}
    if (input.held(Action::Translate) && wheel != 0) {
        o.position[axis] += .05f * wheel;
        o.moved = true;
    } else if (brush) {
        if(option)brushMode=BrushMode((int(brushMode)+1)%4);
        if(flipMirror)mirror=!mirror;
        if(input.ctrl())strength=glm::clamp(strength+.001f*wheel,.001f,.1f);
        else if(input.shift())maxDisplacement=glm::clamp(maxDisplacement+.01f*wheel,.01f,.50f);
        else sigma=glm::clamp(sigma+.01f*wheel,.01f,.80f);
        hasHit=o.shape.pick(glm::inverse(o.rotation)*(eye-o.position),glm::inverse(o.rotation)*dir,hit);
        if(!input.leftButton())stroke=false;
        if(hasHit && (dab || (input.leftButton() && (!stroke || glm::distance(lastDabPoint,hit.point)>.2f*sigma)))){
            o.shape.sculpt(hit,sigma,strength,brushMode,mirror?axis:-1,maxDisplacement);
            lastDabPoint=hit.point;stroke=true;
        }
    } else if (wheel != 0) {
        wheelRemainder+=wheel;
        int ticks=int(wheelRemainder);
        wheelRemainder-=ticks;
        if(ticks)resizeSelected(glm::clamp(std::round(o.shape.collider().dimensions()[axis]*1000.f+ticks*step*1000.f)*.001f,.1f,4.f));
    }
}
void GeometryLab::scripted(double seconds) {
    if (objects.empty())
        throw std::runtime_error("--morph requires an editable object");
    auto &o = objects.front();
    int loop = int(seconds / 6.);
    float t = float(seconds - loop * 6.);
    if (loop != scriptCycle) {
        o.shape.reset();
        scriptCycle = loop;
        lastDab = -1;
    }
    if (t < 2.f) {
        float desired = o.spec.size.x + .45f * (1.f - std::cos(3.14159265f * t * .5f));
        o.shape.stretch(0, desired - o.shape.collider().dimensions().x);
    } else if (t < 3.2f) {
        if (o.shape.targetShape() != Shape::Sphere)
            o.shape.setShape(Shape::Sphere);
    } else if (t < 4.5f) {
        int dab = int((t - 3.2f) * 6);
        if (dab != lastDab) {
            float x = .22f * std::sin(dab * .8f);
            o.shape.brushRay({x, 0, 2}, {0, 0, -1}, .16f, .035f);
            lastDab = dab;
        }
    } else if (o.shape.targetShape() != Shape::Cylinder)
        o.shape.setShape(Shape::Cylinder);
}
size_t GeometryLab::update(Preview &preview, float dt) {
    size_t bytes = 0;
    for (auto &o : objects) {
        (void)dt;
        if (o.moved) {
            preview.setNodeLocal(o.node, glm::translate(glm::mat4(1), o.position)*glm::mat4_cast(o.rotation));
            o.moved = false;
            checkMatches = true;
        }
        const auto uploaded = preview.uploadDeformation(o.mesh, o.shape);
        bytes += uploaded;
        if (uploaded)
            checkMatches = true;
    }
    if (!checkMatches)
        return bytes;
    for (auto &s : sockets) {
        s.matched = false;
        for (auto &o : objects) {
            if(&s!=&sockets[o.socket])continue;
            const auto &b = o.shape.collider();
            auto requiredBlend=s.spec.blend<0?float(int(s.shape)):s.spec.blend;
            if (o.shape.animating() || std::abs(o.shape.blend()-requiredBlend)>.00001f ||
                glm::any(glm::greaterThan(b.maxBrushOffset, s.spec.tolerance)))
                continue;
            const auto &required=s.spec.dimensions;
            const auto tolerance=s.spec.tolerance+glm::vec3(.000001f);
            if(glm::any(glm::greaterThan(glm::abs(b.dimensions()-required),tolerance)))continue;
            // The HUD measures local extents. For insertion test the transformed
            // geometry against the socket, including the orientation of rounded shapes.
            auto offset=o.position-s.spec.position;
            auto limit=required*.5f+tolerance;
            bool fits;
            if(o.shape.blend()==1.f && !b.sculpted && glm::length(b.dimensions()-glm::vec3(b.dimensions().x))<.00001f)
                fits=glm::all(glm::lessThanEqual(glm::abs(offset)+b.dimensions()*.5f,limit));
            else{
                auto basis=glm::mat3_cast(o.rotation);
                const auto &vertices=o.shape.geometry().vertices;
                fits=std::all_of(vertices.begin(),vertices.end(),[&](const Vertex &v){
                    return glm::all(glm::lessThanEqual(glm::abs(offset+basis*v.position),limit));
                });
            }
            if(fits){
                s.matched = true;
                break;
            }
        }
        preview.socketState(s.mesh, s.spec.position, s.matched);
    }
    checkMatches = false;
    return bytes;
}
void GeometryLab::hud(char *text, size_t length) const {
    if (!editing()) {
        text[0] = 0;
        return;
    }
    if(entry){std::snprintf(text,length,"Local %c size (m or cm): %s_\n%sEnter confirms / Esc cancels","XYZ"[axis],entry,invalidEntry?"Use 0.100 to 4.000 m. ":"");return;}
    auto &o = objects[selected];
    auto d = o.shape.collider().dimensions();
    const auto &s = sockets[o.socket];
    auto required = s.spec.dimensions;
    std::snprintf(text, length,
                  "%s | %s\nCurrent  %.3f x %.3f x %.3f m\nNeed %s %.3f x %.3f x %.3f m  %s\nAxis %c   Brush "
                  "%s   Step %.0f mm   Snap %s\nAnchor %s  Uniform %s  Volume %s\n%s -> %s %.0f%%",
                  o.spec.name.c_str(), shapeNames[int(o.shape.targetShape())], d.x, d.y, d.z,
                  s.spec.blend>=0?"blend":shapeNames[int(s.shape)], required.x, required.y, required.z,
                  s.matched ? "MATCHED" : "open", "XYZ"[axis], brush ? "on" : "off", step*1000.f,snap?"on":"off",anchor==0?"centre":anchor==1?"min":"max",uniform?"on":"off",preserveVolume?"on":"off",o.shape.blend()<=1?"Cube":"Sphere",o.shape.blend()<=1?"Sphere":"Cylinder",100*(o.shape.blend()<=1?o.shape.blend():o.shape.blend()-1));
    const char *brushNames[]={"push","pull","smooth","flatten"};
    auto used=std::strlen(text);
    auto gap=(d-required)*1000.f;
    bool fits=glm::all(glm::lessThanEqual(glm::abs(d-required),s.spec.tolerance+glm::vec3(.000001f)));
    std::snprintf(text+used,length-used,"\nGap mm %+.0f / %+.0f / %+.0f  %s\n%s  R %.0f cm  Strength %.0f mm  Limit %.0f cm\nMirror %s   Ruler %s   H help",gap.x,gap.y,gap.z,fits?"SIZE MATCHED":"",brushNames[int(brushMode)],100*sigma,1000*strength,100*maxDisplacement,mirror?"on":"off",ruler?"on":"off");
    if(help){
        used=std::strlen(text);
        std::snprintf(text+used,length-used,
            "\nF enter/leave    Tab capture/free   X/Y/Z axis"
            "\nWheel 1 cm   Shift 1 mm   Ctrl 10 cm"
            "\nEnter type/confirm size (m or cm)   Esc cancel"
            "\nA anchor   Drag face   Alt unsnapped"
            "\nU uniform   V preserve volume   T+wheel move"
            "\nM cycle   M+wheel blend   Shift for 1%%"
            "\nB brush   LMB stroke   N brush mode / snap"
            "\nBrush wheel radius   Ctrl strength   Shift limit"
            "\nJ mirror   L ruler   Ctrl+Z/Y undo/redo"
            "\nBackspace reset   Shift+Backspace reset axis"
            "\n1 wire   2 thermal   3 X-ray   4 depth   Q normal");
    }
}
} // namespace rs
