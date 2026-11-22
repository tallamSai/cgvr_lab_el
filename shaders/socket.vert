#version 450 core
layout(location=0) in vec3 position;layout(location=1) in vec3 normal;layout(location=3) in vec2 chart;
layout(location=0) uniform mat4 vp;layout(location=4) uniform vec4 socket;
out vec3 world;out vec3 n;out vec2 uv;
void main(){world=position+socket.xyz;n=normal;uv=chart;gl_Position=vp*vec4(world,1);}
