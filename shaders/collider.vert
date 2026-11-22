#version 450 core
layout(location=0) in vec3 point;layout(location=0) uniform mat4 vp;void main(){gl_Position=vp*vec4(point,1);}
