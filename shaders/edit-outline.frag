#version 450 core
layout(binding=15) uniform sampler2D sceneDepth;
layout(location=8) uniform vec2 viewport;
layout(location=9) uniform float time;
layout(location=0) out vec4 color;
void main(){
    // Reverse-Z: the resolved opaque scene masks both the interior and nearer obstacles.
    if(gl_FragCoord.z+.000002<texture(sceneDepth,gl_FragCoord.xy/viewport).r)discard;
    color=vec4(.27,.85,.81,.42+.08*sin(2.6*time));
}
