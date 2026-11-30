#include "Renderer/Governor.hpp"
#include "Renderer/Post.hpp"
#include "Renderer/Program.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cstring>
namespace rs {
void Surface::size(int x, int y) {
    if (w == x && h == y)
        return;
    w = x;
    h = y;
    glDeleteTextures(1, &id);
    glCreateTextures(GL_TEXTURE_2D, 1, &id);
    glTextureStorage2D(id, 1, GL_RGBA16F, w, h);
    for (auto p : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER})
        glTextureParameteri(id, p, GL_LINEAR);
    for (auto p : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T})
        glTextureParameteri(id, p, GL_CLAMP_TO_EDGE);
}
Post::Post(const std::filesystem::path &s) {
    glassProgram = loadCompute(s / "glass.comp");
    tileDepthProgram=loadCompute(s/"ssr-depth.comp");
    ssr = loadCompute(s / "ssr.comp");
    fog = loadCompute(s / "fog.comp");
    bloom = loadCompute(s / "bloom.comp");
    adapt = loadCompute(s / "adapt.comp");
    float unit = 1;
    glCreateBuffers(1, &meter);
    glNamedBufferStorage(meter, sizeof(float), &unit, 0);
    aoProgram = loadCompute(s / "gtao.comp");
    bilateral = loadCompute(s / "bilateral.comp");
    compose = loadCompute(s / "post-compose.comp");
    uniformStream.allocate(sizeof(frame), GL_UNIFORM_BUFFER_OFFSET_ALIGNMENT);
}
Post::~Post() {
    for (auto p : {aoProgram, bilateral, compose, bloom, adapt, fog, ssr, tileDepthProgram, glassProgram})
        glDeleteProgram(p);

    glDeleteBuffers(1, &meter);
}
void Post::run(GLuint program, Surface &dst, int mode) {
    if (boundProgram != program) {
        glUseProgram(program);
        boundProgram = program;
    }
    if (program == bloom || program == fog || program == bilateral || program == aoProgram ||
        program == compose || program == ssr)
        glProgramUniform1i(program, 0, mode);
    glBindImageTexture(0, dst.id, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
    glDispatchCompute((dst.w + 7) / 8, (dst.h + 7) / 8, 1);
    glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
}
void Post::composite(GLuint program, int mode) {
    auto &dst = ping[next];
    next ^= 1;
    dst.size(width, height);
    glBindTextureUnit(0, current);
    run(program, dst, mode);
    current = dst.id;
}
GLuint Post::apply(const Targets &t, const RenderSettings &s, const Lighting &rig, const glm::mat4 &p,
                   const glm::mat4 &v, const glm::mat4 &spotVP, int w, int h, PassTimers &timers) {
    displayBloom=0;
    boundProgram = 0;
    width = w;
    height = h;
    next = 0;
    current = t.hdr();
    frame.proj = p;
    frame.invProj = glm::inverse(p);
    frame.view = v;
    frame.invView = glm::inverse(v);
    frame.spotVP = spotVP;
    frame.spot = rig.spot >= 0 ? rig.lights[rig.spot].positionRange : glm::vec4(0);
    frame.point = rig.point >= 0 ? rig.lights[rig.point].positionRange : glm::vec4(0);
    if (rig.point >= 0)
        frame.pointColor = rig.lights[rig.point].colorIntensity;
    if (rig.spot >= 0) {
        frame.spotColor = rig.lights[rig.spot].colorIntensity;
        frame.axisCone =
            glm::vec4(glm::vec3(rig.lights[rig.spot].directionType), rig.lights[rig.spot].cone.y);
    }
    frame.grade.w = float(s.shadows);
    frame.pane = rig.pane;
    frame.glass = rig.glass;
    frame.boundsLo = {rig.boxMin, 0};
    frame.boundsHi = {rig.boxMax, 0};
    frame.center = {rig.probe, 0};
    frame.params = {float(s.preset), float(glfwGetTime()), float(w), float(h)};
    std::memcpy(uniformStream.acquire(GL_UNIFORM_BUFFER, 3), &frame, sizeof(frame));
    glBindTextureUnit(1, t.depth());
    glBindTextureUnit(2, t.normal());
    glBindTextureUnit(3, t.specular());
    const bool directHigh=rig.look.window>=2 && s.preset==2;
    glProgramUniform1i(ssr,8,directHigh);
    if (s.ssr && s.ibl && s.preset > 0) {
        depthTiles.size((w+7)/8,(h+7)/8);run(tileDepthProgram,depthTiles);
        glBindTextureUnit(14,depthTiles.id);
        int div = (s.preset == 3 ? 2 : 3)+(s.tier>=(rig.look.window==3?4:rig.look.window==2?3:Governor::ssrTier));
        reflectionHits.size((w + div - 1) / div, (h + div - 1) / div);
        glBindTextureUnit(0, current);
        run(ssr, reflectionHits, 0);
        glBindTextureUnit(4, reflectionHits.id);
        composite(ssr, 1);
    }
    timers.mark(5);
    const bool contactActive = s.contact && s.lighting && rig.spot >= 0;
    if (s.gtao || contactActive) {
        const int div=s.tier>=Governor::aoTier?3:2; // Ultra retains its larger horizon sampling budget.
        occlusion.size((w + div - 1) / div, (h + div - 1) / div);
        if (s.gtao)
            run(aoProgram, occlusion, 1);
        timers.mark(6);
        contactMask.size(occlusion.w, occlusion.h);
        if (contactActive)
            run(aoProgram, contactMask, 2);
        timers.mark(7);
        glBindTextureUnit(4, occlusion.id);
        glBindTextureUnit(13, contactMask.id);
        composite(compose, (s.gtao ? 1 : 0) | (contactActive ? 2 : 0));
    } else {
        timers.mark(6);
        timers.mark(7);
    }
    timers.mark(8);
    if (s.glass && rig.glass.x > 0)
        composite(glassProgram);
    timers.mark(9);
    glProgramUniform1f(fog,8,rig.look.fog);
    glProgramUniform3fv(bloom,8,1,&rig.look.bloom.x);
    if (s.fog && s.preset >= 2) {
        int divisor = (s.preset == 3 ? 2 : 3)+(s.tier>=(rig.look.window==3?3:rig.look.window==2?4:Governor::fogTier));
        fogRaw.size((w + divisor - 1) / divisor, (h + divisor - 1) / divisor);
        run(fog, fogRaw, s.lighting ? 0 : 2);
        glBindTextureUnit(4, fogRaw.id);
        composite(fog, 1);
    }
    timers.mark(10);
    // Meter scene radiance before adding the lens bloom.
    glBindBufferBase(GL_SHADER_STORAGE_BUFFER, 5, meter);
    double now = glfwGetTime();
    if (s.autoExposure) {
        glUseProgram(adapt);
        boundProgram = adapt;
        glProgramUniform1i(adapt, 1, 4 + 4 * s.preset);
        glBindTextureUnit(0, current);
        glProgramUniform1f(adapt, 0, float(std::min(.1, now - lastTime)));
        glDispatchCompute(1, 1, 1);
        glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
    }
    timers.mark(11);
    lastTime = now;
    if (s.bloom) {
        int levels = directHigh?4:3+s.preset;
        GLuint source = current;
        for (int i = 0; i < levels; i++) {
            down[i].size(std::max(1, w >> (i + 1)), std::max(1, h >> (i + 1)));
            glBindTextureUnit(0, source);
            run(bloom, down[i], i == 0 ? 0 : 1);
            source = down[i].id;
        }
        for (int i = levels - 2; i >= 0; i--) {
            up[i].size(down[i].w, down[i].h);
            glBindTextureUnit(4, down[i].id);
            glBindTextureUnit(0, source);
            run(bloom, up[i], 2);
            source = up[i].id;
        }
        glBindTextureUnit(4, source);
        if(directHigh && s.mode==ViewMode::Normal)displayBloom=source;
        else composite(bloom, 3);
    }
    timers.mark(12);
    uniformStream.submitted();
    return current;
}
} // namespace rs
