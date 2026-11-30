#version 450 core
in vec2 uv;
layout(location = 0) out vec4 color;
layout(binding = 0) uniform sampler2D hdr;
layout(binding = 6) uniform sampler2D spotDepth;
layout(binding = 7) uniform samplerCube pointDepth;
layout(location = 0) uniform float ev;
layout(location = 1) uniform int debugMap;
layout(location = 2) uniform int applyCurve;
layout(location = 3) uniform float spotFar;
layout(std430, binding = 5) readonly buffer Meter { float exposure; };
layout(location = 4) uniform int autoEV;
layout(location = 5) uniform vec4 lens;
layout(location = 6) uniform uint frame;
layout(binding = 12) uniform sampler3D gradeLut;
layout(binding=1) uniform sampler2D resolvedDepth;
layout(location=7) uniform vec2 depthProjection;
layout(location=8) uniform int viewMode;
vec3 depthDisplay(){
    // Invert the actual finite reverse-Z projection to obtain axial distance in metres.
    float z=depthProjection.x/(texture(resolvedDepth,uv).r+depthProjection.y);
    vec3 ramp=mix(vec3(.12,.76,.82),vec3(.012,.004,.042),clamp(z/12.,0.,1.));
    float width=max(.015,fwidth(z));
    float nearestBand=abs(fract(z+.5)-.5);
    float band=(1.-smoothstep(width*.45,width*1.4,nearestBand))*(1.-smoothstep(.12,.55,width));
    return ramp*(1.-.23*band);
}
layout(location=9) uniform float dissolve;
layout(location=10) uniform float renderScale;
layout(location=11) uniform vec3 roomGrade;
layout(location=12) uniform float vignetteAspect;
layout(location=13) uniform vec4 vent;
layout(location=14) uniform bool edgeAA;
layout(binding=13) uniform sampler2D bloomMip;
layout(location=15) uniform vec3 bloomTint;
layout(location=16) uniform bool displayBloom;
layout(location=17) uniform bool softSteam;
layout(binding=14) uniform sampler2D steamLayer;
vec3 filterEdge(vec2 q,vec3 centre){
    // A short, contrast-limited edge search in HDR. Smooth areas take the
    // centre tap unchanged, thin highlights keep at least half their energy.
    vec2 d=1./textureSize(hdr,0);
    vec4 l=textureGather(hdr,q,1);
    float lo=min(min(l.x,l.y),min(l.z,l.w)),hi=max(max(l.x,l.y),max(l.z,l.w));
    if(hi-lo<max(.035,.14*hi))return centre;
    vec2 tangent=vec2(l.w+l.z-l.x-l.y,l.y+l.z-l.x-l.w);
    tangent/=max(max(abs(tangent.x),abs(tangent.y)),.0001);
    vec3 pair=.5*(texture(hdr,q+.48*d*tangent).rgb+texture(hdr,q-.48*d*tangent).rgb);
    return mix(centre,pair,.72);
}
void shade() {
    if(viewMode==4){ color=vec4(depthDisplay(),1); return; }
    vec2 radial = 2. * uv - 1., shift = radial * dot(radial, radial) * lens.z / vec2(textureSize(hdr, 0));
    vec2 lookup=uv;
    if(vent.z>0.){
        vec2 r=(uv-vent.xy)/vent.z;
        float strength=1.-smoothstep(.15,1.,dot(r,r));
        if(strength>0.)lookup.x+=strength*.00085*sin(uv.y*153.+vent.w*4.1);
    }
    vec3 x = texture(hdr, lookup).rgb;
    vec3 antialiasCorrection=edgeAA?filterEdge(lookup,x)-x:vec3(0);
    if(renderScale<.999){
        vec2 d=1./vec2(textureSize(hdr,0));
        vec3 blur=(texture(hdr,uv+vec2(d.x,0)).rgb+texture(hdr,uv-vec2(d.x,0)).rgb+
                   texture(hdr,uv+vec2(0,d.y)).rgb+texture(hdr,uv-vec2(0,d.y)).rgb)*.25;
        x=max(vec3(0),x+clamp(x-blur,-.2*x,.2*x)*.65);
    }
    if (lens.z > 0.) {
        x.r = texture(hdr, clamp(uv + shift, 0., 1.)).r;
        x.b = texture(hdr, clamp(uv - shift, 0., 1.)).b;
    }
    x=max(vec3(0),x+antialiasCorrection);
    if(softSteam){vec4 steam=texture(steamLayer,lookup);x=x*(1.-steam.a)+steam.rgb;}
    if(displayBloom)x+=texture(bloomMip,lookup).rgb*(.028*bloomTint);
    if(viewMode==0)x*=mix(vec3(1),roomGrade,float(lens.w>0.));
    x *= exp2(ev) * (autoEV != 0 ? exposure : 1.);
    if (debugMap == 1) {
        float d = texture(spotDepth, uv).r;
        // Invert the finite perspective projection to display linear light-space distance.
        color = vec4(vec3(.05 / (spotFar - d * (spotFar - .05))), 1);
        return;
    }
    if (debugMap == 2) {
        vec2 a = (uv - vec2(.5)) * vec2(6.2831853, 3.1415927);
        color =
            vec4(vec3(texture(pointDepth, vec3(cos(a.y) * cos(a.x), sin(a.y), cos(a.y) * sin(a.x))).r), 1);
        return;
    }
    // Narkowicz ACES filmic fit. The sRGB framebuffer applies the output transfer exactly once.
    vec3 display = applyCurve != 0 ? clamp(x * (2.51 * x + .03) / (x * (2.43 * x + .59) + .14), 0., 1.) : x;
    display = mix(display, texture(gradeLut, (clamp(display, 0., 1.) * 31. + .5) / 32.).rgb, lens.w);
    float lum = dot(display, vec3(.2126, .7152, .0722));
    uint h = uint(gl_FragCoord.x) * 1973u + uint(gl_FragCoord.y) * 9277u + frame * 26699u;
    h = (h ^ (h >> 16u)) * 2246822519u;
    display *= 1. - lens.x * smoothstep(.22, 1.9, dot(radial*vec2(vignetteAspect,1), radial));
    display += (float(h) / 4294967295. - .5) * lens.y * sqrt(clamp(lum, 0., 1.));
    if(viewMode==2 || viewMode==3){
        // Screen-space depth discontinuities supply silhouette cues without shifting the palette hue.
        float z=depthProjection.x/(texture(resolvedDepth,uv).r+depthProjection.y);
        float edge=smoothstep(.018,.11,fwidth(z)/max(z,.05));
        display+=edge*(viewMode==2?vec3(.021,.014,.027):vec3(.09,.27,.39));
    }
    color = vec4(display, 1);
}

void main(){
    shade();
    if(dissolve<=0.)return;
    // A fixed cell order makes reversing the transition continuous between requests.
    uvec2 cell=uvec2(gl_FragCoord.xy)/uvec2(6,3);
    uint h=(cell.x*1973u+cell.y*9277u)*26699u;
    h=(h^(h>>16u))*2246822519u;
    float threshold=.02+.96*(float(h)/4294967295.);
    float mask=smoothstep(threshold-.02,threshold+.02,dissolve);
    float fringe=4.*mask*(1.-mask);
    color.rgb=mix(color.rgb,vec3(.009,.023,.044),mask)+fringe*vec3(.035,.21,.27);
}
