#version 450 core
layout(location=0) in vec3 position;
layout(location=3) in vec2 uv0;layout(location=4) in vec2 uv1;
layout(location=0) uniform mat4 vp;layout(location=4) uniform mat4 model;
out vec3 world;out vec2 uv[2];
void main(){world=(model*vec4(position,1)).xyz;uv[0]=uv0;uv[1]=uv1;gl_Position=vp*vec4(world,1);}
