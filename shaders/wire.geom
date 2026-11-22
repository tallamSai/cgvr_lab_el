#version 450 core
layout(triangles) in;
layout(triangle_strip,max_vertices=3) out;
layout(location=2) in vec2 texcoord[];
layout(location=0) noperspective out vec3 bary;
layout(location=2) out vec2 uv;
void main(){
    for(int i=0;i<3;++i){
        gl_Position=gl_in[i].gl_Position;
        bary=vec3(0); bary[i]=1.; uv=texcoord[i];
        EmitVertex();
    }
    EndPrimitive();
}
