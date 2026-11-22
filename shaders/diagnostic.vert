#version 450 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=3) in vec2 tex0;
layout(location=4) in vec2 tex1;
layout(location=0) uniform mat4 vp;
layout(location=4) uniform int base;
layout(location=9) uniform int uvSet;
layout(std430,binding=4) readonly buffer Placements {mat4 models[];};
layout(location=0) out vec3 world;
layout(location=1) out vec3 n;
layout(location=2) out vec2 uv;
layout(location=3) out vec4 bothUV;
void main(){
    mat4 model=models[base+gl_InstanceID];
    world=(model*vec4(position,1)).xyz;
    n=transpose(inverse(mat3(model)))*normal;
    bothUV=vec4(tex0,tex1);
    uv=uvSet==1?tex1:tex0;
    gl_Position=vp*vec4(world,1);
}
