#include "Geometry/MorphMesh.hpp"
#include <cmath>
#include <stdexcept>
namespace rs {
MorphMesh::MorphMesh(glm::vec3 size) : initialSize(size), size(size) {
    if (!glm::all(glm::greaterThan(size,glm::vec3(0)))) throw std::invalid_argument("Invalid morph dimensions");
    // Each face owns UV vertices. Its signed basis has cross(U,V) == outward normal.
    const glm::vec3 u[]={{0,0,-1},{0,0,1},{1,0,0},{1,0,0},{1,0,0},{-1,0,0}};
    const glm::vec3 v[]={{0,1,0},{0,1,0},{0,0,-1},{0,0,1},{0,1,0},{0,1,0}};
    for(int f=0;f<6;++f){
        auto normal=glm::cross(u[f],v[f]);
        for(int j=0;j<row;++j) for(int i=0;i<row;++i){
            glm::vec2 uv(float(i)/cells,float(j)/cells);
            auto cube=normal+(2*uv.x-1)*u[f]+(2*uv.y-1)*v[f];
            // Map concentric square contours onto disks on the two cylinder caps.
            glm::vec2 xz(cube.x,cube.z);
            if(glm::dot(xz,xz)>0.f) xz=glm::normalize(xz)*std::max(std::abs(cube.x),std::abs(cube.z));
            targets.push_back({cube*.5f,glm::normalize(cube)*.5f,glm::vec3(xz.x,cube.y,xz.y)*.5f});
            Vertex vert;
            vert.position=cube*.5f*size; vert.normal=normal; vert.tangent={u[f],1};
            vert.uv[0]=vert.uv[1]=uv;
            mesh.vertices.push_back(vert);
            if(i<cells && j<cells){
                unsigned a=f*faceSize+j*row+i;
                mesh.indices.insert(mesh.indices.end(),{a,a+1,a+row,a+1,a+row+1,a+row});
            }
        }
    }
    original=mesh.vertices;
    offsets.resize(original.size(),glm::vec3(0));
    uploaded();
}
void MorphMesh::changed(size_t i){
    firstDirty=std::min(firstDirty,i); endDirty=std::max(endDirty,i+1);
}
void MorphMesh::evaluate(){
    for(size_t i=0;i<original.size();++i){
        const auto &t=targets[i];
        glm::vec3 p=size*(weights.x*t[0]+weights.y*t[1]+weights.z*t[2]+offsets[i]);
        if(p!=mesh.vertices[i].position){ mesh.vertices[i].position=p; changed(i); }
    }
}
void MorphMesh::reset(){
    std::copy(original.begin(),original.end(),mesh.vertices.begin());
    std::fill(offsets.begin(),offsets.end(),glm::vec3(0));
    size=initialSize; weights=startWeights={1,0,0}; target=Shape::Cube; phase=1;
    firstDirty=0; endDirty=original.size();
}
void MorphMesh::stretch(int axis,float metres){
    size[axis]=glm::clamp(size[axis]+metres,.10f,4.f); evaluate();
}
void MorphMesh::setShape(Shape shape){
    target=shape; startWeights=weights; phase=0;
}
void MorphMesh::cycle(){setShape(Shape((int(target)+1)%3));}
bool MorphMesh::advance(float seconds){
    if(!animating())return false;
    phase=std::min(1.f,phase+seconds/.48f);
    auto end=glm::vec3(0); end[int(target)]=1;
    weights=glm::mix(startWeights,end,phase*phase*(3.f-2.f*phase));
    evaluate(); return true;
}
bool MorphMesh::brushRay(glm::vec3 origin,glm::vec3 dir,float sigma,float amount){
    // Exact closest two-sided triangle hit keeps the brush on curved and previously bulged surfaces.
    float nearest=1e20f; glm::vec3 normal{};
    for(size_t i=0;i<mesh.indices.size();i+=3){
        auto a=mesh.vertices[mesh.indices[i]].position;
        auto u=mesh.vertices[mesh.indices[i+1]].position-a, v=mesh.vertices[mesh.indices[i+2]].position-a;
        auto h=glm::cross(dir,v); float det=glm::dot(u,h);
        if(std::abs(det)<1e-9f)continue;
        auto delta=origin-a, q=glm::cross(delta,u);
        float s=glm::dot(delta,h)/det,t=glm::dot(dir,q)/det,dist=glm::dot(v,q)/det;
        if(s<0 || t<0 || s+t>1 || dist<0 || dist>=nearest)continue;
        nearest=dist; normal=glm::normalize(glm::cross(u,v));
    }
    if(nearest==1e20f)return false;
    auto hit=origin+dir*nearest;
    for(size_t i=0;i<original.size();++i){
        auto d=mesh.vertices[i].position-hit;
        float r2=glm::dot(d,d)/(sigma*sigma);
        if(r2>18.f)continue;
        auto shift=amount*std::exp(-.5f*r2)*normal;
        offsets[i]+=shift/size; mesh.vertices[i].position+=shift; changed(i);
    }
    return true;
}
}
