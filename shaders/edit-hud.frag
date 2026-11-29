#version 450 core
layout(binding=0) uniform sampler2D atlas;
flat in int ink;in vec2 uv; flat in int id;layout(location=0) out vec4 color;
void main(){if(id==-9){color=vec4(.012,.023,.03,float(ink)/255.);return;}if(id==-8){float r=length(uv-.5);color=vec4(.88,1,1,1.-smoothstep(.04,.10,abs(r-.39)));return;}color=id<=-4?(id==-4?vec4(.3,1,.4,1):id==-5?vec4(1,.68,.15,1):vec4(1,.3,.25,1)):id==-3?vec4(.035,.075,.09,.94):vec4(ink==1?vec3(.3,1,.4):ink==2?vec3(1,.68,.15):ink==3?vec3(1,.3,.25):vec3(.85,.97,.97),id<0?.9:texture(atlas,uv).r);}
