#include "Geometry/GeometryLab.hpp"
#include "Core/Controls.hpp"
#include "Puzzle/Campaign.hpp"
#include "Renderer/Preview.hpp"
#include <algorithm>
#include <cstdio>
#include <charconv>
#include <string_view>
#include <glm/gtc/matrix_transform.hpp>
#include <stdexcept>
namespace rs {
bool GeometryLab::socketAllowed(int i)const{return !campaign || campaign->allowsBody(sockets[i].spec.name);}
bool GeometryLab::bodyAllowed(int i)const{return !campaign || campaign->allowsBody(objects[i].spec.socket);}
const char *GeometryLab::usePrompt() const{
    if(canInsert)return "Insert";
    if(pressTarget<0)return aimed>=0 && canLift?"Take":"";
    const auto id=buttons[pressTarget].propControl;
    if(id<0)return "Press";
    const auto &c=props.controls[id];
    if(c.needs>=0 && !props.signals[c.needs])return "Locked";
    if(c.verb==UseVerb::Open && props.signals[c.signal])return "Use";
    constexpr const char *verbs[]={"Use","Open","Press","Take","Insert"};
    return verbs[int(c.verb)];
}
const char *GeometryLab::discoveredHint() const{
    if(pressTarget<0 || buttons[pressTarget].propControl<0)return "";
    const auto &c=props.controls[buttons[pressTarget].propControl];
    return c.needs>=0 && !props.signals[c.needs] && c.hint>=0 && props.signals[c.hint]?c.hintText.c_str():"";
}
bool GeometryLab::available(size_t index,ViewMode mode)const{
    const auto &b=buttons.at(index);
    if(!b.modes.canInteract(mode))return false;
    if(b.propControl<0)return true;
    const auto &control=props.controls[b.propControl];
    if(control.showWhen>=0 && !props.signals[control.showWhen])return false;
    if(campaign && !campaign->allowsControl(control))return false;
    int hidden=control.hideAfter;
    return hidden<0 || !props.signals[hidden];
}
void GeometryLab::press(size_t index,ViewMode mode){
    if(!available(index,mode))return;
    auto &button=buttons.at(index);
    if(button.propControl<0){button.pressed=!button.pressed;return;}
    const auto &ctrl=props.controls[button.propControl];
    if(ctrl.needs>=0 && !props.signals[ctrl.needs]){
        if(ctrl.hint>=0)props.signals[ctrl.hint]=1;
        return;
    }
    if(ctrl.sequence<0){
        if(ctrl.latched)props.signals[ctrl.signal]=1;
        else props.signals[ctrl.signal]^=1;
        if(ctrl.grant>=0)props.signals[ctrl.grant]=1;
        if(ctrl.consume>=0)props.signals[ctrl.consume]=0;
        checkMatches=true;
        button.pressed=props.signals[ctrl.signal]!=0;
        events.emit(ctrl.event.empty()?std::string_view("USED"):std::string_view(ctrl.event),button.propControl,button.pressed);
        return;
    }
    auto &sequence=props.sequences[ctrl.sequence];
    if(sequence.next>sequence.length)return;
    events.emit("SWITCH_PRESSED",button.propControl);
    if(ctrl.order!=sequence.next){
        events.emit("SWITCH_ORDER_RESET",ctrl.sequence);
        sequence.next=1;sequence.flash=.38f;
        if(sequence.fault>=0)props.signals[sequence.fault]=1;
        for(auto &other:buttons){
            if(other.propControl<0)continue;
            const auto &member=props.controls[other.propControl];
            if(member.sequence!=ctrl.sequence)continue;
            other.pressed=false;
            props.signals[member.signal]=0;
        }
        return;
    }
    button.pressed=true;
    props.signals[ctrl.signal]=1;
    if(++sequence.next>sequence.length){
        props.signals[sequence.output]=1;
        events.emit("SWITCH_ORDER_OK",ctrl.sequence);
    }
}
void GeometryLab::resetRoom(){
    traversal.safePlatform=0;
    selected=transaction=aimed=pressTarget=previewSocket=-1;
    bridgePreview=-1;travel=dragSign=0;entry=nullptr;stroke=brush=help=morphHeld=canInsert=false;
    wheelResidual=matchFlash=deniedTime=0;observed={};checkMatches=true;
    std::fill(props.signals.begin(),props.signals.end(),0);
    for(auto &s:props.sequences){s.next=1;s.flash=0;}
    for(auto &j:props.joints)j.phase=0;
    for(auto &b:buttons)b.pressed=false;
    for(auto &s:sockets)s.matched=s.dimensionsMatched=false;
    for(size_t i=0;i<objects.size();++i){
        auto &o=objects[i];history[i].clear();o.shape.reset();o.position=o.spec.position;
        o.rotation={1,0,0,0};o.seated=false;o.moved=true;o.reveal=1;
    }
}
void GeometryLab::crossGate(glm::vec3 from,glm::vec3 to){
    if(traversal.power>=0 && props.signals[traversal.power] && traversal.crossed(from,to))
        events.emit(traversal.enterEvent,-1);
}
void GeometryLab::load(Scene &scene) {
    traversal=scene.traversal;
    props=scene.props;
    for(int i=0;i<int(props.controls.size());++i){
        const auto &c=props.controls[i];buttons.push_back({c.point,c.modes,false,i});
    }
    // The renderer may already have presented idle frames during async import.
    checkMatches = true;
    for (const auto &n : scene.nodes)
        if (n.pressable)
            buttons.push_back({glm::vec3(n.world[3]), n.modes});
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
        ghost.setShape(target);
        ghost.advance(1);
        sockets.push_back({spec, target, scene.meshes.size()});
        Mesh mesh = ghost.geometry();
        mesh.material = 0;
        scene.meshes.push_back(std::move(mesh)); // No opaque instance or shadow caster.
    }
    for (auto &spec : scene.editables) {
        Editable object{spec, MorphMesh(spec.size), scene.meshes.size(), scene.nodes.size()};
        auto it = std::find_if(sockets.begin(), sockets.end(),
                               [&](const auto &s) { return s.spec.name == spec.socket; });
        if (it == sockets.end())
            throw std::runtime_error("Missing edit socket: " + spec.socket);
        object.socket = size_t(it - sockets.begin());
        object.shape.radialPath=!developer && spec.tool==EditTool::Morph && it->shape==Shape::Cylinder;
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
        node.outline=spec.tool!=EditTool::None;
        node.modes=spec.modes;
        node.meshes.push_back(object.mesh);
        scene.meshes.push_back(std::move(mesh));
        scene.nodes.push_back(std::move(node));
        history.emplace_back(object.shape.geometry().vertices.size(),developer);
        objects.push_back(std::move(object));
    }
}
void GeometryLab::beginEdit() {
    if (transaction != selected && transaction >= 0)
        history[transaction].finish(objects[transaction]);
    transaction = selected;
    history[selected].begin(objects[selected]);
}
void GeometryLab::finishEdit(bool held) {
    if (transaction >= 0 && !(transaction == selected &&
                              ((held && previewing(selected)) || objects[selected].shape.animating()))) {
        history[transaction].finish(objects[transaction]);
        transaction = -1;
    }
    travel = 0;
}
void GeometryLab::rejected(size_t index) {
    if (int(index) == selected && travel) {
        history[index].rejectTravel(travel > 0);
        travel = 0;
    }
}
static bool parseDimension(std::string_view text, float &out) {
    double scale = 1000., value = 0.;
    if (text.size() >= 2 && text.substr(text.size() - 2) == "cm") {
        text.remove_suffix(2);
        scale = 10.;
    }
    auto end = text.data() + text.size();
    auto parsed = std::from_chars(text.data(), end, value);
    if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value) || value * scale < 100. ||
        value * scale > 4000.)
        return false;
    out = float(std::round(value * scale) / 1000.);
    return true;
}
bool GeometryLab::enterSize(const char *text) {
    if(!developer || !axisAllowed(axis))return false;
    float metres;
    if (!parseDimension(text, metres))
        return false;
    if(objects[selected].spec.tool==EditTool::StretchAxis)metres=std::round(metres/step)*step;
    resizeAxis(metres, 0, false);
    return true;
}
glm::vec3 GeometryLab::face(int k, int sign) const {
    const auto &b = objects[selected].shape.collider();
    auto v = (b.lo + b.hi) * .5f;
    if (sign)
        v[k] = sign > 0 ? b.hi[k] : b.lo[k];
    return v;
}
int GeometryLab::faceSign(int k, glm::vec3 eye) const {
    const auto &o = objects[selected];
    return (glm::inverse(o.rotation) * (eye - o.position))[k] >= face(k, 0)[k] ? 1 : -1;
}
void GeometryLab::resizeAxis(float value, int fixedSign, bool snap) {
    auto &o = objects[selected];
    if(!axisAllowed(axis))return;
    auto d = o.shape.collider().dimensions();
    auto fixed = face(axis, fixedSign);
    float goal = sockets[o.socket].spec.dimensions[axis];
    d[axis] = snap && std::abs(goal - value) <= .005001f ? goal : glm::clamp(value, .1f, 4.f);
    if (o.shape.resize(d)) {
        o.position += o.rotation * (fixed - face(axis, fixedSign));
        o.moved = true;
    }
}
void GeometryLab::pullFace(float delta, bool snap) {
    resizeAxis(initialSize + (snap ? std::round(delta / step) * step : delta), -dragSign, snap);
}
bool GeometryLab::drag(Controls &input, glm::vec3 eye, glm::vec3 dir, bool click, int height, float fov) {
    if (!input.leftButton()) {
        dragSign = 0;
        return false;
    }
    auto &o = objects[selected];
    if (click && !dragSign) {
        float nearest = 1e20f;
        for (int k = 0; k < 3; ++k) {
            if(!axisAllowed(k))continue;
            int sign = faceSign(k, eye);
            auto point = o.position + o.rotation * face(k, sign);
            glm::vec3 basis(0);
            basis[k] = 1;
            auto unit = o.rotation * basis;
            float distance = glm::dot(point - eye, dir);
            if (distance <= 0 || distance >= nearest || std::abs(glm::dot(unit, dir)) > .999f)
                continue;
            if (glm::length(point - eye - dir * distance) >
                distance * 20.f * std::tan(glm::radians(fov * .5f)) / height)
                continue;
            nearest = distance;
            axis = k;
            dragOrigin = point;
            dragAxis = unit;
            dragSign = sign;
            initialSize = o.shape.collider().dimensions()[k];
        }
    }
    if (!dragSign)
        return false;
    // The closest point on the original handle axis gives an absolute distance in metres.
    auto offset = eye - dragOrigin;
    float c = glm::dot(dir, dragAxis), den = 1.f - c * c;
    if (den > .001f) {
        float distance = (glm::dot(offset, dragAxis) - c * glm::dot(offset, dir)) / den;
        if (click)
            initialDistance = distance;
        float delta = dragSign * (distance - initialDistance);
        pullFace(delta, !developer || !input.alt());
    }
    return true;
}
void GeometryLab::controls(Controls &input, glm::vec3 eye, glm::vec3 dir, bool interactive, bool dab,
                           ViewMode mode, int height, float fov) {
    lastView=mode;
    const bool toggle = input.pressed(Action::Edit), cycle = input.pressed(Action::Morph),
               tool = input.pressed(Action::Brush);
    const bool reset = input.pressed(Action::Reset);
    const float wheel = input.takeWheel();
    const bool axes[] = {input.pressed(Action::AxisX), input.pressed(Action::AxisY),
                         input.pressed(Action::AxisZ)};
    if (input.pressed(Action::Help) && interactive && !campaign)
        help = !help;
    if (!interactive || !input.captured()) {
        selected = -1;
        morphHeld = false;
        dragSign = 0;
        wheelResidual = 0;
        return;
    }
    entry = input.typing ? input.number : nullptr;
    if (editing() && input.confirmSize) {
        beginEdit();
        input.confirmSize = false;
        invalidEntry = !enterSize(input.number);
        if (invalidEntry) {
            input.typing = true;
            entry = input.number;
        }
        return;
    }
    if (input.typing)
        return;
    if (toggle) {
        if (editing()) {
            selected = -1;
            morphHeld = false;
            dragSign = 0;
            wheelResidual = 0;
            return;
        }
        selected = editableAim()?aimed:-1;
        if(selected<0 && (aimedSurface||pressTarget>=0) && (mode==ViewMode::Normal||mode==ViewMode::Wire))deniedTime=.8f;
        if(editing()){axis=objects[selected].spec.axis;objects[selected].seated=false;checkMatches=true;}
        brush = stroke = false;
    }
    if (!editing())
        return;
    if(!objects[selected].spec.modes.canInteract(mode)){selected=-1;return;}
    auto &o = objects[selected];
    if (input.ctrl() && (axes[1] || axes[2])) {
        history[selected].finish(o);
        transaction = -1;
        stroke = morphHeld = false;
        dragSign = 0;
        if (history[selected].travel(o, axes[1]))
            travel = axes[1] ? 1 : -1;
        return;
    }
    if(!developer){
        if(reset || (cycle && morphAllowed()) || (wheel && !morphAllowed())){
            history[selected].finish(o);beginEdit();
            if(reset){
                o.shape.reset();o.position=o.spec.position;o.rotation={1,0,0,0};o.moved=true;matchFlash=0;
            }else if(cycle && morphAllowed())cyclePuzzleShape();
            else{
                wheelResidual+=wheel;float ticks=std::trunc(wheelResidual);wheelResidual-=ticks;
                playerWheel(ticks);
            }
        }
        return;
    }
    if (!input.leftButton() && !input.rightButton())
        stroke = false;
    if (wheel || dab || reset || cycle || morphHeld || dragSign || (brush && input.rightButton())) {
        if (transaction == selected && !previewing(selected) && (wheel || reset || cycle))
            history[selected].finish(o);
        beginEdit();
    }
    for (int k = 0; k < 3; ++k)
        if (axes[k] && axisAllowed(k))
            axis = k;
    step = input.shift() ? .001f : input.ctrl() ? .1f : .01f;
    if (axisAllowed(axis) && !brush && drag(input, eye, dir, dab, height, fov))
        return;
    if (reset) {
        o.shape.reset();
        o.position = o.spec.position;
        o.rotation = glm::quat(1,0,0,0);
        o.moved = true;
        brush = stroke = false;
        return;
    }
    if (cycle && morphAllowed()) {
        morphHeld = true;
        morphTurned = false;
    }
    if (developer && morphHeld && input.held(Action::Morph) && wheel) {
        o.shape.setBlend(std::round((o.shape.blend() + wheel * (input.shift() ? .01f : .05f)) * 100) / 100);
        morphTurned = true;
        return;
    }
    if (morphHeld && !input.held(Action::Morph)) {
        if (!morphTurned)
            cyclePuzzleShape();
        morphHeld = false;
    }
    if (developer && tool)
        brush = !brush;
    if (developer && input.held(Action::Translate) && wheel != 0) {
        o.position[axis] += .05f * wheel;
        o.moved = true;
    } else if (brush) {
        sigma = glm::clamp(sigma + .01f * wheel, .01f, .8f);
        hasHit =
            o.shape.pick(glm::inverse(o.rotation) * (eye - o.position), glm::inverse(o.rotation) * dir, hit);
        if (!input.leftButton() && !input.rightButton())
            stroke = false;
        if (hasHit && (dab || ((input.leftButton() || input.rightButton()) &&
                               (!stroke || glm::distance(lastPoint, hit.point) > .25f * sigma)))) {
            o.shape.sculpt(hit, sigma, input.rightButton() ? -.02f : .02f);
            stroke = true;
            lastPoint = hit.point;
        }
    } else if (axisAllowed(axis) && wheel != 0) {
        wheelResidual += wheel;
        float ticks = developer && input.alt() ? wheelResidual : std::trunc(wheelResidual);
        wheelResidual -= ticks;
        if (ticks)
            resizeAxis(o.shape.collider().dimensions()[axis] + ticks * step, 0, !developer || !input.alt());
    }
}
bool GeometryLab::playerWheel(float ticks){
    if(!editing() || !ticks)return false;
    auto &o=objects[selected];auto tool=o.spec.tool;
    if(tool!=EditTool::Resize && tool!=EditTool::StretchAxis)return false;
    int k=tool==EditTool::Resize?0:o.spec.axis;
    auto dims=o.shape.collider().dimensions();
    float goal=sockets[o.socket].spec.dimensions[k],current=dims[k];
    // Once snapped, the next intentional tick can move away from the target.
    float value=glm::clamp(current+.05f*ticks,.1f,4.f);
    float band=tool==EditTool::Resize?.01001f:.02001f;
    if(std::abs(current-goal)>.00001f && (std::abs(value-goal)<=band || (current-goal)*(value-goal)<0)){
        value=goal;matchFlash=.8f;
    }
    if(tool==EditTool::Resize)dims=glm::vec3(value);else dims[k]=value;
    bool changed=o.shape.resize(dims);
    if(changed && campaign)++campaign->stats.reshapes;
    return changed;
}
void GeometryLab::cyclePuzzleShape(){
    if(!morphAllowed())return;
    auto &o=objects[selected];
    if(campaign)++campaign->stats.reshapes;
    o.shape.setShape(o.shape.targetShape()==Shape::Cube?sockets[o.socket].shape:Shape::Cube);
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
        if(campaign)preview.outline(o.node,campaign->allowsBody(o.spec.socket));
        if(o.reveal<1){o.reveal=glm::min(1.f,o.reveal+dt/.32f);}
        preview.reveal(o.node,o.reveal);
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
    if(campaign){
        preview.storyGhosts=true;preview.storyGhost=-1;
        for(auto &s:sockets)if(campaign->allowsBody(s.spec.name)){preview.storyGhost=int(s.mesh);break;}
    }
    preview.bridgeGhost=bridgePreview>=0?int(sockets[bridgePreview].mesh):-1;
    preview.placementGhost=previewSocket>=0?int(sockets[previewSocket].mesh):-1;
    for(auto &mount:props.mounts){
        bool mounted=props.signals[mount.signal]!=0;
        if(mounted==mount.mounted)continue;
        auto d=mounted?mount.offset:-mount.offset;
        preview.relocateProp(mount.root,glm::translate(mount.rest,mounted?mount.offset:glm::vec3(0)),d);
        mount.mounted=mounted;
    }
    for(auto &part:props.nodes){
        if(part.joint>=0 && part.appliedPhase!=props.joints[part.joint].phase){
            const auto &j=props.joints[part.joint];part.appliedPhase=j.phase;float t=j.eased();
            preview.setNodeLocal(part.node,glm::rotate(glm::translate(part.rest,j.slide*t),j.angle*t,j.axis));
        }
        if(part.signal>=0 || part.hide>=0)preview.setEnabled(part.node,
            (part.signal<0 || bool(props.signals[part.signal])==part.when) &&
            (part.hide<0 || !props.signals[part.hide] || (part.mount>=0 && props.signals[part.mount])));
    }
    for(auto &b:buttons)if(b.propControl>=0){
        const auto &c=props.controls[b.propControl];if(c.joint<0)continue;
        const auto &j=props.joints[c.joint];float t=j.eased();
        b.position=j.pivot+j.slide*t+glm::angleAxis(j.angle*t,j.axis)*(c.point-j.pivot);
    }
    if(checkMatches){
        evaluateSockets();
        for(auto &s:sockets)preview.socketState(s.mesh,s.spec.position,s.dimensionsMatched,s.spec.modes);
    }
    return bytes;
}
void GeometryLab::evaluateSockets(){
    for (auto &s : sockets) {
        const bool wasMatched=s.matched;
        bool fits = false;
        s.matched = false;
        for (auto &o : objects) {
            if (!s.spec.acceptAny && &s != &sockets[o.socket])
                continue;
            if(o.spec.tool==EditTool::None)continue;
            const auto &b = o.shape.collider();
            fits |= glm::all(glm::lessThanEqual(glm::abs(b.dimensions() - s.spec.dimensions),
                                                s.spec.tolerance + glm::vec3(.000001f)));
            if ((s.spec.requireUse && !o.seated) || b.transitioning || b.shape != s.shape ||
                glm::any(glm::greaterThan(b.maxBrushOffset, s.spec.tolerance)))
                continue;
            auto basis=glm::mat3_cast(o.rotation);auto local=b.dimensions();
            auto worldSize=glm::abs(basis[0])*local.x+glm::abs(basis[1])*local.y+glm::abs(basis[2])*local.z;
            if(b.shape==Shape::Sphere && !b.sculpted && glm::length(local-glm::vec3(local.x))<.0001f)worldSize=local;
            auto delta=glm::abs(worldSize-s.spec.dimensions);
            auto centers = glm::abs(o.position + o.rotation*((b.lo + b.hi) * .5f) - s.spec.position);
            if (glm::all(glm::lessThanEqual(delta, s.spec.tolerance)) &&
                glm::all(glm::lessThanEqual(centers + worldSize * .5f,
                                            s.spec.dimensions * .5f + s.spec.tolerance))) {
                s.matched = true;
                break;
            }
        }
        if (fits && !s.dimensionsMatched && onDimensionsMatched)
            onDimensionsMatched(s.spec);
        s.dimensionsMatched = fits;
        if(s.matched!=wasMatched)events.emit(s.matched?"SOCKET_MATCHED":"SOCKET_RELEASED",s.spec.output,s.matched);
        if(s.spec.output>=0){
            bool active=s.matched && (s.spec.prerequisite<0 || props.signals[s.spec.prerequisite]);
            if(active!=bool(props.signals[s.spec.output])){
                props.signals[s.spec.output]=active;
                events.emit("SOCKET_POWER",s.spec.output,active);
            }
        }
    }
    checkMatches = false;
}
const char *GeometryLab::toolHint() const{
    if(!developer)return morphAllowed()?"M change shape   F done":objects[selected].spec.tool==EditTool::StretchAxis?
        "Wheel stretch   F done":"Wheel scale   F done";
    if(enteringSize())return "Enter apply   Esc cancel";
    if(brushing())return "Click sculpt   Wheel radius   F done";
    if(morphAllowed())return "M change shape   F done";
    if(objects[selected].spec.tool==EditTool::StretchAxis)return "Drag to stretch   Wheel step   F done";
    return "Drag a handle   Wheel resize   F done";
}
const char *GeometryLab::toolHelp() const{
    if(!developer)return editing()?toolHint():"F reshape   E use";
    if(!editing())return "F reshape a marked object   E use   H close";
    if(morphAllowed())return "M change shape   Backspace reset   H close";
    if(objects[selected].spec.tool==EditTool::StretchAxis)return "Wheel stretch   Enter exact length   H close";
    return "Select a handle   Enter exact size   H close";
}
void GeometryLab::hud(char *text, size_t length) const {
    if (!editing()) {
        text[0] = 0;
        return;
    }
    auto &o = objects[selected];
    if(!developer){
        const auto &target=sockets[o.socket];
        if(morphAllowed())std::snprintf(text,length,"%s   %s",o.spec.name.c_str(),shapeNames[int(o.shape.targetShape())]);
        else{
            const int k=o.spec.axis;
            std::snprintf(text,length,"%s   %.2f / %.2f m   %s",o.spec.name.c_str(),o.shape.collider().dimensions()[k],
                          target.spec.dimensions[k],std::abs(o.shape.collider().dimensions()[k]-target.spec.dimensions[k])<.0001f?"MATCHED":"");
        }
        return;
    }
    if (entry) {
        std::snprintf(text, length, "%c size in m or cm   %s_\n%sEnter apply   Esc cancel", "XYZ"[axis],
                      entry, invalidEntry ? "Range 0.100 to 4.000 m. " : "");
        return;
    }
    auto d = o.shape.collider().dimensions();
    const auto &s = sockets[o.socket];
    auto required = s.spec.dimensions;
    if (brush) {
        std::snprintf(text, length, "%s   Brush radius %.0f cm", o.spec.name.c_str(), sigma * 100);
        return;
    }
    if(morphAllowed()){
        std::snprintf(text,length,"%s\\n%s  >  %s%s",o.spec.name.c_str(),shapeNames[int(o.shape.targetShape())],
                      shapeNames[int(s.shape)],s.matched?"   Seated":"");
    }else{
        std::snprintf(text,length,"%s\\n%c %.3f m   Goal %.3f m%s",o.spec.name.c_str(),"XYZ"[axis],
                      d[axis],required[axis],s.matched?"   Seated":"");
    }
}
} // namespace rs
