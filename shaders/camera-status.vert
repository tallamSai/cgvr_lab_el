#version 450 core
layout(location=0) uniform vec2 framebuffer;
layout(location=1) uniform int row;
out vec2 uv;
void main() {
    // Generate a single screen-space quad. Four pre-rasterized label rows avoid
    // font layout, glyph uploads and heap allocations while the camera moves.
    vec2 corner = vec2(gl_VertexID & 1, gl_VertexID >> 1);
    float scale = clamp(framebuffer.y / 1080.0, 1.0, 1.5);
    vec2 pixel = (vec2(18.0) + corner * vec2(240.0,31.0)) * scale;
    if(row>=4) pixel=(vec2(18.,58.)+corner*vec2(288.,54.))*scale;
    gl_Position = vec4(pixel / framebuffer * 2.0 - 1.0, 0.0, 1.0);
    uv = row>=4 ? vec2(corner.x,1.-corner.y) : vec2(corner.x, (float(row) + 1.0 - corner.y) * 0.25);
}
