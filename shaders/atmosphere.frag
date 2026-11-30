#version 450 core
in vec2 local;
in float life;
flat in int kind;
layout(location=10) uniform vec3 tint;
layout(location=0) out vec4 colour;
layout(location=11) uniform bool softDepth;
layout(location=12) uniform vec4 depthParams;
layout(binding=1) uniform sampler2D opaqueDepth;
void main(){
    float r=dot(local,local);
    if(r>=1.)discard;
    float feather=(1.-r)*(1.-r);
    if(kind==1)feather*=.76+.24*cos(local.x*6.+local.y*4.);
    if(softDepth){
        float z=texture(opaqueDepth,gl_FragCoord.xy*depthParams.xy).r;
        float separation=depthParams.z/(z+depthParams.w)-depthParams.z/(gl_FragCoord.z+depthParams.w);
        feather*=smoothstep(0.,.16,separation);
    }
    colour=vec4(tint*(kind==2?3.:1.),life*feather*(kind==1?.14:.54));
}