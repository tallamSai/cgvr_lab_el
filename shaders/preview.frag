#version 450 core
layout(location=0) out vec4 color;
in vec3 N;
in vec4 T;
in vec2 uv0,uv1;
layout(binding=0) uniform sampler2D maps[5];
layout(location=10) uniform int coords[5];
layout(location=16) uniform vec4 base;
layout(location=17) uniform vec3 emission;
layout(location=18) uniform vec4 factors; // Metallic, roughness, normal scale, occlusion strength.
layout(location=19) uniform float cutoff;
layout(location=20) uniform bool normalXY;
layout(location=23) uniform int channel;
vec4 sampleMap(int i,vec4 fallback){
    if(coords[i]<0)return fallback;
    return texture(maps[i],coords[i]==0?uv0:uv1);
}
void main(){
    vec4 albedo=base*sampleMap(0,vec4(1));
    if(albedo.a<cutoff)discard;
    vec3 n=normalize(N);
    vec3 t=T.xyz-n*dot(n,T.xyz);
    if(coords[1]>=0 && dot(t,t)>1e-8){
        t=normalize(t);
        vec3 m=sampleMap(1,vec4(0.5,0.5,1,1)).xyz*2.0-1.0;
        // BC5 stores tangent X/Y. Reconstruct positive Z before applying glTF normalScale.
        if(normalXY)m.z=sqrt(max(0.0,1.0-dot(m.xy,m.xy)));
        m.xy*=factors.z;
        n=normalize(mat3(t,cross(n,t)*T.w,n)*m);
    }
    if(!gl_FrontFacing)n=-n;
    vec3 mr=sampleMap(2,vec4(1)).rgb;
    float ao=mix(1.0,sampleMap(3,vec4(1)).r,factors.w);
    vec3 e=emission*sampleMap(4,vec4(1)).rgb;
    // Neutral inspection light for reading silhouettes. Physical lighting belongs to stage item 4.
    vec3 shown=albedo.rgb*(0.35+0.65*max(0.0,dot(n,normalize(vec3(-0.4,0.8,0.6)))))*ao+e;
    if(channel==1)shown=albedo.rgb;
    if(channel==2)shown=n*0.5+0.5;
    if(channel==3)shown=vec3(ao,mr.g*factors.y,mr.b*factors.x);
    if(channel==4)shown=e;
    color=vec4(shown,1);
}
