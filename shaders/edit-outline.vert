#version 450 core
layout(location=0) in vec3 position;
layout(location=0) uniform mat4 vp;
layout(location=4) uniform mat4 model;
layout(location=8) uniform vec2 viewport;
void main(){
    vec4 center=vp*model[3], p=vp*model*vec4(position,1);
    // Expand back faces radially in screen pixels; shared cube corners remain closed.
    if(center.w>.01 && p.w>.01){
        vec2 delta=(p.xy/p.w-center.xy/center.w)*viewport;
        p.xy+=delta/max(length(delta),.01)*3.2/viewport*p.w;
    }
    gl_Position=p;
}
