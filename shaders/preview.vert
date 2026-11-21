#version 450 core
layout(location=0) in vec3 position;
layout(location=1) in vec3 normal;
layout(location=2) in vec4 tangent;
layout(location=3) in vec2 tex0;
layout(location=4) in vec2 tex1;
layout(location=0) uniform mat4 viewProjection;
layout(location=4) uniform int instanceBase;
layout(std430,binding=4) readonly buffer Placements{mat4 models[];};
out vec3 world;
out vec3 N;
out vec4 T;
out vec2 uv0,uv1;
void main(){
    mat4 model=models[instanceBase+gl_InstanceID];
    world=(model*vec4(position,1)).xyz;
    mat3 linear=mat3(model);
    N=transpose(inverse(linear))*normal;
    T=vec4(linear*tangent.xyz,tangent.w*sign(determinant(linear)));
    uv0=tex0;uv1=tex1;
    gl_Position=viewProjection*model*vec4(position,1);
}
