#include "Renderer/Pipeline.hpp"
#include "Renderer/Preview.hpp"
#include "Renderer/Program.hpp"
#include "UI/Telemetry.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <algorithm>
#include <GLFW/glfw3.h>
namespace rs {
namespace {
const glm::vec3 dirs[] = {{1, 0, 0}, {-1, 0, 0}, {0, 1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}};
const glm::vec3 ups[] = {{0, -1, 0}, {0, -1, 0}, {0, 0, 1}, {0, 0, -1}, {0, -1, 0}, {0, -1, 0}};
glm::mat4 face(glm::vec3 p, int i) { return glm::lookAt(p, p + dirs[i], ups[i]); }
void matrix(GLuint prog, int loc, const glm::mat4 &m) {
    glProgramUniformMatrix4fv(prog, loc, 1, GL_FALSE, glm::value_ptr(m));
}
} // namespace
Pipeline::Pipeline(const std::filesystem::path &root)
    : targets(root/"shaders"),post(root / "shaders"), environment(root / "shaders") {
    glCreateFramebuffers(1,&steamFbo);
    glGenQueries(1, &shadowQuery);
    glCreateSamplers(1, &compareSampler);
    glSamplerParameteri(compareSampler, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glSamplerParameteri(compareSampler, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    for (auto key : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER})
        glSamplerParameteri(compareSampler, key, GL_LINEAR);
    for (auto key : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T})
        glSamplerParameteri(compareSampler, key, GL_CLAMP_TO_EDGE);
    // Bake the display-linear chamber grade into a trilinear 3D LUT once.
    std::array<glm::vec3, 32 * 32 * 32> colors;
    for (int b = 0; b < 32; b++)
        for (int g = 0; g < 32; g++)
            for (int r = 0; r < 32; r++) {
                glm::vec3 c = glm::vec3(r, g, b) / 31.f;
                float y = glm::dot(c, glm::vec3(.2126, .7152, .0722));
                c = glm::mix(glm::vec3(y), c, .94f);
                colors[(b * 32 + g) * 32 + r] =
                    glm::clamp(c + glm::vec3(-.016f, .005f, .025f) * (4 * y * (1 - y)), 0.f, 1.f);
            }
    glCreateTextures(GL_TEXTURE_3D, 1, &lut);
    glTextureStorage3D(lut, 1, GL_RGB16F, 32, 32, 32);
    glTextureSubImage3D(lut, 0, 0, 0, 0, 32, 32, 32, GL_RGB, GL_FLOAT, colors.data());
    glTextureParameteri(lut, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(lut, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    auto s = root / "shaders";
    cull = loadCompute(s / "cull.comp");
    depthProgram = loadProgram(s / "shadow.vert", s / "shadow.frag");
    tone = loadProgram(s / "fullscreen.vert", s / "tonemap.frag");
    apertureProgram=loadProgram(s/"aperture.vert",s/"aperture.frag");
    atmosphere=loadProgram(s/"atmosphere.vert",s/"atmosphere.frag");
    sky = loadProgram(s / "fullscreen.vert", s / "probe-sky.frag");
    glCreateVertexArrays(1, &vao);
    glCreateBuffers(1, &lightBuffer);
    glNamedBufferStorage(lightBuffer, sizeof(rig.lights), nullptr, GL_DYNAMIC_STORAGE_BIT);
    glCreateFramebuffers(1, &shadowFbo);
    glNamedFramebufferDrawBuffer(shadowFbo, GL_NONE);
    glNamedFramebufferReadBuffer(shadowFbo, GL_NONE);
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);
    glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
}
Pipeline::~Pipeline() {
    glDeleteFramebuffers(1,&steamFbo);
    glDeleteTextures(1, &lut);
    glDeleteQueries(1, &shadowQuery);
    glDeleteSamplers(1, &compareSampler);
    for (auto p : {cull, depthProgram, tone, sky,atmosphere,apertureProgram})
        glDeleteProgram(p);
    glDeleteVertexArrays(1, &vao);
    GLuint buffers[] = {lightBuffer, tileBuffer};
    glDeleteBuffers(2, buffers);
    GLuint tex[] = {pointMap, spotMap,staticSpot,staticPoint,spotLayers,cachedLayers};
    glDeleteTextures(6, tex);
    glDeleteFramebuffers(1, &shadowFbo);
}
void Pipeline::load(const Lighting &lights, const std::filesystem::path &root) {
    if(bool(rig.auxiliaryCount)!=bool(lights.auxiliaryCount))shadowSize=0;
    rig = lights;governor.setEnvironment(rig.look.window);
    glNamedBufferSubData(lightBuffer, 0, sizeof(rig.lights), rig.lights.data());
    apertureLive=false;
    if(rig.apertureLight>=0){
        apertureIntensity=rig.lights[rig.apertureLight].colorIntensity.w;
        apertureLive=true;powerAperture(false);
    }
    const auto selected = root / "assets" / rig.environment;
    const auto cache = root / "build/ibl-cache";
    for (const auto &entry : std::filesystem::recursive_directory_iterator(root / "assets/environments")) {
        if (entry.path().extension() == ".hdr" && !std::filesystem::equivalent(entry.path(), selected))
            environment.load(entry.path(), cache, true);
    }
    environment.load(selected, cache);
    pendingProbe = true;
    shadowDirty = 3;
    loaded = true;
}
void Pipeline::powerAperture(bool powered){
    if(rig.apertureLight<0 || apertureLive==powered)return;
    apertureLive=powered;auto light=rig.lights[rig.apertureLight];light.colorIntensity.w=powered?apertureIntensity:0;
    updateLight(rig.apertureLight,light);
}
void Pipeline::updateLight(int index, const Light &light) {
    if (index < 0 || index >= rig.count)
        throw std::out_of_range("Invalid light index");
    auto &old = rig.lights[index];
    if (old.directionType.w != light.directionType.w)
        throw std::invalid_argument("Reload level to change light type");
    if (index == rig.point && old.positionRange != light.positionRange)
        shadowDirty |= 2;
    if (index == rig.spot && (old.positionRange != light.positionRange ||
                              old.directionType != light.directionType || old.cone.y != light.cone.y))
        shadowDirty |= 1;
    if(old.positionRange!=light.positionRange || old.directionType!=light.directionType || old.cone.y!=light.cone.y){
        for(int j=0;j<rig.auxiliaryCount;++j)if(rig.auxiliarySpots[j]==index)shadowDirty|=1;
    }
    old = light;
    glNamedBufferSubData(lightBuffer, index * sizeof(Light), sizeof(Light), &old);
}
void Pipeline::resizeShadows(int size) {
    if (size == shadowSize && (rig.auxiliaryCount==0 || spotLayers))
        return;
    shadowSize = size;
    shadowDirty = 3;
    glDeleteTextures(1, &spotMap);
    glDeleteTextures(1, &pointMap);
    glCreateTextures(GL_TEXTURE_2D, 1, &spotMap);
    glCreateTextures(GL_TEXTURE_CUBE_MAP, 1, &pointMap);
    glDeleteTextures(1,&staticSpot);glDeleteTextures(1,&staticPoint);
    glCreateTextures(GL_TEXTURE_2D,1,&staticSpot);glCreateTextures(GL_TEXTURE_CUBE_MAP,1,&staticPoint);
    glDeleteTextures(1,&spotLayers);glDeleteTextures(1,&cachedLayers);
    spotLayers=cachedLayers=0;
    {
        for(auto dest:{&spotLayers,&cachedLayers}){
            glCreateTextures(GL_TEXTURE_2D_ARRAY,1,dest);
            const int width=rig.auxiliaryCount?size:1;
            glTextureStorage3D(*dest,1,GL_DEPTH_COMPONENT32F,width,width,rig.auxiliaryCount?3:1);
            glTextureParameteri(*dest,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
            glTextureParameteri(*dest,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
            glTextureParameteri(*dest,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
            glTextureParameteri(*dest,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        }
    }
    for (auto t : {spotMap, pointMap,staticSpot,staticPoint}) {
        glTextureStorage2D(t, 1, GL_DEPTH_COMPONENT32F, size, size);
        glTextureParameteri(t, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTextureParameteri(t, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        for (auto p : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R})
            glTextureParameteri(t, p, GL_CLAMP_TO_EDGE);
    }
}
void Pipeline::shadows(Preview &preview, int count) {
    if(!shadowPending)glBeginQuery(GL_TIME_ELAPSED, shadowQuery);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo);
    glViewport(0, 0, shadowSize, shadowSize);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glClearDepth(1.);
    auto renderFace=[&](GLuint cache,GLuint live,int layer,bool refresh,const glm::mat4 &vp,glm::vec4 origin){
        bool cube=cache==staticPoint, array=cache==cachedLayers;
        auto attach=[&](GLuint tex){
            if(cube || array)glNamedFramebufferTextureLayer(shadowFbo,GL_DEPTH_ATTACHMENT,tex,0,layer);
            else glNamedFramebufferTexture(shadowFbo,GL_DEPTH_ATTACHMENT,tex,0);
        };
        if(refresh){attach(cache);glClear(GL_DEPTH_BUFFER_BIT);preview.shadow(depthProgram,vp,origin,false);}
        GLenum target=array?GL_TEXTURE_2D_ARRAY:cube?GL_TEXTURE_CUBE_MAP:GL_TEXTURE_2D;
        glCopyImageSubData(cache,target,0,0,0,layer,live,target,0,0,0,layer,shadowSize,shadowSize,1);
        attach(live);preview.shadow(depthProgram,vp,origin,true);
    };
    if (((shadowDirty|dynamicFaces) & 1) && rig.spot >= 0 && rig.spot < count) {
        auto &l = rig.lights[rig.spot];
        glm::vec3 pos(l.positionRange), d(l.directionType);
        auto up = std::abs(d.y) > .98f ? glm::vec3(0, 0, 1) : glm::vec3(0, 1, 0);
        spotMatrix = glm::perspectiveRH_ZO(2 * acosf(l.cone.y), 1.f, .05f, l.positionRange.w) *
                     glm::lookAt(pos, pos + d, up);
        renderFace(staticSpot,spotMap,0,shadowDirty&1,spotMatrix,glm::vec4(0));
    }
    for(int k=0;k<rig.auxiliaryCount;++k){
        int id=rig.auxiliarySpots[k];
        if(id>=count || !(shadowDirty || (dynamicFaces & (256u<<k))))continue;
        const auto &l=rig.lights[id];
        glm::vec3 pos(l.positionRange),dir(l.directionType);
        auto up=std::abs(dir.y)>.98f?glm::vec3(0,0,1):glm::vec3(0,1,0);
        auxiliaryVP[k]=glm::perspectiveRH_ZO(2*acosf(l.cone.y),1.f,.05f,l.positionRange.w)*glm::lookAt(pos,pos+dir,up);
        renderFace(cachedLayers,spotLayers,k,shadowDirty!=0,auxiliaryVP[k],glm::vec4(0));
    }
    if (((shadowDirty & 2)||(dynamicFaces & 126)) && rig.point >= 0 && rig.point < count) {
        auto l = rig.lights[rig.point].positionRange;
        auto proj = glm::perspectiveRH_ZO(glm::radians(90.f), 1.f, .025f, l.w);
        for (int i = 0; i < 6; ++i) {
            if((shadowDirty & 2)||(dynamicFaces & (2u<<i)))
                renderFace(staticPoint,pointMap,i,shadowDirty&2,proj*face(glm::vec3(l),i),l);
        }
    }
    dynamicFaces=0;
    if(!shadowPending)glEndQuery(GL_TIME_ELAPSED);
    shadowPending = true;
}
void Pipeline::cullLights(const glm::mat4 &v, const glm::mat4 &p, int w, int h, int count) {
    int x = (w + 15) / 16, y = (h + 15) / 16;
    if (x * y > tiles) {
        glDeleteBuffers(1, &tileBuffer);
        glCreateBuffers(1, &tileBuffer);
        tiles = x * y;
        glNamedBufferStorage(tileBuffer, GLsizeiptr(tiles) * 8, nullptr, 0);
    }
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, lightBuffer);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 1, tileBuffer);
    matrix(cull, 0, v);
    glProgramUniform2f(cull, 4, p[0][0], p[1][1]);
    glProgramUniform2i(cull, 5, w, h);
    glProgramUniform1i(cull, 6, count);
    glUseProgram(cull);
    glDispatchCompute(x, y, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
}
void Pipeline::materials(Preview &preview, const RenderSettings &s, glm::vec3 eye, int w, int count,
                         bool room) {
    auto p = preview.materialProgram();
    glProgramUniform4f(p,55,float(glfwGetTime()),float(rig.look.window),float(s.tier),float(!s.furnace)+2.f*float(!s.wetFloor));
    glProgramUniform1i(p,58,rig.look.window>=2 && s.preset==2);
    glProgramUniform3fv(p,56,1,glm::value_ptr(rig.look.surface));
    glProgramUniform3fv(p,57,1,glm::value_ptr(rig.look.emission));
    glBindSampler(6, compareSampler);
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 0, lightBuffer);
    glBindTextureUnit(6, spotMap);
    glBindTextureUnit(7, pointMap);
    environment.bind(room);
    glProgramUniform3fv(p, 24, 1, glm::value_ptr(eye));
    glProgramUniform2i(p, 25, (w + 15) / 16, count);
    glProgramUniform4i(p, 26, s.culling, s.ibl, room, s.pbr);
    glProgramUniform2i(p, 27, s.shadows ? rig.spot : -1, s.shadows ? rig.point : -1);
    matrix(p, 28, spotMatrix);
    glBindTextureUnit(12,spotLayers);glBindSampler(12,compareSampler);
    glProgramUniform1i(p,41,s.shadows?rig.auxiliaryCount:0);
    if(rig.auxiliaryCount)glProgramUniformMatrix4fv(p,42,rig.auxiliaryCount,GL_FALSE,glm::value_ptr(auxiliaryVP[0]));
    glProgramUniform3fv(p, 32, 1, glm::value_ptr(rig.boxMin));
    glProgramUniform3fv(p, 33, 1, glm::value_ptr(rig.boxMax));
    glProgramUniform3fv(p, 34, 1, glm::value_ptr(rig.probe));
}
void Pipeline::captureProbe(Preview &preview, Telemetry &ui, int count) {
    // Capture actual room geometry against the HDRI once, using the global IBL to avoid feedback.
    GLuint cube = colorCube(probeSize, specLevels), fb, depth;
    glCreateFramebuffers(1, &fb);
    glCreateRenderbuffers(1, &depth);
    glNamedRenderbufferStorage(depth, GL_DEPTH_COMPONENT32F, probeSize, probeSize);
    glNamedFramebufferRenderbuffer(fb, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    auto p = glm::perspectiveRH_ZO(glm::radians(90.f), 1.f, 150.f, .05f);
    RenderSettings capture;
    capture.shadows = true;
    for (int i = 0; i < 6; ++i) {
        auto v = face(rig.probe, i);
        cullLights(v, p, probeSize, probeSize, count);
        glNamedFramebufferTextureLayer(fb, GL_COLOR_ATTACHMENT0, cube, 0, i);
        checkFramebuffer(fb);
        glBindFramebuffer(GL_FRAMEBUFFER, fb);
        glViewport(0, 0, probeSize, probeSize);
        glDepthMask(GL_TRUE);
        glClearDepth(0);
        glClear(GL_DEPTH_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);
        environment.bind(false);
        glUseProgram(sky);
        matrix(sky, 0, glm::inverse(p * v));
        glProgramUniform3fv(sky, 4, 1, glm::value_ptr(rig.probe));
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glDepthFunc(GL_GREATER);
        materials(preview, capture, rig.probe, probeSize, count, false);
        preview.draw(p * v, 0, ui, ViewMode::Normal, {}, -1);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glGenerateTextureMipmap(cube);
    environment.filterRoom(cube);
    glDeleteFramebuffers(1, &fb);
    glDeleteRenderbuffers(1, &depth);
    glDeleteTextures(1, &cube);
    pendingProbe = false;
}
void Pipeline::drawSteam(const glm::mat4 &view,const glm::mat4 &projection,int w,int h,int tier){
    int divisor=tier>=5?4:2;
    steamLayer.size((w+divisor-1)/divisor,(h+divisor-1)/divisor);
    glNamedFramebufferTexture(steamFbo,GL_COLOR_ATTACHMENT0,steamLayer.id,0);
    glBindFramebuffer(GL_FRAMEBUFFER,steamFbo);glViewport(0,0,steamLayer.w,steamLayer.h);
    const float clear[]={0,0,0,0};glClearBufferfv(GL_COLOR,0,clear);
    glDisable(GL_DEPTH_TEST);glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA,GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(atmosphere);glBindVertexArray(vao);
    glBindTextureUnit(1,targets.depth());glBindSampler(1,0);
    matrix(atmosphere,0,view);matrix(atmosphere,4,projection);
    glProgramUniform1i(atmosphere,11,1);
    glProgramUniform4f(atmosphere,12,1.f/steamLayer.w,1.f/steamLayer.h,projection[3][2],projection[2][2]);
    for(int j=0;j<rig.look.emitters;++j){
        const auto &em=rig.look.sources[j];if(em.kind!=1)continue;
        glm::vec3 midpoint=em.center+glm::vec3(0,.5f*em.extent.y,0);
        float radius=glm::length(em.extent)+.32f;
        glm::vec4 clip=projection*view*glm::vec4(midpoint,1);
        if(clip.w < -radius || std::abs(clip.x)>clip.w+radius*(1+projection[0][0]) ||
           std::abs(clip.y)>clip.w+radius*(1+projection[1][1]))continue;
        glProgramUniform4f(atmosphere,8,em.center.x,em.center.y,em.center.z,float(glfwGetTime()));
        glProgramUniform4f(atmosphere,9,em.extent.x,em.extent.y,em.extent.z,float(em.kind));
        glProgramUniform3fv(atmosphere,10,1,glm::value_ptr(em.tint));
        glDrawArraysInstanced(GL_TRIANGLES,0,6,std::max(1,em.count/2));
    }
    glDisable(GL_BLEND);glBindFramebuffer(GL_FRAMEBUFFER,0);
}
void Pipeline::render(Preview &preview, Telemetry &ui, int w, int h, const glm::mat4 &v, glm::vec3 eye,
                      bool measure) {
    auto &s = ui.settings;
    constexpr int res[] = {256, 512, 1024, 2048}, budget[] = {4, 12, 32, 64};
    int count = s.lighting ? std::min(budget[s.preset], rig.count) : 0;
    auto p = glm::perspectiveRH_ZO(glm::radians(s.fov), float(w) / h, 150.f, .05f);
    int nativeW=w,nativeH=h;
    governor.select(s);
    auto quality=[&]{return loaded && s.governor?s.preset*(Governor::msaaTier+1)+s.tier:-1;};
    if(s.governor && loaded){
        double now=glfwGetTime();
        timers.pollReady([&](int tag,double ms){if(tag==quality())governor.observe(s,now,ms);});
    }
    w=std::max(1,int(std::round(w*s.renderScale)));h=std::max(1,int(std::round(h*s.renderScale)));
    const bool directHigh=rig.look.window>=2 && s.preset==2;
    targets.resize(w,h,directHigh?0:governor.sceneSamples(s));
    resizeShadows(res[s.preset]);
    dynamicFaces |= preview.consumeCasterChanges(rig);
    if(dynamicFaces & 128) shadowDirty=3;
    if (pendingProbe) {
        shadows(preview, rig.count);
        shadowDirty = 0;
        captureProbe(preview, ui, rig.count);
    }
    ui.beginScene();
    timers.begin(measure,eye,quality());
    const double cpuStart = measure ? glfwGetTime() : 0;
    // Geometry and lights in these levels are immutable after upload. Regenerate on
    // level replacement or resolution changes; all camera positions share the same maps.
    if (loaded && s.shadows && (shadowDirty||dynamicFaces)) {
        shadows(preview, rig.count);
        shadowDirty = 0;
    }
    timers.mark(1);
    const double afterShadow = measure ? glfwGetTime() : 0;
    if (s.mode == ViewMode::Normal && s.culling)
        cullLights(v, p, w, h, count);
    timers.mark(2);
    targets.begin(s.mode == ViewMode::Xray);
    if (loaded && ui.preview) {
        if (s.mode == ViewMode::Normal) materials(preview, s, eye, w, count, s.probe && s.ibl);
        const glm::vec4 eyeTime(eye, s.mode == ViewMode::Thermal ? float(glfwGetTime()) : 0.f);
        if (s.mode == ViewMode::Depth) glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        preview.draw(p * v, ui.channel, ui, s.mode, eyeTime);
        if(s.mode==ViewMode::Normal && rig.look.emitters && s.tier<(rig.look.window==3?2:6) && !ui.channel){
            glUseProgram(atmosphere);glBindVertexArray(vao);
            glProgramUniform1i(atmosphere,11,0);
            matrix(atmosphere,0,v);matrix(atmosphere,4,p);
            glDepthMask(GL_FALSE);glEnablei(GL_BLEND,0);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
            glColorMaski(1,GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);glColorMaski(2,GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);
            for(int j=0;j<rig.look.emitters;++j){
                const auto &em=rig.look.sources[j];
                if(em.kind==1 && (!s.steam || (rig.look.window==2 && s.tier>=2)))continue;
                glProgramUniform4f(atmosphere,8,em.center.x,em.center.y,em.center.z,float(glfwGetTime()));
                glProgramUniform4f(atmosphere,9,em.extent.x,em.extent.y,em.extent.z,float(em.kind));
                glProgramUniform3fv(atmosphere,10,1,glm::value_ptr(em.tint));
                glDrawArraysInstanced(GL_TRIANGLES,0,6,em.count/(1+s.tier/2));
            }
            glDisablei(GL_BLEND,0);glDepthMask(GL_TRUE);
            glColorMaski(1,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glColorMaski(2,GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);
        }
        if (s.mode == ViewMode::Depth) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        if (s.mode == ViewMode::Xray) {
            // Stencil records only cover samples in front of the ordinary opaque world.
            // Keep opaque depth intact so a wall between the eye and the key still occludes it.
            glEnable(GL_STENCIL_TEST);
            glStencilMask(0xff);
            glClearStencil(0);
            glClear(GL_STENCIL_BUFFER_BIT);
            glStencilFunc(GL_ALWAYS, 1, 0xff);
            glStencilOp(GL_KEEP, GL_KEEP, GL_REPLACE);
            glDepthMask(GL_FALSE);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE);
            preview.draw(p*v, 0, ui, s.mode, eyeTime, 1);
            glDisable(GL_BLEND);
            glDepthMask(GL_TRUE);
            glStencilMask(0);
            glStencilOp(GL_KEEP, GL_KEEP, GL_KEEP);
            // First draw the actual visible key surface, including uncovered areas.
            preview.draw(p*v, 0, ui, s.mode, eyeTime, 2);
            glStencilFunc(GL_EQUAL, 1, 0xff);
            glDepthFunc(GL_EQUAL);
            glDepthMask(GL_FALSE);
            glEnable(GL_BLEND);
            glBlendFunc(GL_ONE, GL_ONE);
            preview.draw(p*v, 0, ui, s.mode, eyeTime, 2);
            glDisable(GL_BLEND);
            glDisable(GL_STENCIL_TEST);
            glStencilMask(0xff);
            glDepthMask(GL_TRUE);
            glDepthFunc(GL_GREATER);
        }
    }
    timers.mark(3);
    const double afterOpaque = measure ? glfwGetTime() : 0;
    targets.resolve();
    const bool softSteam=loaded && rig.look.window==2 && s.tier>=2 && s.steam && s.mode==ViewMode::Normal && !ui.channel && !s.shadowView;
    if(softSteam)drawSteam(v,p,w,h,s.tier);
    timers.mark(4);
    GLuint image = targets.hdr();
    if (s.mode == ViewMode::Normal && loaded && !s.shadowView && !ui.channel)
        image = post.apply(targets, s, rig, p, v, spotMatrix, w, h, timers);
    else if (loaded && s.mode == ViewMode::Thermal) {
        auto thermal = s;
        thermal.gtao = thermal.contact = thermal.glass = thermal.fog = thermal.ssr = thermal.autoExposure = false;
        image = post.apply(targets, thermal, rig, p, v, spotMatrix, w, h, timers);
    } else
        for (int i = 5; i <= 12; ++i)
            timers.mark(i);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0,0,nativeW,nativeH);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glBindTextureUnit(0, image);
    glBindSampler(0, 0);
    glUseProgram(tone);
    if (s.mode != ViewMode::Normal) glBindTextureUnit(1, targets.depth());
    const bool displayBloom=directHigh && s.mode==ViewMode::Normal && loaded && !s.shadowView && !ui.channel && s.bloom && post.displayBloom;
    glBindTextureUnit(13,displayBloom?post.displayBloom:0);glBindSampler(13,0);
    glProgramUniform3fv(tone,15,1,glm::value_ptr(rig.look.bloom));
    glProgramUniform1i(tone,16,displayBloom);
    glProgramUniform1i(tone,17,softSteam);
    glBindTextureUnit(14,softSteam?steamLayer.id:0);glBindSampler(14,0);
    glProgramUniform1i(tone,14,directHigh && s.msaa && s.mode==ViewMode::Normal && !s.shadowView && !ui.channel);
    glProgramUniform1f(tone, 10, s.renderScale);
    glProgramUniform1f(tone, 9, s.dissolve);
    if(s.mode != ViewMode::Normal)glProgramUniform2f(tone, 7, p[3][2], p[2][2]);
    glProgramUniform1i(tone, 8, static_cast<int>(s.mode));
    glBindSampler(6, 0);
    glBindSampler(12, 0);
    float strength = (s.mode == ViewMode::Normal && !ui.channel && !s.shadowView) ? (.55f + .15f * s.preset) : 0.f;
    glBindTextureUnit(12, lut);
    glProgramUniform4f(tone, 5, strength * s.vignette * s.vignetteAmount, strength * s.grain * s.grainAmount*rig.look.grain,
                       strength * s.aberration * s.aberrationPixels, strength * s.grading * s.gradeAmount);
    glProgramUniform1ui(tone, 6, noiseFrame++);
    glProgramUniform1i(tone, 4, s.mode == ViewMode::Normal && loaded && !ui.channel && !s.shadowView && s.autoExposure);
    glProgramUniform1f(tone, 0, s.exposure+(s.mode==ViewMode::Normal?rig.look.exposure:0.f));
    glProgramUniform3fv(tone,11,1,glm::value_ptr(rig.look.grade));
    glProgramUniform1f(tone,12,rig.look.vignette);
    glm::vec4 vent(0);
    if(s.shimmer && rig.look.shimmer>0 && s.tier<1 && s.mode==ViewMode::Normal && rig.look.emitters){
        const auto &source=rig.look.sources[std::min(1,rig.look.emitters-1)];
        auto clip=p*v*glm::vec4(source.center+glm::vec3(0,.5f,0),1);
        if(clip.w>.25f)vent={glm::vec2(clip)/clip.w*.5f+.5f,std::min(.13f,.45f/clip.w),float(glfwGetTime())};
    }
    glProgramUniform4fv(tone,13,1,glm::value_ptr(vent));
    int debug = s.mode == ViewMode::Normal && s.shadows ? s.shadowView : 0;
    if ((debug == 1 && (rig.spot < 0 || rig.spot >= count)) ||
        (debug == 2 && (rig.point < 0 || rig.point >= count)))
        debug = 0;
    glProgramUniform1i(tone, 1, debug);
    glProgramUniform1i(tone, 2, s.tonemap && ui.channel == 0);
    glProgramUniform1f(tone, 3, rig.spot >= 0 ? rig.lights[rig.spot].positionRange.w : 1.f);
    glBindTextureUnit(6, spotMap);
    glBindTextureUnit(7, pointMap);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    if(apertureLive && (s.mode==ViewMode::Normal || s.mode==ViewMode::Wire) && !ui.channel && !s.shadowView){
        glUseProgram(apertureProgram);matrix(apertureProgram,0,p*v);
        glProgramUniform3fv(apertureProgram,4,1,glm::value_ptr(rig.aperture));
        glProgramUniform2fv(apertureProgram,5,1,glm::value_ptr(rig.apertureRadii));
        glProgramUniform3f(apertureProgram,6,1.f/nativeW,1.f/nativeH,float(glfwGetTime()));
        glProgramUniform1f(apertureProgram,7,float(s.tier<2));
        glProgramUniform1i(apertureProgram,8,s.mode==ViewMode::Wire);
        glBindTextureUnit(1,targets.depth());glBindSampler(1,0);
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDrawArrays(GL_TRIANGLE_STRIP,0,4);glDisable(GL_BLEND);
    }
    glDisable(GL_FRAMEBUFFER_SRGB);
    preview.drawSockets(p*v,eye,targets.depth(),ui,nativeW,nativeH,s.mode);
    if (shadowPending) {
        GLint ready = 0;
        glGetQueryObjectiv(shadowQuery, GL_QUERY_RESULT_AVAILABLE, &ready);
        if (ready) {
            GLuint64 ns;
            glGetQueryObjectui64v(shadowQuery, GL_QUERY_RESULT, &ns);
            refreshMs = ns * 1e-6;
            shadowPending = false;
        }
    }
    if (measure)
        cpuSections = {afterShadow - cpuStart, afterOpaque - afterShadow, glfwGetTime() - afterOpaque};
    s.gpu = timers.latest;
    s.gpu[0] = s.shadows ? refreshMs : 0;
}
void Pipeline::finishDisplay(Telemetry &ui) {
    // Include the player HUD/legend in mode GPU cost. Debug widgets and readback follow.
    timers.mark(13);
    timers.end();
    ui.endScene();
}
} // namespace rs
