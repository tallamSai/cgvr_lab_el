#version 450 core
layout(location=1) out vec4 normalRough;layout(location=2) out vec4 reflected;
layout(location=0) out vec4 color;
in vec3 N;
in vec4 T;
in vec2 uv0,uv1;
layout(binding=0) uniform sampler2D maps[5];
layout(location=10) uniform int coords[5];
layout(location=16) uniform vec4 base;
layout(location=17) uniform vec3 emission;
layout(location=18) uniform vec4 factors; // Metallic, roughness, normal scale, occlusion strength.
layout(location=19) uniform float cutoff;
layout(location=20) uniform bool normalXY;
layout(location=23) uniform int channel;
in vec3 world;
struct Light{vec4 posRange,rgbIntensity,dirType,cone;};
layout(std430,binding=0) readonly buffer Lights{
    // layout matches Light in Lighting.hpp
    Light lights[];
};
layout(std430,binding=1) readonly buffer Tiles{uvec2 masks[];};
layout(binding=6) uniform sampler2DShadow spotDepth;
layout(binding=7) uniform samplerCube pointDepth;
layout(binding=8) uniform samplerCube irradiance;
layout(binding=9) uniform samplerCube globalSpecular;
layout(binding=10) uniform sampler2D brdfLut;
layout(binding=11) uniform samplerCube roomSpecular;
layout(location=24) uniform vec3 eye;
layout(location=25) uniform ivec2 tileWidthCount;
layout(location=26) uniform ivec4 features; // tiled, IBL, local probe, PBR
layout(location=27) uniform ivec2 shadowIndices;
layout(location=28) uniform mat4 spotVP;
layout(location=32) uniform vec3 boxMin;
layout(location=33) uniform vec3 boxMax;
layout(location=34) uniform vec3 probeCenter;
layout(binding=12) uniform sampler2DArrayShadow auxiliaryDepth;
layout(location=41) uniform int auxiliaryCount;
layout(location=42) uniform mat4 auxiliaryVP[3];
layout(location=54) uniform int scenery;
layout(location=55) uniform vec4 sceneryClock; // time, window style, quality, unused
layout(location=56) uniform vec3 surfaceTint;
layout(location=57) uniform vec3 practicalTint;
float hashCell(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}
vec3 cityWindow(){
    // Intersect the eye ray with three virtual planes beyond the glazing. Distant
    // towers shift less than nearby facades as the observer walks past the mullions.
    vec3 ray=normalize(world-eye);vec3 result=vec3(.032,.065,.13);
    for(int k=2;k>=0;--k){
        float d=4.+float(k)*7.;
        vec2 p=world.zy+ray.zy*(d/max(.16,-ray.x));
        float block=1.5+float(k)*.3,id=floor(p.x/block);
        float top=-.5+hashCell(vec2(id,k))*5.8+float(k)*1.6;
        if(p.y<top && fract(p.x/block)<.86){
            vec2 grid=p/vec2(.21,.28);vec2 cell=abs(fract(grid)-.5);
            float light=exp(-dot(cell,cell)*22.)*step(.53,hashCell(floor(grid)+float(k)));
            result=vec3(.013,.027,.052)*(1.+.26*float(k))+light*mix(vec3(.18,.41,.62),vec3(.88,.53,.25),hashCell(vec2(id,k)));
        }
    }
    float lane=floor(world.z*115.),seed=hashCell(vec2(lane,2));
    vec2 drop=fract(vec2(world.z*115.,world.y*1.9+sceneryClock.x*(.6+.5*seed)+seed*27.))-.5;
    result+=.11*exp(-100.*drop.x*drop.x-17.*drop.y*drop.y)*step(.67,seed);
    return result;
}
layout(location=58) uniform bool efficientShadows;
// Work only on fragments inside the rift bezel. Three octaves of interpolated
// lattice noise form dust clouds; narrow displaced ribbons suggest an auroral curtain.
float skyNoise(vec2 p){
    vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
    return mix(mix(hashCell(i),hashCell(i+vec2(1,0)),f.x),
               mix(hashCell(i+vec2(0,1)),hashCell(i+1.),f.x),f.y);
}
vec3 riftSky(){
    vec2 p=world.xy+(world.xy-eye.xy)*.11/max(1.,abs(world.z-eye.z));
    float n=.55*skyNoise(.74*p)+.30*skyNoise(1.83*p+7.)+.15*skyNoise(4.14*p+21.);
    float ridge=p.y-3.15-.42*p.x-.61*sin(p.x*1.2+n*3.);
    float dust=exp(-ridge*ridge*1.24)*smoothstep(.25,.86,n);
    vec3 sky=vec3(.012,.013,.054)+dust*mix(vec3(.15,.08,.86),vec3(1.16,.085,.57),n);
    float phase=sceneryClock.z<1.?sceneryClock.x*.17:0.;
    float wave=p.y-3.46-.68*sin(.83*p.x+phase)-.24*sin(2.08*p.x+n*2.);
    float drape=exp(-abs(wave)*2.9)*(.35+.65*skyNoise(vec2(p.x*8.,phase*.32)));
    sky+=drape*mix(vec3(.045,.57,1.13),vec3(.87,.12,.89),smoothstep(-2.,2.,p.x));
    vec2 star=p*24.,id=floor(star);
    vec2 offset=fract(star)-vec2(.15+.7*hashCell(id),.15+.7*hashCell(id+71.));
    float bright=hashCell(id+29.);
    float width=max(.043,length(fwidth(star))*.35);
    return sky+mix(vec3(.49,.70,1.),vec3(1.,.69,.80),bright)*step(.89,bright)*exp(-dot(offset,offset)/(width*width))*(.8+bright);
}
const float pi=3.14159265;
float visibility(int i,vec3 geom,vec3 l,float distanceToLight){
    // Receiver offset follows the geometric normal. Its scale tracks a shadow texel in world
    // space, avoiding normal-map-dependent acne. Grazing surfaces require a larger bias.
    float nl=clamp(dot(geom,l),0.,1.);
    int layer=int(lights[i].cone.z)-1;
    bool auxiliary=layer>=0 && layer<auxiliaryCount;
    if(i==shadowIndices.x || auxiliary){
        vec2 texel=1./vec2(textureSize(spotDepth,0));
        float cone=lights[i].cone.y;
        float footprint=2.*distanceToLight*sqrt(max(0.,1.-cone*cone))/max(cone,.001)*texel.x;
        vec3 receiver=world+geom*(.7*footprint*(1.-nl))+l*(footprint*(.08+.55*(1.-nl)));
        vec4 clip=(auxiliary?auxiliaryVP[layer]:spotVP)*vec4(receiver,1);if(clip.w<=0.)return 1.;
        vec3 q=clip.xyz/clip.w;q.xy=q.xy*.5+.5;
        if(any(lessThan(q,vec3(0)))||any(greaterThan(q,vec3(1))))return 1.;
        if(efficientShadows){
            // Four hardware bilinear comparisons cover the 3x3 neighbourhood.
            // Offsets at 2/3 texel give the centre and outer texels equal weight
            // at texel centres, preserving the original penumbra footprint.
            float sum=0.;
            for(int k=0;k<4;++k){
                vec2 tap=q.xy+(vec2(k&1,k>>1)*2.-1.)*(2./3.)*texel;
                sum+=auxiliary?texture(auxiliaryDepth,vec4(tap,float(layer),q.z-.000002)):texture(spotDepth,vec3(tap,q.z-.000002));
            }
            return .25*sum;
        }
        float sum=0.;for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)
            sum+=auxiliary?texture(auxiliaryDepth,vec4(q.xy+vec2(x,y)*texel,float(layer),q.z-.000002)):texture(spotDepth,vec3(q.xy+vec2(x,y)*texel,q.z-.000002));
        return sum/9.;
    }
    if(i==shadowIndices.y){
        float pixel=2./float(textureSize(pointDepth,0).x),r=lights[i].posRange.w;
        vec3 d=world+geom*(distanceToLight*pixel*.6*(1.-nl))-lights[i].posRange.xyz;
        float depth=(length(d)-pixel*distanceToLight*(.08+.55*(1.-nl)))/r;
        d=normalize(d);vec3 t=normalize(cross(abs(d.y)<.99?vec3(0,1,0):vec3(1,0,0),d)),b=cross(d,t);
        float sum=0.;for(int y=-1;y<=1;++y)for(int x=-1;x<=1;++x)
            sum+=float(depth<=texture(pointDepth,d+pixel*(float(x)*t+float(y)*b)).r);
        return sum/9.;
    }
    return 1.;
}
vec3 shade(vec3 baseColor,vec3 n,vec3 geom,float metal,float rough,float ao){
    vec3 v=normalize(eye-world);
    float nv=max(dot(n,v),.0001),a=rough*rough,a2=a*a;
    vec3 f0=mix(vec3(.04),baseColor,metal),result=vec3(0);
    ivec2 tile=ivec2(gl_FragCoord.xy)/16;
    uvec2 mask=uvec2(~0u);
    if(features.x!=0)mask=masks[tile.y*tileWidthCount.x+tile.x];
    for(int group=0;group<2;++group){
        uint bits=mask[group];
        while(bits!=0u){
            int bit=findLSB(bits),i=32*group+bit;bits&=bits-1u;
            if(i>=tileWidthCount.y)break;
            Light light=lights[i];vec3 delta=light.posRange.xyz-world;
            float d=max(length(delta),.001);vec3 l=delta/d;
            float attenuation=1.;
            if(light.dirType.w==2.)l=-light.dirType.xyz;
            else{
                // Inverse square irradiance with a smooth cutoff at the authored influence radius.
                float edge=max(1.-pow(d/light.posRange.w,4.),0.);attenuation=edge*edge/max(d*d,.0025);
                if(light.dirType.w==1.)attenuation*=smoothstep(light.cone.y,light.cone.x,dot(-l,light.dirType.xyz));
            }
            if(sceneryClock.y==2. && i==0)attenuation*=((int(sceneryClock.w)&1)==0?.91+.09*sin(4.1*sceneryClock.x):0.);
            float nl=max(dot(n,l),0.);if(nl<=0.||attenuation<=0.)continue;
            vec3 h=normalize(v+l);float nh=max(dot(n,h),0.),vh=max(dot(v,h),0.);
            // Trowbridge-Reitz microfacet distribution and height-correlated Smith G/(4 NoL NoV).
            float denom=nh*nh*(a2-1.)+1.,D=a2/(pi*denom*denom);
            float Vis=.5/max(.00001,nl*sqrt(a2+(1.-a2)*nv*nv)+nv*sqrt(a2+(1.-a2)*nl*nl));
            vec3 F=f0+(1.-f0)*pow(1.-vh,5.);
            // Fresnel-reflected energy is removed from diffuse; conductors have no diffuse lobe.
            vec3 brdf=(1.-metal)*(1.-F)*baseColor/pi+D*Vis*F;
            result+=brdf*light.rgbIntensity.rgb*(nl*attenuation*light.rgbIntensity.w*visibility(i,geom,l,d));
        }
    }
    if(features.y!=0){
        vec3 r=reflect(-v,n);float lod=rough*7.;
        vec3 spec=textureLod(globalSpecular,r,lod).rgb;
        if(features.z!=0){
            // A fragment on the floor or ceiling may be a few ULPs outside the box.
            // A hard inside test there alternates global and local reflections in bands.
            vec3 origin=clamp(world,boxMin+.001,boxMax-.001);
            float weight=1.-smoothstep(0.,.35,length(world-clamp(world,boxMin,boxMax)));
            vec3 safeR=mix(vec3(-1),vec3(1),greaterThanEqual(r,vec3(0)))*max(abs(r),vec3(.00001));
            vec3 t=(mix(boxMin,boxMax,greaterThanEqual(r,vec3(0)))-origin)/safeR;
            vec3 hit=origin+r*min(min(t.x,t.y),t.z);
            spec=mix(spec,textureLod(roomSpecular,hit-probeCenter,lod).rgb,weight);
        }
        vec2 ab=texture(brdfLut,vec2(nv,rough)).rg;
        vec3 F=f0+(max(vec3(1.-rough),f0)-f0)*pow(1.-nv,5.);
        reflected=vec4(ao*spec*(f0*ab.x+ab.y),ao*dot(f0*ab.x+ab.y,vec3(.2126,.7152,.0722)));
        result+=ao*((1.-metal)*(1.-F)*baseColor*texture(irradiance,n).rgb+spec*(f0*ab.x+ab.y));
    }
    return result;
}
vec4 sampleMap(int i,vec4 fallback){
    if(coords[i]<0)return fallback;
    return texture(maps[i],coords[i]==0?uv0:uv1);
}
layout(location=36) uniform float reveal;
void main(){
    if(reveal<1. && fract(52.9829189*fract(dot(floor(gl_FragCoord.xy),vec2(.06711056,.00583715))))>reveal)discard;
    if(scenery==4 && channel==0){color=vec4(riftSky(),1);normalRough=vec4(normalize(N),1);reflected=vec4(0);return;}
    vec4 albedo=base*sampleMap(0,vec4(1));
    if(albedo.a<cutoff)discard;
    vec3 n=normalize(N);
    vec3 t=T.xyz-n*dot(n,T.xyz);
    if(coords[1]>=0 && dot(t,t)>1e-8){
        t=normalize(t);
        vec3 m=sampleMap(1,vec4(0.5,0.5,1,1)).xyz*2.0-1.0;
        // BC5 stores tangent X/Y. Reconstruct positive Z before applying glTF normalScale.
        if(normalXY)m.z=sqrt(max(0.0,1.0-dot(m.xy,m.xy)));
        m.xy*=factors.z;
        n=normalize(mat3(t,cross(n,t)*T.w,n)*m);
    }
    if(!gl_FrontFacing)n=-n;
    vec3 mr=sampleMap(2,vec4(1)).rgb;
    float ao=mix(1.0,sampleMap(3,vec4(1)).r,factors.w);
    vec3 e=emission*sampleMap(4,vec4(1)).rgb*practicalTint;
    albedo.rgb*=surfaceTint;
    if(sceneryClock.y==1. && emission.b>3.)e*=.98+.02*sin(sceneryClock.x*9.4+world.x);
    if(scenery==3)e*=((int(sceneryClock.w)&1)==0?2.6+.35*sin(sceneryClock.x*3.9+world.z):0.);
    float minRough=mix(.045,.32,smoothstep(.85,.98,normalize(N).y));
    if(scenery==5)minRough=.135;
    if(sceneryClock.w<2. && scenery==2 && normalize(N).y>.9 && abs(world.y)<.025){
        float wet=smoothstep(.48,.72,sin(world.z*2.3+.7*sin(world.x*3.))*cos(world.x*3.1+.45*world.z));
        minRough=mix(minRough,.09,wet);mr.g*=1.-.8*wet;albedo.rgb*=1.-.28*wet;
    }
    // The unlit fallback preserves material inspection independently of the light rig.
    reflected=vec4(0);normalRough=vec4(n,clamp(mr.g*factors.y,minRough,1.));
    vec3 shown=features.w==0?albedo.rgb+e:shade(albedo.rgb,n,normalize(gl_FrontFacing?N:-N),clamp(mr.b*factors.x,0.,1.),clamp(mr.g*factors.y,minRough,1.),ao)+e;
    if(scenery==1 && sceneryClock.y==1.)shown=.19*shown+cityWindow();
    if(channel==1)shown=albedo.rgb;
    if(channel==2)shown=n*0.5+0.5;
    if(channel==3)shown=vec3(ao,mr.g*factors.y,mr.b*factors.x);
    if(channel==4)shown=e;
    color=vec4(shown,1);
}
