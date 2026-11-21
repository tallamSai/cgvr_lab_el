#version 450 core
layout(binding=0) uniform sampler2D labels;
in vec2 uv;
layout(location=0) out vec4 color;
void main() { color = texture(labels, uv); }
