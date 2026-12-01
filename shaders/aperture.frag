#version 450 core
in vec2 disk;
layout(binding=0) uniform sampler2D scene;
layout(binding=1) uniform sampler2D depthMap;
layout(location=6) uniform vec3 screenTime;
layout(location=7) uniform float detail;
layout(location=8) uniform bool wire;
layout(location=0) out vec4 result;
void main(){
    float r=length(disk);if(r>1.)discard;
    vec2 uv=gl_FragCoord.xy*screenTime.xy;
    // Compare reverse-Z against the opaque scene, including anything carried
    // in front of the aperture. Distort a separate, already-resolved HDR image.
    if(gl_FragCoord.z+.000008<texture(depthMap,uv).r)discard;
    float t=screenTime.z,theta=atan(disk.y,disk.x);
    float filaments=.5+.5*sin(4.*theta-8.*r+t*1.6+1.7*sin(theta*3.+r*9.-t));
    if(wire){
        // The receiver is used in Wire mode. Show the live field as antialiased
        // isolines so its activation reads immediately through this view.
        float phase=5.*r+.38*filaments-.36*t;
        float band=abs(fract(phase+.5)-.5)/max(fwidth(phase),.002);
        float edge=1.-smoothstep(.4,1.5,band);
        float rim=1.-smoothstep(.006,.022,abs(r-.93));
        result=vec4(.13,.75,1.,max(.72*edge,.93*rim)*(1.-smoothstep(.96,1.,r)));
        return;
    }
    vec2 curl=vec2(-disk.y,disk.x)*(.023*(1.-r)*filaments);
    vec3 sceneLight=texture(scene,clamp(uv+curl,.001,.999)).rgb;
    vec3 colour=.36*sceneLight/(1.+sceneLight)+vec3(.026,.009,.11);
    colour+=mix(vec3(.15,.03,.66),vec3(.10,.76,1.),filaments)*pow(filaments,6.)*(.25+.65*r);
    float rim=exp(-47.*abs(r-.92))+.38*exp(-90.*abs(r-.84));
    colour+=rim*vec3(.65,.53,1.64);
    if(detail>0.){
        vec2 field=vec2(theta*5.+t*.7,r*15.+.5*sin(theta*3.-t));
        vec2 p=fract(field)-.5;
        colour+=vec3(.68,.85,1.)*exp(-95.*dot(p,p))*smoothstep(.45,.88,r);
    }
    result=vec4(colour,(1.-smoothstep(.96,1.,r))*(.86+.13*r));
}