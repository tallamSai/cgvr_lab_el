#version 450 core
in vec3 world;in vec3 n;in vec2 uv;
layout(binding=15) uniform sampler2D sceneDepth;
layout(location=4) uniform vec4 socket;layout(location=5) uniform vec3 eye;
layout(location=0) out vec4 color;
layout(location=6) uniform vec2 nativeSize;
layout(location=7) uniform float time;
void main(){
    if(gl_FragCoord.z+.000025 < texture(sceneDepth,gl_FragCoord.xy/nativeSize).r)discard;
    vec2 d=min(uv,1.-uv)/max(fwidth(uv),vec2(.00001));
    float outline=1.-smoothstep(.55,1.8,min(d.x,d.y));
    float rim=pow(1.-abs(dot(normalize(n),normalize(eye-world))),2.);
    color=vec4(socket.w<0.?vec3(1.,.08,.08):mix(vec3(.10,.69,.95),vec3(.24,1.,.32),socket.w),
        clamp(.09+.68*max(outline,rim)+(.30+.18*sin(time*5.))*abs(socket.w),0.,1.));
}
