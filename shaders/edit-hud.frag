#version 450 core
layout(binding=0) uniform sampler2D atlas;
in vec2 uv; flat in int id;layout(location=0) out vec4 color;
void main(){color=id==-3?vec4(.035,.075,.09,.94):vec4(.85,.97,.97,id<0?.9:texture(atlas,uv).r);}
