#version 450 core
in vec2 local;
in float life;
flat in int kind;
layout(location=10) uniform vec3 tint;
layout(location=0) out vec4 colour;
void main(){
    float r=dot(local,local);
    if(r>=1.)discard;
    float feather=(1.-r)*(1.-r);
    if(kind==1)feather*=.76+.24*cos(local.x*6.+local.y*4.);
    colour=vec4(tint*(kind==2?3.:1.),life*feather*(kind==1?.14:.54));
}