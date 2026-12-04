#include "Levels/Level.hpp"
#include <map>
#include <set>
#include "Assets/Import.hpp"
#include <nlohmann/json.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <windows.h>
#include <fstream>
#include <stdexcept>
namespace rs {
fs::path resourceRoot() {
    std::wstring executable(32768, L'\0');
    auto len = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (!len || len == executable.size())
        throw std::runtime_error("Cannot resolve executable path");
    executable.resize(len);
    for (auto p = fs::path(executable).parent_path();; p = p.parent_path()) {
        if (fs::is_directory(p / "shaders") && fs::is_directory(p / "assets"))
            return p;
        if (p == p.root_path())
            break;
    }
    throw std::runtime_error("Place assets and shaders beside the executable or in its project tree");
}
static Scene load(const fs::path &assets, const fs::path &level,bool viewer,bool developer=false) {
    std::ifstream input(level);
    if (!input)
        throw std::runtime_error("Cannot open level: " + level.string());
    nlohmann::json j;
    input >> j;
    if(j.contains("extends")){
        nlohmann::json base;
        std::ifstream(level.parent_path()/j.at("extends").get<std::string>())>>base;
        base.merge_patch(j);j=std::move(base);
    }
    if(viewer){
        for(auto key:{"models","colliders","strips","sockets","manipulables"})j[key]=nlohmann::json::array();
        j.erase("glass");
        std::set<std::string> ids;
        auto gallery=nlohmann::json::array();
        for(auto item:j.at("props"))if(ids.insert(item.at("id").get<std::string>()).second){
            item["position"]={0,0,0};gallery.push_back(item);
        }
        j["props"]=gallery;
        j["lights"]=nlohmann::json::parse(R"([{"type":"point","position":[-2,3,3],"color":[0.85,0.94,1],"intensity":54,"range":15,"shadow":true},{"type":"point","position":[2,2,-2],"color":[1,0.77,0.53],"intensity":35,"range":14},{"type":"directional","position":[0,3,2],"color":[1,1,1],"intensity":1.3,"range":1,"direction":[-0.3,-0.6,-1]}])");
    }
    Scene scene;
    Import loader;
    auto v = [](const nlohmann::json &a) {
        auto f = a.get<std::array<float, 3>>();
        return glm::vec3(f[0], f[1], f[2]);
    };
    if(j.contains("playBounds")){
        scene.worldMin=v(j["playBounds"].at("min"));scene.worldMax=v(j["playBounds"].at("max"));
        if(glm::any(glm::greaterThanEqual(scene.worldMin,scene.worldMax)))throw std::runtime_error("Invalid play bounds");
    }
    if(j.contains("traversal")){
        const auto &t=j.at("traversal"), &gate=t.at("exit");auto &out=scene.traversal;
        out.centre=v(gate.at("center"));out.radii={gate.at("radii").at(0).get<float>(),gate.at("radii").at(1).get<float>()};
        out.enterEvent=gate.at("event");out.power=scene.props.slot(gate.at("requires"));
        out.fallY=t.at("fallY");scene.lighting.aperture=out.centre;scene.lighting.apertureRadii=out.radii;
        for(const auto &zone:t.at("platforms"))out.platforms.push_back({v(zone.at("min")),v(zone.at("max")),v(zone.at("spawn"))});
        if(out.platforms.empty() || glm::any(glm::lessThanEqual(out.radii,glm::vec2(0))))throw std::runtime_error("Invalid chamber traversal");
    }
    scene.cameraPitch=glm::clamp(j.value("cameraPitch",0.f),-89.f,89.f);
    scene.camera = v(j.at("camera"));
    auto placement = [&](const nlohmann::json &item) {
        glm::mat4 m = glm::translate(glm::mat4(1), v(item.at("position")));
        if (item.contains("rotation")) {
            auto r = glm::radians(v(item["rotation"]));
            m = glm::rotate(m, r.z, {0, 0, 1});
            m = glm::rotate(m, r.y, {0, 1, 0});
            m = glm::rotate(m, r.x, {1, 0, 0});
        }
        if (item.contains("scale"))
            m = glm::scale(m, v(item.at("scale")));
        return m;
    };
    auto modeFields = [](const auto &item, ModeVisibility m) {
        if(item.contains("visibleIn")){
            m.allowed.fill(false);
            for(const auto &key:item.at("visibleIn")){
                auto it=std::find(modeNames.begin(),modeNames.end(),key.get<std::string>());
                if(it==modeNames.end())throw std::runtime_error("Unknown visibleIn mode");
                m.allowed[size_t(it-modeNames.begin())]=true;
            }
        }
        m.xrayReveal=item.value("xrayReveal",m.xrayReveal);
        m.temperature = item.value("temperature", m.temperature);
        m.xrayHidden = item.value("xrayHidden", m.xrayHidden);
        m.xrayTransparent = item.value("xrayTransparent", m.xrayTransparent);
        m.wireOnly = item.value("wireOnly", m.wireOnly);
        m.depthOnly = item.value("depthOnly", m.depthOnly);
        if (int(m.wireOnly) + int(m.depthOnly) + int(m.xrayHidden) > 1)
            throw std::runtime_error("Conflicting exclusive view modes on level entity");
        if (item.contains("interactable"))
            for (size_t k = 0; k < modeNames.size(); ++k)
                m.interactable[k] = item.at("interactable").value(modeNames[k], m.interactable[k]);
        return m;
    };
    for (const auto &item : j.at("models")) {
        if(item.value("devOnly",false) && !developer)continue;
        const auto first = scene.nodes.size();
        loader.append(scene, assets / fs::u8path(item.at("file").get<std::string>()), placement(item),
                      item.at("name"));
        scene.nodes[first].pressable = item.value("pressable", false);
        const auto end = scene.nodes.size();
        const auto modes = modeFields(item, {});
        for (auto i = first; i < end; ++i) {
            scene.nodes[i].drawDistance=item.value("drawDistance",0.f);
            scene.nodes[i].staticBatch = item.value("staticBatch", false);
            scene.nodes[i].modes = modes;
        }
        for (const auto &instance : item.value("instances", nlohmann::json::array())) {
        if(instance.value("devOnly",false) && !developer)continue;
            // Duplicate placements reference the original mesh/material indices.
            const auto newRoot = scene.nodes.size();
            for (auto i = first; i < end; ++i) {
                Node n = scene.nodes[i];
                n.modes = modeFields(instance, modes);
                if (i == first)
                    n.world = n.local = placement(instance);
                else {
                    n.parent = int(newRoot + (size_t(n.parent) - first));
                    n.world = scene.nodes[n.parent].world * n.local;
                }
                scene.nodes.push_back(std::move(n));
            }
        }
    }
    // Prop geometry, joints, control points and collision volumes share the authored metre origin.
    // Cabinets share immutable mesh/material indices; each placement keeps its own joints and modes.
    std::map<fs::path,std::pair<size_t,size_t>> importedProps;
    for(const auto &item:j.value("props",nlohmann::json::array())){
        const std::string id=item.at("id"),name=item.at("name");
        const auto origin=v(item.at("position"));
        nlohmann::json desc;std::ifstream(assets/"props"/(id+".json"))>>desc;
        auto slot=[&](std::string key){
            if(!key.empty() && key.front()=='@')key=name+key;
            return scene.props.slot(key);
        };
        const int hide=viewer?-1:slot(item.value("hideAfter",std::string{}));
        const int mount=viewer?-1:slot(item.value("mountWhen",std::string{}));
        glm::vec3 offset=mount<0?glm::vec3(0):v(item.at("mountAt"))-origin;
        std::map<std::string,int> joints;
        for(const auto &[part,fields]:desc.at("parts").items()){
            if(!fields.contains("drive"))continue;
            joints[part]=int(scene.props.joints.size());
            scene.props.joints.push_back({slot(fields.at("drive")),origin+v(fields.at("pivot")),
                fields.contains("axis")?v(fields["axis"]):glm::vec3(0,1,0),glm::radians(fields.value("angle",0.f)),0.f,fields.contains("slide")?v(fields.at("slide")):glm::vec3(0)});
        }
        auto policy=modeFields(item,{});
        int group=-1;
        if(j.contains("extends")){
        nlohmann::json base;
        std::ifstream(level.parent_path()/j.at("extends").get<std::string>())>>base;
        base.merge_patch(j);j=std::move(base);
    }
    if(viewer){group=int(scene.viewItems.size());scene.viewItems.push_back({id});}
        for(int lod=0;lod<3;++lod){
            size_t first=scene.nodes.size();
            const auto path=assets/"props"/(id+"."+std::to_string(lod)+".glb");
            const auto placementMatrix=glm::translate(glm::mat4(1),origin);
            auto cached=importedProps.find(path);
            if(cached==importedProps.end()){
                loader.append(scene,path,placementMatrix,name);
                importedProps.emplace(path,std::make_pair(first,scene.nodes.size()));
            }else{
                auto [begin,end]=cached->second;
                for(size_t k=begin;k<end;++k){
                    Node copy=scene.nodes[k];
                    if(k==begin){copy.name=name;copy.local=copy.world=placementMatrix;}
                    else{
                        copy.parent=int(first+(size_t(copy.parent)-begin));
                        copy.world=scene.nodes[copy.parent].world*copy.local;
                    }
                    scene.nodes.push_back(std::move(copy));
                }
            }
            if(mount>=0)scene.props.mounts.push_back({first,placementMatrix,offset,mount});
            for(size_t n=first;n<scene.nodes.size();++n){
                auto &node=scene.nodes[n];node.lod=lod;node.lodOrigin=origin;node.viewerGroup=group;
                node.lodRadius=item.value("lodRadius",1.f);node.modes=policy;
                if(!desc.at("parts").contains(node.name))continue;
                const auto &part=desc.at("parts").at(node.name);
                node.modes=modeFields(part,policy);
                int signal=slot(part.value("signal",std::string{})),joint=joints.count(node.name)?joints.at(node.name):-1;
                bool when=part.value("when",true);
                node.enabled=signal<0 || !when;
                if(signal>=0 || joint>=0 || hide>=0)scene.props.nodes.push_back({n,node.local,joint,signal,when,hide,mount});
            }
        }
        const auto firstCollider=scene.colliders.size();
        for(const auto &box:desc.at("colliders")){
            StaticCollider c;c.hide=hide;c.mount=mount;c.mountOffset=offset;c.name=name;c.center=origin+v(box.at("center"));
            if(box.contains("points")){for(const auto &pt:box.at("points"))c.hull.push_back(v(pt));}
            else c.size=v(box.at("size"));
            std::string part=box.at("part");if(joints.count(part))c.joint=joints.at(part);
            scene.colliders.push_back(c);
        }
        const auto controls=item.value("controls",nlohmann::json::array());
        int sequence=-1;
        if(item.contains("sequenceOutput")){
            sequence=int(scene.props.sequences.size());
            scene.props.sequences.push_back({slot(item.at("sequenceOutput")),int(controls.size()),1,slot(item.value("faultSignal",std::string{}))});
        }
        std::set<int> orders;
        for(const auto &ctrl:controls){
            const int order=ctrl.value("order",0);
            if(sequence>=0 && (order<1 || order>int(controls.size()) || !orders.insert(order).second))
                throw std::runtime_error("Invalid switch order in "+name);
            auto m=modeFields(ctrl,policy);if(!ctrl.contains("interactable"))m.interactable.fill(true);
            auto part=ctrl.value("part",std::string{});
            scene.props.controls.push_back({origin+v(ctrl.at("point")),m,slot(ctrl.at("signal")),
                order,joints.count(part)?joints.at(part):-1,sequence});
            if(ctrl.value("useOnSurface",false)){
                for(size_t k=firstCollider;k<scene.colliders.size();++k){
                    auto &c=scene.colliders[k];
                    if(c.useControl>=0)throw std::runtime_error("Ambiguous surface interaction on "+name);
                    c.useControl=int(scene.props.controls.size())-1;
                }
            }
            auto &action=scene.props.controls.back();
            const std::string verb=ctrl.value("verb",std::string("Press"));
            if(verb=="Open")action.verb=UseVerb::Open;
            else if(verb=="Take")action.verb=UseVerb::Take;
            else if(verb=="Insert")action.verb=UseVerb::Insert;
            else if(verb=="Use")action.verb=UseVerb::Use;
            else if(verb!="Press")throw std::runtime_error("Unknown interaction verb "+verb);
            action.hideAfter=slot(ctrl.value("hideAfter",std::string{}));
            action.needs=slot(ctrl.value("needs",std::string{}));
            action.grant=slot(ctrl.value("grant",std::string{}));
            action.consume=slot(ctrl.value("consume",std::string{}));
            action.hint=slot(ctrl.value("hintSignal",std::string{}));
            action.hintText=ctrl.value("hintText",std::string{});
            action.showWhen=slot(ctrl.value("showWhen",std::string{}));
            action.subject=ctrl.value("subject",std::string{});
            action.event=ctrl.value("event",std::string{});
            action.latched=ctrl.value("latched",false);
        }
    }
    auto &rig = scene.lighting;
    if (j.contains("glass")) {
        const auto &g = j.at("glass");
        rig.pane = {v(g.at("center")), glm::radians(g.at("yaw").get<float>())};
        rig.glass = {g.at("width").get<float>() * .5f, g.at("height").get<float>() * .5f,
                     g.at("thickness").get<float>(), g.at("roughness").get<float>()};
    }
    if(j.contains("look")){
        auto &l=j.at("look");auto &d=rig.look;
        auto window=l.at("window").get<std::string>();
        d.window=window=="rain_city"?1:window=="furnace"?2:3;
        d.grade=v(l.at("grade"));d.emission=v(l.at("emissivePalette"));d.surface=v(l.at("surfacePalette"));
        d.bloom=v(l.at("bloomColour"));d.exposure=l.at("exposureBias");d.fog=l.at("fog");
        d.grain=l.at("grain");d.vignette=l.at("vignetteAspect");d.shimmer=l.at("shimmer");
        for(auto &src:l.at("emitter")){
            auto &out=d.sources.at(d.emitters++);auto kind=src.at("kind").get<std::string>();
            out.kind=kind=="steam"?1:kind=="sparks"?2:0;out.center=v(src.at("center"));
            out.extent=v(src.at("extent"));out.tint=v(src.at("tint"));out.count=std::clamp(src.at("count").get<int>(),0,256);
        }
        j["probe"]=l.at("reflectionProbe");
    }
    if (j.contains("probe")) {
        const auto &p = j.at("probe");
        rig.boxMin = v(p.at("min"));
        rig.boxMax = v(p.at("max"));
        rig.probe = v(p.at("position"));
        rig.environment = p.at("environment");
    }
    for (const auto &light : j.value("lights", nlohmann::json::array())) {
        if (rig.count == 64)
            throw std::runtime_error("Room exceeds 64 lights");
        const int i = rig.count++;
        auto &l = rig.lights[i];
        if(light.value("aperture",false))rig.apertureLight=i;
        std::string type = light.at("type");
        int kind = type == "point" ? 0 : type == "spot" ? 1 : type == "directional" ? 2 : -1;
        if (kind < 0)
            throw std::runtime_error("Unknown light type " + type);
        l.positionRange = {v(light.at("position")), light.at("range").get<float>()};
        l.colorIntensity = {v(light.at("color")), light.at("intensity").get<float>()};
        auto dir = light.contains("direction") ? v(light.at("direction")) : glm::vec3(0, -1, 0);
        l.directionType = {glm::normalize(dir), float(kind)};
        l.cone = {cos(glm::radians(light.value("inner", 27.f))),
                  cos(glm::radians(light.value("outer", 38.f))), 0, 0};
        if (light.value("shadow", false)) {
            if (kind == 0)
                rig.point = i;
            if (kind == 1) {
                if(rig.spot<0)rig.spot=i;
                else if(rig.auxiliaryCount<int(rig.auxiliarySpots.size())){
                    l.cone.z=float(rig.auxiliaryCount+1);
                    rig.auxiliarySpots[rig.auxiliaryCount++]=i;
                }else throw std::runtime_error("At most four shadowed spots per room");
            }
        }
    }
    for (const auto &strip : j.value("strips", nlohmann::json::array())) {
        Mesh m;
        m.material = scene.materials.size();
        Material mat;
        mat.emission = v(strip.at("radiance"));
        mat.doubleSided = true;
        scene.materials.push_back(mat);
        auto center = v(strip.at("center"));
        auto size = strip.at("size");
        for (int i = 0; i < 4; ++i) {
            Vertex vert;
            vert.position = center + glm::vec3(i & 1 ? 0.5f : -0.5f, 0, i & 2 ? 0.5f : -0.5f) *
                                         glm::vec3(size[0].get<float>(), 0, size[1].get<float>());
            vert.normal = {0, -1, 0};
            m.vertices.push_back(vert);
        }
        m.indices = {0, 1, 2, 2, 1, 3};
        Node node;
        node.name = strip.at("name");
        node.modes = modeFields(strip, {});
        node.meshes.push_back(scene.meshes.size());
        scene.meshes.push_back(std::move(m));
        scene.nodes.push_back(std::move(node));
    }
    ModeVisibility editableDefaults;editableDefaults.interactable.fill(true);
    for(const auto &item:j.value("manipulables",nlohmann::json::array())){
        if(item.value("devOnly",false) && !developer)continue;
        scene.editables.push_back({item.at("name"),item.at("socket"),v(item.at("position")),v(item.at("dimensions")),item.value("density",160.f),modeFields(item,editableDefaults)});
        auto &spec=scene.editables.back();
        if(item.contains("editTools")){
            auto tool=item.at("editTools");
            if(tool=="resize")spec.tool=EditTool::Resize;
            else if(tool=="morph")spec.tool=EditTool::Morph;
            else if(tool=="stretchAxis"){
                spec.tool=EditTool::StretchAxis;
                const std::string axis=item.at("stretchAxis");
                if(axis.size()!=1 || axis[0]<'x' || axis[0]>'z')throw std::runtime_error("Invalid stretchAxis");
                spec.axis=axis[0]-'x';
            }
            else throw std::runtime_error("Unknown editTools on "+spec.name);
        }
    }
    for(const auto &item:j.value("sockets",nlohmann::json::array())){
        auto tol = item.value("tolerance", nlohmann::json(.002f));
        auto tolerance=tol.is_number()?glm::vec3(tol.get<float>()):v(tol);
        if(glm::any(glm::lessThan(tolerance,glm::vec3(0))))throw std::runtime_error("Negative socket tolerance");
        scene.sockets.push_back({item.at("name"),item.at("shape"),v(item.at("position")),v(item.at("dimensions")),tolerance,modeFields(item,editableDefaults),item.value("acceptAny",false),scene.props.slot(item.value("requires",std::string{})),scene.props.slot(item.at("name")),item.value("requireUse",false)});
    }
    for(const auto &item:j.value("colliders",nlohmann::json::array())){
        if(item.value("devOnly",false) && !developer)continue;
        StaticCollider c;c.name=item.at("name");c.center=v(item.at("center"));
        if(item.contains("points")){for(const auto &pt:item.at("points"))c.hull.push_back(v(pt));}
        else c.size=v(item.at("size"));
        scene.colliders.push_back(std::move(c));
    }
    return scene;
}
Scene loadLevel(const fs::path &assets,const fs::path &level,bool developer){return load(assets,level,false,developer);}
Scene loadPropStudio(const fs::path &assets){return load(assets,assets/"levels/foundation.json",true);}
} // namespace rs
