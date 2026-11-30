#version 450 core
layout(location=0) uniform mat4 vp;
layout(location=4) uniform vec3 centre;
layout(location=5) uniform vec2 radius;
out vec2 disk;
void main(){
    disk=vec2(gl_VertexID&1,gl_VertexID>>1)*2.-1.;
    gl_Position=vp*vec4(centre+vec3(radius*disk,0),1);
}