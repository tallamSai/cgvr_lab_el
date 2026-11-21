layout(local_size_x = 8, local_size_y = 8) in;
layout(rgba16f, binding = 0) writeonly uniform image2D dst;
layout(binding = 0) uniform sampler2D scene;
layout(binding = 1) uniform sampler2D depthMap;
layout(binding = 2) uniform sampler2D material;
layout(binding = 3) uniform sampler2D probeSpec;
layout(binding = 4) uniform sampler2D aux;
layout(std140, binding = 3) uniform Frame {
    mat4 proj, invProj, view, invView, spotVP;
    vec4 spot, point, spotColor, pointColor, axisCone, params, look, grade, pane, glass, boundsLo, boundsHi,
        center;
};
layout(location=0) uniform int mode;
vec3 position(vec2 uv) {
    vec4 p = invProj * vec4(uv * 2. - 1., textureLod(depthMap, uv, 0).r, 1);
    return p.xyz / p.w;
}
vec2 project(vec3 p) {
    vec4 q = proj * vec4(p, 1);
    return q.xy / q.w * .5 + .5;
}
bool inside(vec2 uv) { return all(greaterThan(uv, vec2(0))) && all(lessThan(uv, vec2(1))); }
vec4 effect(vec2 uv);
void main() {
    ivec2 px = ivec2(gl_GlobalInvocationID.xy), sz = imageSize(dst);
    if (any(greaterThanEqual(px, sz)))
        return;
    imageStore(dst, px, effect((vec2(px) + .5) / vec2(sz)));
}
