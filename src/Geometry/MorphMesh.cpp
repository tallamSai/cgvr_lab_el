#include "Geometry/MorphMesh.hpp"
#include <cmath>
#include <stdexcept>
namespace rs {
MorphMesh::MorphMesh(glm::vec3 size) : initialSize(size) {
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
}
void MorphMesh::reset(){ std::copy(original.begin(),original.end(),mesh.vertices.begin()); }
}
