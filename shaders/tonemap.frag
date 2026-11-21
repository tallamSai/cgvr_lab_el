#version 450 core
in vec2 uv;layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D hdr;
layout(binding=6) uniform sampler2D spotDepth;
layout(binding=7) uniform samplerCube pointDepth;
layout(location=0) uniform float ev;
layout(location=1) uniform int debugMap;
layout(location=2) uniform int applyCurve;
layout(location=3) uniform float spotFar;
layout(std430,binding=5) readonly buffer Meter{float exposure;};layout(location=4) uniform int autoEV;
void main(){
    vec3 x=texture(hdr,uv).rgb*exp2(ev)*(autoEV!=0?exposure:1.);
    if(debugMap==1){float d=texture(spotDepth,uv).r;
        // Invert the finite perspective projection to display linear light-space distance.
        color=vec4(vec3(.05/(spotFar-d*(spotFar-.05))),1);return;}
    if(debugMap==2){vec2 a=(uv-vec2(.5))*vec2(6.2831853,3.1415927);
        color=vec4(vec3(texture(pointDepth,vec3(cos(a.y)*cos(a.x),sin(a.y),cos(a.y)*sin(a.x))).r),1);return;}
    // Narkowicz ACES filmic fit. The sRGB framebuffer applies the output transfer exactly once.
    color=vec4(applyCurve!=0?clamp(x*(2.51*x+.03)/(x*(2.43*x+.59)+.14),0.,1.):x,1);
}
