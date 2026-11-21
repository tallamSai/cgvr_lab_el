#version 450 core
in vec2 uv; layout(location=0) out vec4 color;
layout(binding=9) uniform samplerCube environment;
layout(location=0) uniform mat4 invViewProjection;
layout(location=4) uniform vec3 eye;
void main(){vec4 p=invViewProjection*vec4(uv*2.-1.,.5,1);color=vec4(textureLod(environment,p.xyz/p.w-eye,0).rgb,1);}
