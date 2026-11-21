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
layout(location = 0) uniform int mode;
vec3 position(vec2 uv) {
    vec4 p = invProj * vec4(uv * 2. - 1., textureLod(depthMap, uv, 0).r, 1);
    return p.xyz / p.w;
}
vec2 project(vec3 p) {
    vec4 q = proj * vec4(p, 1);
    return q.xy / q.w * .5 + .5;
}
bool inside(vec2 uv) { return all(greaterThan(uv, vec2(0))) && all(lessThan(uv, vec2(1))); }
// Periodic 16x16 void-and-cluster ranks, packed four per word. Static sampling avoids temporal shimmer.
float blueNoise(ivec2 px) {
    const uint ranks[64] = uint[64](
        0x208428ceu, 0xa7f766d0u, 0x10711f65u, 0x5aeb7e96u, 0xf1a96943u, 0x3f14be41u, 0x4ff993cau, 0xda123d6u,
        0x851e1b1u, 0xde529c82u, 0x68b63880u, 0xf675bd3cu, 0xc279178bu, 0xab7421e4u, 0xa219ec03u, 0x325f06e6u,
        0x2ea33edau, 0x2bfcb455u, 0x3477bf61u, 0xc498cf86u, 0xccf05b72u, 0xcd421191u, 0x58db468fu,
        0x124e27ffu, 0x4871cb3u, 0x70a0d963u, 0xf972ce8u, 0xf2a56bb5u, 0x44bcdd35u, 0x501e81f5u, 0x7cc6a607u,
        0x8901e048u, 0x73249b60u, 0xb2c931aau, 0xee1a64f8u, 0x4ac8922au, 0xd456fb7bu, 0x8e59e70cu,
        0x57d17f36u, 0xd72f6db9u, 0x49c009b0u, 0xd83d7a9eu, 0x8a45ae16u, 0x15a4f40au, 0x8833906au,
        0x6cc313f3u, 0xdc25ea99u, 0xe55e3b9du, 0x1dcbef40u, 0xfe29ac62u, 0x67c75300u, 0x2283c51bu,
        0x769f54b8u, 0x5d8c4bd5u, 0xa83978bau, 0xd29a4dfau, 0xe93a026fu, 0x37e2b70eu, 0x8526ed95u,
        0x18e36e05u, 0x5cbbfd8du, 0xb7d2d94u, 0xdfaf4cd3u, 0xad3047c1u);
    int k = (px.y & 15) * 16 + (px.x & 15);
    return (float((ranks[k / 4] >> (8 * (k & 3))) & 255u) + .5) / 256.;
}
vec4 effect(vec2 uv);
void main() {
    ivec2 px = ivec2(gl_GlobalInvocationID.xy), sz = imageSize(dst);
    if (any(greaterThanEqual(px, sz)))
        return;
    imageStore(dst, px, effect((vec2(px) + .5) / vec2(sz)));
}
