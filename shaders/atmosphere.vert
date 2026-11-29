#version 450 core
layout(location=0) uniform mat4 view;
layout(location=4) uniform mat4 projection;
layout(location=8) uniform vec4 originTime;
layout(location=9) uniform vec4 extentKind;
out vec2 local;
out float life;
flat out int kind;
float seed(float n){return fract(sin(n*73.13+31.72)*43758.545);}
void main(){
    float id=float(gl_InstanceID+1);
    kind=int(extentKind.w);
    vec3 h=vec3(seed(id),seed(id+103.),seed(id+271.));
    float age=fract(h.x+originTime.w*(kind==0?.09:kind==1?.28:.72));
    vec3 p=originTime.xyz;
    if(kind==0)p+=extentKind.xyz*vec3(2.*h.y-1.+.04*sin(originTime.w+h.x*22.),2.*age-1.,2.*h.z-1.);
    else if(kind==1)p+=extentKind.xyz*vec3((2.*h.y-1.)*age+.38*sin(age*5.+h.z),age,age*(2.*h.z-1.));
    else p+=extentKind.xyz*vec3((2.*h.y-1.)*age,-age*age,age*(2.*h.z-1.));
    const vec2 quad[6]=vec2[](vec2(-1,-1),vec2(1,-1),vec2(1,1),vec2(-1,-1),vec2(1,1),vec2(-1,1));
    local=quad[gl_VertexID];vec4 v=view*vec4(p,1);
    vec2 size=kind==0?vec2(.004):kind==1?vec2(.064+.19*age):vec2(.006,.032);
    v.xy+=local*size;gl_Position=projection*v;
    life=smoothstep(0.,.13,age)*(1.-smoothstep(.6,1.,age));
    if(kind==2)life*=smoothstep(.75,.86,fract(originTime.w*.28));
}