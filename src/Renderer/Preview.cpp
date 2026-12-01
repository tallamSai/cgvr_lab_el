#include "Renderer/Preview.hpp"
#include <GLFW/glfw3.h>
#include "Geometry/MorphMesh.hpp"
#include "Renderer/Program.hpp"
#include "UI/Telemetry.hpp"
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#include <map>
#include <tuple>
#include <algorithm>
#include <cstring>
#include <glm/gtc/matrix_access.hpp>
#include <stdexcept>
namespace rs {
Preview::Preview(const fs::path &shaders)
    : outlineProgram(loadProgram(shaders/"edit-outline.vert",shaders/"edit-outline.frag")),ghostProgram(loadProgram(shaders/"socket.vert",shaders/"socket.frag")),program(loadProgram(shaders / "preview.vert", shaders / "preview.frag")),
      wireProgram(loadProgram(shaders/"diagnostic.vert", shaders/"wire.frag", shaders/"wire.geom")),
      diagnosticProgram(loadProgram(shaders/"diagnostic.vert", shaders/"diagnostic.frag")) {}
Preview::~Preview() {
    for (const auto &m : geometry) {
        glDeleteVertexArrays(1, &m.vao);
        glDeleteBuffers(1, &m.vbo);
        glDeleteBuffers(1, &m.ebo);
    }
    glDeleteSamplers(static_cast<int>(samplers.size()), samplers.data());
    glDeleteTextures(static_cast<int>(textures.size()), textures.data());
    glDeleteProgram(program);
    glDeleteProgram(ghostProgram);
    glDeleteProgram(outlineProgram);
    glDeleteProgram(wireProgram);
    glDeleteProgram(diagnosticProgram);
}
void Preview::upload(Scene scene) {
    // Bake only explicitly immutable architecture. Spatial bins retain useful culling granularity.
    std::map<std::tuple<size_t, int, int, int>, Mesh> batches;
    for (auto &node : scene.nodes)
        if (node.staticBatch && node.modes.plain()) {
            glm::mat3 linear(node.world), normal = glm::transpose(glm::inverse(linear));
            bool flip = glm::determinant(linear) < 0;
            glm::ivec3 cell(glm::floor(glm::vec3(node.world[3]) / 8.f));
            for (auto idx : node.meshes) {
                const auto &m = scene.meshes[idx];
                auto &dst = batches[{m.material, cell.x, cell.y, cell.z}];
                dst.material = m.material;
                uint32_t first = static_cast<uint32_t>(dst.vertices.size());
                for (auto vertex : m.vertices) {
                    vertex.position = glm::vec3(node.world * glm::vec4(vertex.position, 1));
                    vertex.normal = normal * vertex.normal;
                    vertex.tangent = {linear * glm::vec3(vertex.tangent),
                                      vertex.tangent.w * (flip ? -1.f : 1.f)};
                    dst.vertices.push_back(vertex);
                }
                for (size_t k = 0; k < m.indices.size(); k += 3) {
                    for (int j : {0, flip ? 2 : 1, flip ? 1 : 2})
                        dst.indices.push_back(first + m.indices[k + j]);
                }
            }
            node.meshes.clear();
        }
    for (auto &pair : batches) {
        Node n;
        n.staticBatch = true;
        n.meshes.push_back(scene.meshes.size());
        scene.nodes.push_back(std::move(n));
        scene.meshes.push_back(std::move(pair.second));
    }
    nodes = std::move(scene.nodes);
    textures.resize(scene.images.size());
    glCreateTextures(GL_TEXTURE_2D, static_cast<int>(textures.size()), textures.data());
    for (size_t i = 0; i < textures.size(); ++i) {
        auto &src = scene.images[i];
        auto tex = textures[i];
        if (src.format == Pixels::Rgba) {
            int levels = 1;
            for (int n = std::max(src.width, src.height); n > 1; n /= 2)
                ++levels;
            glTextureStorage2D(tex, levels, src.srgb ? GL_SRGB8_ALPHA8 : GL_RGBA8, src.width, src.height);
            glTextureSubImage2D(tex, 0, 0, 0, src.width, src.height, GL_RGBA, GL_UNSIGNED_BYTE,
                                src.bytes.data());
            glGenerateTextureMipmap(tex);
        } else {
            const GLenum format = src.format == Pixels::BC5 ? GL_COMPRESSED_RG_RGTC2
                                  : src.srgb                ? GL_COMPRESSED_SRGB_ALPHA_BPTC_UNORM
                                                            : GL_COMPRESSED_RGBA_BPTC_UNORM;
            glTextureStorage2D(tex, static_cast<int>(src.levels.size()), format, src.width, src.height);
            for (unsigned l = 0; l < src.levels.size(); ++l) {
                const auto &mip = src.levels[l];
                glCompressedTextureSubImage2D(tex, l, 0, 0, std::max(1, src.width >> l),
                                              std::max(1, src.height >> l), format,
                                              static_cast<int>(mip.size), src.bytes.data() + mip.offset);
            }
        }
    }
    float anisotropy = 1;
    if (GLAD_GL_EXT_texture_filter_anisotropic)
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &anisotropy);
    std::map<std::array<int, 4>, unsigned> cache;
    for (auto &m : scene.materials) {
        Surface surf{};
        surf.material = std::move(m);
        for (int c = 0; c < Channels; ++c) {
            auto &b = surf.material.maps[c];
            if (b.image < 0)
                continue;
            auto key = std::array{b.wrapS, b.wrapT, b.minFilter, b.magFilter};
            auto [it, fresh] = cache.emplace(key, 0);
            if (fresh) {
                auto &s = it->second;
                glCreateSamplers(1, &s);
                samplers.push_back(s);
                glSamplerParameteri(s, GL_TEXTURE_WRAP_S, b.wrapS);
                glSamplerParameteri(s, GL_TEXTURE_WRAP_T, b.wrapT);
                glSamplerParameteri(s, GL_TEXTURE_MIN_FILTER, b.minFilter);
                glSamplerParameteri(s, GL_TEXTURE_MAG_FILTER, b.magFilter);
                if (GLAD_GL_EXT_texture_filter_anisotropic)
                    glSamplerParameterf(s, GL_TEXTURE_MAX_ANISOTROPY_EXT, std::min(8.f, anisotropy));
            }
            surf.samplers[c] = it->second;
            surf.xyNormal[c] = scene.images[b.image].format == Pixels::BC5;
        }
        surfaces.push_back(std::move(surf));
    }
    ghosts.reserve(scene.sockets.size());
    geometry.resize(scene.meshes.size());
    for (size_t i = 0; i < geometry.size(); ++i) {
        const auto &src = scene.meshes[i];
        auto &g = geometry[i];
        g.count = static_cast<int>(src.indices.size());
        g.material = src.material;
        g.lo = g.hi = src.vertices.front().position;
        for (const auto &vertex : src.vertices) {
            g.lo = glm::min(g.lo, vertex.position);
            g.hi = glm::max(g.hi, vertex.position);
        }
        glCreateVertexArrays(1, &g.vao);
        glCreateBuffers(1, &g.vbo);
        glCreateBuffers(1, &g.ebo);
        g.dynamic=src.deformable;
        if(g.dynamic) glNamedBufferData(g.vbo,src.vertices.size()*sizeof(Vertex),src.vertices.data(),GL_STREAM_DRAW);
        else glNamedBufferStorage(g.vbo,src.vertices.size()*sizeof(Vertex),src.vertices.data(),0);
        glNamedBufferStorage(g.ebo, src.indices.size() * sizeof(uint32_t), src.indices.data(), 0);
        glVertexArrayVertexBuffer(g.vao, 0, g.vbo, 0, sizeof(Vertex));
        glVertexArrayElementBuffer(g.vao, g.ebo);
        auto attribute = [&](unsigned loc, int size, unsigned offset) {
            glEnableVertexArrayAttrib(g.vao, loc);
            glVertexArrayAttribFormat(g.vao, loc, size, GL_FLOAT, GL_FALSE, offset);
            glVertexArrayAttribBinding(g.vao, loc, 0);
        };
        attribute(0, 3, offsetof(Vertex, position));
        attribute(1, 3, offsetof(Vertex, normal));
        attribute(2, 4, offsetof(Vertex, tangent));
        attribute(3, 2, offsetof(Vertex, uv));
        attribute(4, 2, offsetof(Vertex, uv) + sizeof(glm::vec2));
    }
    for (size_t n = 0; n < nodes.size(); ++n)
        for (auto mesh : nodes[n].meshes) {
            Instance instance{mesh, n};
            updateBounds(instance);
            instances.push_back(instance);
        }
    std::sort(instances.begin(), instances.end(), [&](const Instance &a, const Instance &b) {
        return std::tie(geometry[a.mesh].material, a.mesh) < std::tie(geometry[b.mesh].material, b.mesh);
    });
    for(size_t k=0;k<instances.size();++k){
        const auto &i=instances[k];
        if(nodes[i.node].outline)outlined.push_back(k);
        const auto &m=nodes[i.node].modes;
        if(nodes[i.node].viewerGroup>=0)candidates[8].push_back(k);
        for(int mode=0;mode<5;++mode){
            if(!m.visible(ViewMode(mode)))continue;
            int list=mode;
            if(mode==int(ViewMode::Xray) && (m.xrayReveal || m.xrayHidden || m.xrayTransparent))
                list=(m.xrayHidden || m.xrayReveal)?6:5;
            candidates[list].push_back(k);
        }
        if(m.visible(ViewMode::Normal)){
            bool dynamic=scene.meshes[i.mesh].deformable;casterLists[dynamic].push_back(k);
            if(!dynamic)candidates[7].push_back(k);
        }
    }
    touched.resize(nodes.size());
    visible.reserve(instances.size());
    matrices.allocate(std::max<size_t>(1, instances.size()) * sizeof(glm::mat4),
                      GL_SHADER_STORAGE_BUFFER_OFFSET_ALIGNMENT);
}
size_t Preview::uploadDeformation(size_t meshIndex, MorphMesh &shape) {
    if(!shape.dirty()) return 0;
    const auto &vertices=shape.geometry().vertices;
    const auto bytes=vertices.size()*sizeof(Vertex);
    auto &g=geometry[meshIndex];
    // Replace the store so pending draws can finish reading its previous contents.
    glNamedBufferData(g.vbo,bytes,nullptr,GL_STREAM_DRAW);
    glNamedBufferSubData(g.vbo,0,bytes,vertices.data());
    g.lo=shape.collider().lo; g.hi=shape.collider().hi;
    for(auto &instance:instances) if(instance.mesh==meshIndex){
        if(!instance.moved){instance.oldCenter=instance.center;instance.oldExtent=instance.extent;}
        instance.moved=true;
        updateBounds(instance);
        castersChanged=true;
    }
    shape.uploaded();
    return bytes;
}
void Preview::socketState(size_t id,glm::vec3 pos,bool matched,ModeVisibility modes){
    for(auto &g:ghosts)if(g.mesh==id){g.matched=matched;return;}
    ghosts.push_back({id,pos,matched,modes});
}
void Preview::drawSockets(const glm::mat4 &vp,glm::vec3 eye,unsigned depth,Telemetry &stats,int width,int height,ViewMode mode) const{
    if(ghosts.empty() && outlined.empty())return;
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glEnable(GL_FRAMEBUFFER_SRGB);glUseProgram(ghostProgram);
    glProgramUniformMatrix4fv(ghostProgram,0,1,GL_FALSE,glm::value_ptr(vp));
    glProgramUniform2f(ghostProgram,6,float(width),float(height));
    glProgramUniform3fv(ghostProgram,5,1,glm::value_ptr(eye));glBindTextureUnit(15,depth);
    glProgramUniform1f(ghostProgram, 7, float(glfwGetTime()));
    for(const auto &s:ghosts){
        if((storyGhosts && int(s.mesh)!=storyGhost) || !s.modes.visible(mode))continue;
        glProgramUniform4f(ghostProgram,4,s.position.x,s.position.y,s.position.z,int(s.mesh)==bridgeGhost?(bridgeGhost==placementGhost?1.f:-1.f):float(s.matched || int(s.mesh)==placementGhost));
        const auto &g=geometry[s.mesh];
        glBindVertexArray(g.vao);glDrawElements(GL_TRIANGLES,g.count,GL_UNSIGNED_INT,nullptr);
        ++stats.draws;stats.triangles+=g.count/3;
    }
    if(mode==ViewMode::Normal && !outlined.empty()){
        glUseProgram(outlineProgram);glCullFace(GL_FRONT);
        glProgramUniformMatrix4fv(outlineProgram,0,1,GL_FALSE,glm::value_ptr(vp));
        glProgramUniform2f(outlineProgram,8,float(width),float(height));
        glProgramUniform1f(outlineProgram,9,float(glfwGetTime()));
        for(size_t k:outlined){
            const auto &i=instances[k];const auto &n=nodes[i.node];
            if(!n.enabled || !n.outline || !n.modes.visible(mode))continue;
            glProgramUniformMatrix4fv(outlineProgram,4,1,GL_FALSE,glm::value_ptr(n.world));
            const auto &g=geometry[i.mesh];
            glBindVertexArray(g.vao);glDrawElements(GL_TRIANGLES,g.count,GL_UNSIGNED_INT,nullptr);
            ++stats.draws;stats.triangles+=g.count/3;
        }
        glCullFace(GL_BACK);
    }
    glDisable(GL_CULL_FACE);glDisable(GL_BLEND);glDisable(GL_FRAMEBUFFER_SRGB);
}
void Preview::updateBounds(Instance &i) {
    auto &g = geometry[i.mesh];
    auto &m = nodes[i.node].world;
    auto half = (g.hi - g.lo) * .5f;
    i.center = glm::vec3(m * glm::vec4((g.lo + g.hi) * .5f, 1));
    i.extent = glm::abs(glm::vec3(m[0])) * half.x + glm::abs(glm::vec3(m[1])) * half.y +
               glm::abs(glm::vec3(m[2])) * half.z;
    i.flipped = glm::determinant(glm::mat3(m)) < 0;
}
void Preview::studioBounds(glm::vec3 &low,glm::vec3 &high) const {
    low=glm::vec3(1e6f);high=-low;
    for(auto &i:instances){
        const auto &n=nodes[i.node];
        if(n.viewerGroup!=viewerGroup || n.lod!=0 || !n.enabled)continue;
        low=glm::min(low,i.center-i.extent);high=glm::max(high,i.center+i.extent);
    }
}
void Preview::relocateProp(size_t root,const glm::mat4 &pose,glm::vec3 delta){
    setNodeLocal(root,pose);
    for(size_t k=root;k<nodes.size() && (k==root || nodes[k].parent>=int(root));++k)
        nodes[k].lodOrigin+=delta;
}
void Preview::setEnabled(size_t node,bool enabled){
    if(nodes[node].enabled==enabled)return;
    nodes[node].enabled=enabled;
    for(auto &i:instances)if(i.node==node){i.oldCenter=i.center;i.oldExtent=i.extent;i.moved=true;castersChanged=true;}
}
void Preview::setNodeLocal(size_t index, const glm::mat4 &local) {
    auto &root = nodes.at(index);
    if (root.staticBatch)
        throw std::invalid_argument("Baked architecture is immutable");
    if (root.local == local)
        return;
    std::fill(touched.begin(), touched.end(), 0);
    root.local = local;
    touched[index] = 1;
    for (size_t k = index; k < nodes.size(); ++k) {
        auto &n = nodes[k];
        if (n.parent >= 0 && touched[n.parent])
            touched[k] = 1;
        if (touched[k])
            n.world = n.parent < 0 ? n.local : nodes[n.parent].world * n.local;
    }
    for (auto &i : instances)
        if (touched[i.node]) {
            if (!i.moved) {
                i.oldCenter = i.center;
                i.oldExtent = i.extent;
            }
            i.moved = true;
            updateBounds(i);
            castersChanged = true;
        }
}
unsigned Preview::consumeCasterChanges(const Lighting &rig) {
    if (!castersChanged)
        return 0;
    unsigned mask = 0;
    for (auto &i : instances)
        if (i.moved) {
            if(!geometry[i.mesh].dynamic) mask |= 128;
            for (int bit = 0; bit < 2+rig.auxiliaryCount; ++bit) {
                int id = bit == 0 ? rig.spot : bit == 1 ? rig.point : rig.auxiliarySpots[bit-2];
                if (id < 0)
                    continue;
                auto &light = rig.lights[id];
                auto overlaps = [&](glm::vec3 center, glm::vec3 extent) {
                    auto d = center - glm::vec3(light.positionRange);
                    auto nearest = glm::max(glm::abs(d) - extent, glm::vec3(0));
                    if (glm::dot(nearest, nearest) > light.positionRange.w * light.positionRange.w)
                        return false;
                    if (bit == 1)
                        return true;
                    float axial = glm::dot(d, glm::vec3(light.directionType)), r = glm::length(extent);
                    float radial = sqrtf(std::max(0.f, glm::dot(d, d) - axial * axial)), c = light.cone.y;
                    return axial + r >= 0 && radial * c - axial * sqrtf(std::max(0.f, 1 - c * c)) <= r;
                };
                if (overlaps(i.oldCenter, i.oldExtent) || overlaps(i.center, i.extent))
                {
                    if(bit!=1){mask|=(bit==0?1u:256u<<(bit-2));continue;}
                    for(int f=0;f<6;++f){
                        auto inFace=[&](glm::vec3 c,glm::vec3 e){
                            auto d=c-glm::vec3(light.positionRange);
                            int axis=f/2;
                            float far=(f%2?-1.f:1.f)*d[axis]+e[axis];
                            return far>=0 && far>=std::abs(d[(axis+1)%3])-e[(axis+1)%3] &&
                                            far>=std::abs(d[(axis+2)%3])-e[(axis+2)%3];
                        };
                        if(inFace(i.oldCenter,i.oldExtent)||inFace(i.center,i.extent))mask|=2u<<f;
                    }
                }
            }
            i.moved = false;
        }
    castersChanged = false;
    return mask;
}
void Preview::draw(const glm::mat4 &vp, int channel, Telemetry &stats, ViewMode mode,
                   glm::vec4 eyeTime, int layer) const {
    const bool diagnostic = mode != ViewMode::Normal;
    const GLuint shader = mode == ViewMode::Wire ? wireProgram : diagnostic ? diagnosticProgram : program;
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glUseProgram(shader);
    glProgramUniformMatrix4fv(shader, 0, 1, GL_FALSE, glm::value_ptr(vp));
    if (!diagnostic) glProgramUniform1i(shader, 23, channel);
    else if (mode != ViewMode::Wire) {
        glProgramUniform4fv(shader, 6, 1, glm::value_ptr(eyeTime));
        glProgramUniform1i(shader, 7, static_cast<int>(mode));
    }
    size_t lastMaterial = SIZE_MAX;
    // Clip-control uses 0 <= z <= w, including in the reverse-Z camera.
    const auto x = glm::row(vp, 0), y = glm::row(vp, 1), z = glm::row(vp, 2), w = glm::row(vp, 3);
    const glm::vec4 planes[] = {w + x, w - x, w + y, w - y, z, w - z};
    visible.clear();
    auto *stream = static_cast<std::byte *>(matrices.acquire(GL_SHADER_STORAGE_BUFFER, 4));
    const int list=layer<0 ? 7 : viewerBeauty && mode==ViewMode::Normal ? 8 : layer>0 ? 4+layer : int(mode);
    for (size_t k : candidates[list]) {
        const auto &i = instances[k];
        const auto &node=nodes[i.node];
        if(!node.enabled || node.viewerGroup!=viewerGroup)continue;
        if(layer>=0 && node.drawDistance>0){
            auto nearest=glm::max(glm::abs(glm::vec3(eyeTime)-i.center)-i.extent,glm::vec3(0));
            if(glm::dot(nearest,nearest)>node.drawDistance*node.drawDistance)continue;
        }
        if(node.lod>=0){
            float distance=glm::distance(glm::vec3(eyeTime),node.lodOrigin);
            int desired=distance<node.lodRadius*4?0:distance<node.lodRadius*9?1:2;
            if(node.lod!=(viewerGroup>=0?0:layer<0?1:desired))continue;
        }
        bool outside = false;
        for (auto plane : planes) {
            auto n = glm::vec3(plane);
            if (glm::dot(n, i.center) + plane.w + glm::dot(glm::abs(n), i.extent) < 0) {
                outside = true;
                break;
            }
        }
        if (outside)
            continue;
        std::memcpy(stream + visible.size() * sizeof(glm::mat4), &nodes[i.node].world, sizeof(glm::mat4));
        visible.push_back(k);
    }
    for (size_t start = 0; start < visible.size();) {
        const auto &first = instances[visible[start]];
        size_t end = start + 1;
        while (end < visible.size() && instances[visible[end]].mesh == first.mesh &&
               instances[visible[end]].flipped == first.flipped &&
               (!diagnostic || (nodes[instances[visible[end]].node].modes.temperature == nodes[first.node].modes.temperature &&
                nodes[instances[visible[end]].node].modes.canInteract(mode) == nodes[first.node].modes.canInteract(mode) &&
                nodes[instances[visible[end]].node].modes.xrayTransparent == nodes[first.node].modes.xrayTransparent)))
            ++end;
        const auto &g = geometry[first.mesh];
        glProgramUniform1f(shader,36,nodes[first.node].reveal);
        glProgramUniform1i(shader, 4, static_cast<int>(start));
        const auto &s = surfaces[g.material];
        const auto &m = s.material;
        glFrontFace(first.flipped ? GL_CW : GL_CCW);
        if (lastMaterial != g.material) {
            lastMaterial = g.material;
            if (m.doubleSided)
                glDisable(GL_CULL_FACE);
            else
                glEnable(GL_CULL_FACE);
            if (diagnostic) {
                if(mode==ViewMode::Thermal){
                    const auto &ao=m.maps[Occlusion];
                    glBindTextureUnit(1,ao.image<0?0:textures[ao.image]);glBindSampler(1,s.samplers[Occlusion]);
                    glProgramUniform1i(shader,10,ao.image<0?-1:ao.uv);
                }
                const auto &base = m.maps[0];
                glBindTextureUnit(0, base.image < 0 ? 0 : textures[base.image]);
                glBindSampler(0, s.samplers[0]);
                glProgramUniform2f(shader, 8, m.alpha == "MASK" ? m.cutoff : -1.f, m.base.a);
                glProgramUniform1i(shader, 9, base.image < 0 ? -1 : base.uv);
            } else {
            int uv[Channels];
            for (int c = 0; c < Channels; ++c) {
                const auto &b = m.maps[c];
                uv[c] = b.image < 0 ? -1 : b.uv;
                glBindTextureUnit(c, b.image < 0 ? 0 : textures[b.image]);
                glBindSampler(c, s.samplers[c]);
            }
            glProgramUniform1iv(shader, 10, Channels, uv);
            glProgramUniform4fv(shader, 16, 1, glm::value_ptr(m.base));
            glProgramUniform1i(shader,54,m.scenery);
            glProgramUniform3fv(shader, 17, 1, glm::value_ptr(m.emission));
            glProgramUniform4f(shader, 18, m.metallic, m.roughness, m.normalScale, m.occlusionStrength);
            glProgramUniform1f(shader, 19, m.alpha == "MASK" ? m.cutoff : -1.f);
            glProgramUniform1i(shader, 20, s.xyNormal[Normal]);
            }
        }
        if (diagnostic) {
            const auto &policy = nodes[first.node].modes;
            glProgramUniform4f(shader, 5, m.scenery==3?96.f:m.scenery==1?10.f:policy.temperature, mode == ViewMode::Thermal ? (m.roughness - m.metallic) : float(policy.canInteract(mode)),
                               mode == ViewMode::Wire ? float(policy.xrayTransparent) : float(layer),
                               stats.settings.wireWidth);
        }
        glBindVertexArray(g.vao);
        glDrawElementsInstanced(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr,
                                static_cast<int>(end - start));
        ++stats.draws;
        stats.triangles += g.count / 3 * static_cast<int>(end - start);
        start = end;
    }
    matrices.submitted();
    glFrontFace(GL_CCW);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glBindVertexArray(0);
    glUseProgram(0);
    for (int i = 0; i < Channels; ++i)
        glBindSampler(i, 0);
}
void Preview::shadow(unsigned shader, const glm::mat4 &vp, glm::vec4 originRange,bool dynamic) const {
    glUseProgram(shader);
    glDisable(GL_CULL_FACE);
    glProgramUniformMatrix4fv(shader, 0, 1, GL_FALSE, glm::value_ptr(vp));
    glProgramUniform4fv(shader, 8, 1, glm::value_ptr(originRange));
    auto x=glm::row(vp,0),y=glm::row(vp,1),z=glm::row(vp,2),w=glm::row(vp,3);
    glm::vec4 planes[]={w+x,w-x,w+y,w-y,z,w-z};
    for(size_t id:casterLists[dynamic]){
        const auto &inst=instances[id];
        if(nodes[inst.node].viewerGroup!=viewerGroup || !nodes[inst.node].enabled || (nodes[inst.node].lod>=0 && nodes[inst.node].lod!=1))continue;
        const auto &g=geometry[inst.mesh];
        bool outside=false;
        for(auto p:planes)if(glm::dot(glm::vec3(p),inst.center)+p.w+glm::dot(glm::abs(glm::vec3(p)),inst.extent)<0){outside=true;break;}
        if(outside)continue;
        glProgramUniformMatrix4fv(shader,4,1,GL_FALSE,glm::value_ptr(nodes[inst.node].world));
            const auto &s = surfaces[g.material];
            const auto &m = s.material;
            const auto &b = m.maps[Base];
            glBindTextureUnit(0, b.image < 0 ? 0 : textures[b.image]);
            glBindSampler(0, s.samplers[Base]);
            glProgramUniform1i(shader, 9, b.image < 0 ? -1 : b.uv);
            glProgramUniform2f(shader, 10, m.base.a, m.alpha == "MASK" ? m.cutoff : -1.f);
            glBindVertexArray(g.vao);
            glDrawElements(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr);
    }
    glBindSampler(0, 0);
}
void captureFrame(const fs::path &filename, int w, int h) {
    fs::create_directories(filename.parent_path());
    std::vector<unsigned char> pixels(size_t(w) * h * 4);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
    stbi_flip_vertically_on_write(1);
    if (!stbi_write_png(filename.string().c_str(), w, h, 4, pixels.data(), w * 4))
        throw std::runtime_error("Screenshot write failed");
}
} // namespace rs
