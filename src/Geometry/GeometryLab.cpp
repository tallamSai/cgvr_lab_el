#include "Geometry/GeometryLab.hpp"
#include "Core/Controls.hpp"
#include "Renderer/Preview.hpp"
#include <algorithm>
#include <cstdio>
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
        objects.push_back(std::move(object));
    }
}
bool parseDimension(std::string_view text,float &out){
    double scale=1000.,value=0.;
    if(text.size()>=2 && text.substr(text.size()-2)=="cm"){text.remove_suffix(2);scale=10.;}
    auto end=text.data()+text.size();
    auto parsed=std::from_chars(text.data(),end,value);
    if(parsed.ec!=std::errc{} || parsed.ptr!=end || !std::isfinite(value) || value*scale<100. || value*scale>4000.)return false;
    out=float(std::round(value*scale)/1000.);
    return true;
}
glm::vec3 GeometryLab::anchorPoint() const{
    const auto &o=objects[selected];
    const auto &b=o.shape.collider();
    auto p=(b.lo+b.hi)*.5f;
    if(anchor)p[axis]=anchor==1?b.lo[axis]:b.hi[axis];
    return p;
}
bool GeometryLab::resizeSelected(float metres){
    auto &o=objects[selected];
    auto d=o.shape.collider().dimensions();
    d[axis]=metres;
    auto fixed=anchorPoint();
    if(!o.shape.resize(d))return false;
    o.position+=o.rotation*(fixed-anchorPoint());
    o.moved=true;
    return true;
}
void GeometryLab::controls(Controls &input, glm::vec3 eye, glm::vec3 dir, bool interactive,bool dab,ViewMode mode) {
    const bool toggle = input.pressed(Action::Edit), cycle = input.pressed(Action::Morph),
               tool = input.pressed(Action::Brush);
    const bool reset = input.pressed(Action::Reset);
    const float wheel = input.takeWheel();
    const bool axes[] = {input.pressed(Action::AxisX), input.pressed(Action::AxisY),
                         input.pressed(Action::AxisZ)};
    if (!interactive || !input.captured()) {
        selected = -1;
        return;
    }
    entry=input.typing?input.number:nullptr;
    if(editing() && input.confirmSize){
        input.confirmSize=false;
        float metres;
        invalidEntry=!parseDimension(input.number,metres);
        if(invalidEntry){input.typing=true;entry=input.number;}
        else resizeSelected(metres);
        return;
    }
    if(input.typing)return;
    if (toggle) {
        if (editing()) {
            selected = -1;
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
        brush = false;
        input.pressed(Action::Left);
    }
    if (!editing())
        return;
    if(!objects[selected].spec.modes.canInteract(mode)){selected=-1;return;}
    auto &o = objects[selected];
    for (int k = 0; k < 3; ++k)
        if (axes[k])
            axis = k;
    if(input.pressed(Action::Left))anchor=(anchor+1)%3;
    step=input.shift()?.001f:input.ctrl()?.100f:.010f;
    if (reset) {
        o.shape.reset();
        o.position = o.spec.position;
        o.rotation = glm::quat(1,0,0,0);
        o.moved = true;
        brush = false;
        return;
    }
    if (cycle)
        o.shape.cycle();
    if (tool)
        brush = !brush;
    if (input.held(Action::Translate) && wheel != 0) {
        o.position[axis] += .05f * wheel;
        o.moved = true;
    } else if (brush) {
        sigma = glm::clamp(sigma + .02f * wheel, .04f, .8f);
        if (dab)
            o.shape.brushRay(glm::inverse(o.rotation)*(eye-o.position),glm::inverse(o.rotation)*dir, sigma, .045f);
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
            const auto &b = o.shape.collider();
            if (b.transitioning || b.shape != s.shape ||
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
                  "%s   Step %.0f mm",
                  o.spec.name.c_str(), shapeNames[int(o.shape.targetShape())], d.x, d.y, d.z,
                  shapeNames[int(s.shape)], required.x, required.y, required.z,
                  s.matched ? "MATCHED" : "open", "XYZ"[axis], brush ? "on" : "off", step*1000.f);
}
} // namespace rs
