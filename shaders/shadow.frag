#version 450 core
in vec3 world;in vec2 uv[2];layout(binding=0) uniform sampler2D baseMap;
layout(location=8) uniform vec4 originRange;layout(location=9) uniform int coord;
layout(location=10) uniform vec2 alphaCut;
void main(){
    if(alphaCut.y>=0. && alphaCut.x*(coord<0?1.:texture(baseMap,uv[coord]).a)<alphaCut.y)discard;
    gl_FragDepth=originRange.w>0.?length(world-originRange.xyz)/originRange.w:gl_FragCoord.z;
}
