#include "Geometry/GeometryLab.hpp"
#include "Core/Controls.hpp"
#include "Renderer/Preview.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <cstdio>
namespace rs {
void GeometryLab::load(Scene &scene){
    for(auto &spec:scene.editables){
        Editable object{spec,MorphMesh(spec.size),scene.meshes.size(),scene.nodes.size()};
        Mesh mesh=object.shape.geometry();
        mesh.deformable=true; mesh.material=scene.materials.size();
        Material material; material.base={.15f,.42f,.51f,1}; material.metallic=.38f; material.roughness=.36f;
        scene.materials.push_back(material);
        Node node;node.name=spec.name;node.local=node.world=glm::translate(glm::mat4(1),spec.position);
        node.modes.interactable.fill(true); node.meshes.push_back(object.mesh);
        scene.meshes.push_back(std::move(mesh)); scene.nodes.push_back(std::move(node));
        objects.push_back(std::move(object));
    }
}
void GeometryLab::controls(Controls &input,glm::vec3 eye,glm::vec3 dir,bool interactive){
    const bool toggle=input.pressed(Action::Edit), cycle=input.pressed(Action::Morph), tool=input.pressed(Action::Brush);
    const bool reset=input.pressed(Action::Reset),dab=input.brushPressed();
    const float wheel=input.takeWheel();
    const bool axes[]={input.pressed(Action::AxisX),input.pressed(Action::AxisY),input.pressed(Action::AxisZ)};
    if(!interactive || !input.captured()){selected=-1;return;}
    if(toggle){
        if(editing()){selected=-1;return;}
        float best=8.f;
        for(int i=0;i<int(objects.size());++i){
            auto &o=objects[i]; float t=o.shape.collider().rayDistance(eye-o.spec.position,dir);
            if(t>=0 && t<best){best=t;selected=i;}
        }
        brush=false;
    }
    if(!editing())return;
    auto &o=objects[selected];
    for(int k=0;k<3;++k)if(axes[k])axis=k;
    if(reset){o.shape.reset();return;}
    if(cycle)o.shape.cycle();
    if(tool)brush=!brush;
    if(brush){
        sigma=glm::clamp(sigma+.02f*wheel,.04f,.8f);
        if(dab)o.shape.brushRay(eye-o.spec.position,dir,sigma,.045f);
    } else if(wheel!=0)o.shape.stretch(axis,.05f*wheel);
}
void GeometryLab::update(Preview &preview,float dt){
    for(auto &o:objects){
        o.shape.advance(dt);
        preview.uploadDeformation(o.mesh,o.shape);
    }
}
void GeometryLab::hud(char *text,size_t length) const{
    if(!editing()){text[0]=0;return;}
    auto &o=objects[selected];auto d=o.shape.collider().dimensions();
    std::snprintf(text,length,"%s | %s\nCurrent  %.2f x %.2f x %.2f m\nAxis %c   Brush %s   Sigma %.2f m",
        o.spec.name.c_str(),shapeNames[int(o.shape.targetShape())],d.x,d.y,d.z,"XYZ"[axis],brush?"on":"off",sigma);
}
}
