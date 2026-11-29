#version 450 core
layout(location=0) uniform vec2 viewport;
layout(std430,binding=7) readonly buffer Glyphs { ivec4 glyph[]; };
flat out int ink; out vec2 uv; flat out int id;
void main(){
    ivec4 g=glyph[gl_InstanceID]; id=g.z;ink=g.w;
    vec2 corner=vec2(gl_VertexID&1,gl_VertexID>>1);
    vec2 size=id==-8?vec2(16):id==-1?vec2(3,3):id==-2?vec2(1,11):id==-3?vec2(g.w>>16,g.w&65535):vec2(10,16);
    vec2 p=(vec2(g.xy)+corner*size)/viewport;
    if(id<=-4 && id!=-8){
        ivec2 delta=ivec2(g.w<<16>>16,g.w>>16);
        vec2 d=vec2(delta);
        vec2 perp=vec2(-d.y,d.x)/max(length(d),1.);
        p=(vec2(g.xy)+corner.x*d+(corner.y-.5)*2.*perp)/viewport;
    }
    gl_Position=vec4(p.x*2.-1.,1.-2.*p.y,0,1);
    if(id==-9){gl_Position=vec4(corner*2.-1.,0,1);uv=corner;return;}
    if(id==-8){uv=corner;return;}
    uv=(vec2(max(id,0)%16,max(id,0)/16)+corner)/vec2(16,6);
}
