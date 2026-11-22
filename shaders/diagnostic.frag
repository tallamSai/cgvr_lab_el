#version 450 core
layout(location=0) in vec3 world;
layout(location=1) in vec3 n;
layout(location=2) in vec2 uv;
layout(location=5) uniform vec4 info;
layout(location=6) uniform vec4 eyeTime;
layout(location=7) uniform int viewMode;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D baseMap;
layout(location=8) uniform vec2 alphaMask;
layout(location=9) uniform int uvSet;
void main(){
    if(alphaMask.x>=0. && alphaMask.y*(uvSet<0?1.:texture(baseMap,uv).a)<alphaMask.x) discard;
    color=vec4(vec3(.015,.035,.065),1);
}
