#version 450 core
layout(location=0) in vec3 world;
layout(location=1) in vec3 n;
layout(location=2) in vec2 uv;
layout(location=3) in vec4 bothUV;
layout(location=10) uniform int aoUV;
layout(binding=1) uniform sampler2D ambientOcclusion;
layout(location=5) uniform vec4 info;
layout(location=6) uniform vec4 eyeTime;
layout(location=7) uniform int viewMode;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D baseMap;
layout(location=8) uniform vec2 alphaMask;
layout(location=9) uniform int uvSet;
float hash3(vec3 p){
    p=fract(p*.1031); p+=dot(p,p.yzx+33.33); return fract((p.x+p.y)*p.z);
}
float thermalNoise(vec3 p){
    vec3 cell=floor(p), f=fract(p); f=f*f*(3.-2.*f);
    vec4 a=vec4(hash3(cell),hash3(cell+vec3(1,0,0)),hash3(cell+vec3(0,1,0)),hash3(cell+vec3(1,1,0)));
    cell.z+=1.;
    vec4 b=vec4(hash3(cell),hash3(cell+vec3(1,0,0)),hash3(cell+vec3(0,1,0)),hash3(cell+vec3(1,1,0)));
    vec4 c=mix(a,b,f.z); return mix(mix(c.x,c.y,f.x),mix(c.z,c.w,f.x),f.y);
}
// Piecewise linear radiance, 10 to 90 C. The hottest interval exceeds the HDR bloom knee.
vec3 iron(float temp){
    const vec3 colors[6]=vec3[6](vec3(.001),vec3(.128,.031,.165),vec3(.51,.014,.025),
        vec3(1.25,.20,.012),vec3(2.75,1.45,.09),vec3(4.5,4.1,3.2));
    float t=clamp((temp-10.)/80.,0.,1.)*5.;
    int i=min(4,int(t)); return mix(colors[i],colors[i+1],t-float(i));
}
layout(location=36) uniform float reveal;
void main(){
    if(reveal<1. && fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),vec2(.06711056,.00583715))))>reveal)discard;
    if(alphaMask.x>=0. && alphaMask.y*(uvSet<0?1.:texture(baseMap,uv).a)<alphaMask.x) discard;
    if(viewMode==2){
        float heat=smoothstep(30.,85.,info.x);
        float field=thermalNoise(world*2.2+vec3(0.,-.23*eyeTime.w,0.));
        float materialOffset = info.y;
        float temp=materialOffset+info.x+(field-.5)*(3.+5.*heat)+heat*.65*sin(eyeTime.w*5.+world.y*2.);
        float facing=abs(dot(normalize(n),normalize(eyeTime.xyz-world)));
        float form=.65+.55*(.5+.5*dot(normalize(n),normalize(vec3(-.38,.82,.42))));
        float ao=aoUV<0?1.:texture(ambientOcclusion,aoUV==0?bothUV.xy:bothUV.zw).r;
        form*=mix(.67,1.,ao);
        if(uvSet>=0)form*=.82+.28*dot(texture(baseMap,uv).rgb,vec3(.2126,.7152,.0722));
        color=vec4(iron(temp)*form + (1.-facing)*vec3(.009,.006,.015),1); return;
    }
    float facing=abs(dot(normalize(n),normalize(eyeTime.xyz-world)));
    float rim=pow(1.-clamp(facing,0.,1.),1.35);
    if(viewMode==3 && info.z==1.) color=vec4(.24,.84,1.42,.12+.86*rim);
    else if(viewMode==3 && info.z==2.) color=vec4(mix(vec3(.55,2.4,3.1),vec3(4.,4.5,5.),rim),1);
    else color=vec4(vec3(.013,.033,.073)*(.5+.5*facing)+rim*vec3(.07,.26,.49),1);
}
