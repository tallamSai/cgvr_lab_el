#version 450 core
layout(location=0) in vec3 bary;
layout(location=2) in vec2 uv;
layout(location=5) uniform vec4 info;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D baseMap;
layout(location=8) uniform vec2 alphaMask;
layout(location=9) uniform int uvSet;
layout(location=36) uniform float reveal;
void main(){
    if(reveal<1. && fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),vec2(.06711056,.00583715))))>reveal)discard;
    if(alphaMask.x>=0. && alphaMask.y*(uvSet<0?1.:texture(baseMap,uv).a)<alphaMask.x) discard;
    // Screen-linear barycentrics divided by their derivatives give edge distance in pixels.
    vec3 distancePx=bary/max(fwidth(bary),vec3(.00001));
    float d=min(distancePx.x,min(distancePx.y,distancePx.z));
    float density=1./(1.+1.8*max(fwidth(bary.x),max(fwidth(bary.y),fwidth(bary.z))));
    float core=1.-smoothstep(info.w*.5-.45,info.w*.5+.55,d);
    float halo=exp2(-d/max(.65,info.w));
    if(info.z>.5 && d>info.w+.8)discard; // Open inspection covers between triangle edges.
    vec3 ink=mix(vec3(.075,.42,.82),vec3(.16,1.25,.54),info.y);
    color=vec4(vec3(.004,.011,.033)+ink*density*(core+.31*halo),1);
}
