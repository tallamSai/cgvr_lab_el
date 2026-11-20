#include "Renderer/Preview.hpp"
#include "UI/Telemetry.hpp"
#include <glad/gl.h>
#include <glm/gtc/type_ptr.hpp>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>
#include <fstream>
#include <iterator>
#include <map>
#include <stdexcept>
namespace rs {
namespace {
unsigned compile(const fs::path &path, GLenum type) {
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("Missing shader: " + path.string());
    std::string text{std::istreambuf_iterator<char>(in), {}};
    const char *src = text.c_str();
    GLuint id = glCreateShader(type);
    glShaderSource(id, 1, &src, nullptr);
    glCompileShader(id);
    int ok;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096]{};
        glGetShaderInfoLog(id, sizeof log, nullptr, log);
        glDeleteShader(id);
        throw std::runtime_error(path.string() + ": " + log);
    }
    return id;
}
} // namespace
Preview::Preview(const fs::path &shaders) {
    unsigned vert = compile(shaders / "preview.vert", GL_VERTEX_SHADER);
    unsigned frag = 0;
    try {
        frag = compile(shaders / "preview.frag", GL_FRAGMENT_SHADER);
    } catch (...) {
        glDeleteShader(vert);
        throw;
    }
    program = glCreateProgram();
    glAttachShader(program, vert);
    glAttachShader(program, frag);
    glLinkProgram(program);
    glDeleteShader(vert);
    glDeleteShader(frag);
    int ok;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096]{};
        glGetProgramInfoLog(program, sizeof log, nullptr, log);
        glDeleteProgram(program);
        throw std::runtime_error(log);
    }
}
Preview::~Preview() {
    for (const auto &m : geometry) {
        glDeleteVertexArrays(1, &m.vao);
        glDeleteBuffers(1, &m.vbo);
        glDeleteBuffers(1, &m.ebo);
    }
    glDeleteSamplers(static_cast<int>(samplers.size()), samplers.data());
    glDeleteTextures(static_cast<int>(textures.size()), textures.data());
    glDeleteProgram(program);
}
void Preview::upload(Scene scene) {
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
    geometry.resize(scene.meshes.size());
    for (size_t i = 0; i < geometry.size(); ++i) {
        const auto &src = scene.meshes[i];
        auto &g = geometry[i];
        g.count = static_cast<int>(src.indices.size());
        g.material = src.material;
        glCreateVertexArrays(1, &g.vao);
        glCreateBuffers(1, &g.vbo);
        glCreateBuffers(1, &g.ebo);
        glNamedBufferStorage(g.vbo, src.vertices.size() * sizeof(Vertex), src.vertices.data(), 0);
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
}
void Preview::draw(const glm::mat4 &vp, int channel, Telemetry &stats) const {
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_FRAMEBUFFER_SRGB);
    glUseProgram(program);
    glProgramUniformMatrix4fv(program, 0, 1, GL_FALSE, glm::value_ptr(vp));
    glProgramUniform1i(program, 23, channel);
    for (const auto &node : nodes) {
        if (node.meshes.empty())
            continue;
        glProgramUniformMatrix4fv(program, 4, 1, GL_FALSE, glm::value_ptr(node.world));
        for (auto index : node.meshes) {
            const auto &g = geometry[index];
            const auto &s = surfaces[g.material];
            const auto &m = s.material;
            if (m.doubleSided)
                glDisable(GL_CULL_FACE);
            else
                glEnable(GL_CULL_FACE);
            glFrontFace(glm::determinant(glm::mat3(node.world)) < 0 ? GL_CW : GL_CCW);
            int uv[Channels];
            for (int c = 0; c < Channels; ++c) {
                const auto &b = m.maps[c];
                uv[c] = b.image < 0 ? -1 : b.uv;
                glBindTextureUnit(c, b.image < 0 ? 0 : textures[b.image]);
                glBindSampler(c, s.samplers[c]);
            }
            glProgramUniform1iv(program, 10, Channels, uv);
            glProgramUniform4fv(program, 16, 1, glm::value_ptr(m.base));
            glProgramUniform3fv(program, 17, 1, glm::value_ptr(m.emission));
            glProgramUniform4f(program, 18, m.metallic, m.roughness, m.normalScale, m.occlusionStrength);
            glProgramUniform1f(program, 19, m.alpha == "MASK" ? m.cutoff : -1.f);
            glProgramUniform1i(program, 20, s.xyNormal[Normal]);
            glBindVertexArray(g.vao);
            glDrawElements(GL_TRIANGLES, g.count, GL_UNSIGNED_INT, nullptr);
            ++stats.draws;
            stats.triangles += g.count / 3;
        }
    }
    glFrontFace(GL_CCW);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FRAMEBUFFER_SRGB);
    glBindVertexArray(0);
    glUseProgram(0);
    for (int i = 0; i < Channels; ++i)
        glBindSampler(i, 0);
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
