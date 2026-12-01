#include "Renderer/Environment.hpp"
#include "Renderer/Program.hpp"
#include <stb_image.h>
#include <array>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>
#include <windows.h>
namespace rs {
namespace fs = std::filesystem;
GLuint colorCube(int size, int levels) {
    GLuint t;
    glCreateTextures(GL_TEXTURE_CUBE_MAP, 1, &t);
    glTextureStorage2D(t, levels, GL_RGBA16F, size, size);
    glTextureParameteri(t, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTextureParameteri(t, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    for (auto p : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T, GL_TEXTURE_WRAP_R})
        glTextureParameteri(t, p, GL_CLAMP_TO_EDGE);
    return t;
}
Environment::Environment(const fs::path &shaders) : program(loadCompute(shaders / "ibl.comp")) {
    diffuse = colorCube(32, 1);
    spec = colorCube(probeSize, specLevels);
    local = colorCube(probeSize, specLevels);
    glCreateTextures(GL_TEXTURE_2D, 1, &lut);
    glTextureStorage2D(lut, 1, GL_RG16F, 128, 128);
    glTextureParameteri(lut, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTextureParameteri(lut, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTextureParameteri(lut, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
}
Environment::~Environment() {
    GLuint ids[] = {diffuse, spec, lut, local};
    glDeleteTextures(4, ids);
    glDeleteProgram(program);
}
void Environment::bake(int mode, GLuint target) {
    glUseProgram(program);
    int levels = mode == 0 || mode == 2 ? 1 : specLevels;
    for (int mip = 0; mip < levels; ++mip) {
        int size = (mode == 0 ? 32 : 128) >> mip;
        if (mode == 2)
            glBindImageTexture(1, target, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RG16F);
        else
            glBindImageTexture(0, target, mip, GL_TRUE, 0, GL_WRITE_ONLY, GL_RGBA16F);
        glProgramUniform1i(program, 0, mode);
        glProgramUniform1i(program, 1, size);
        glProgramUniform1f(program, 2, float(mip) / (specLevels - 1));
        glDispatchCompute((size + 7) / 8, (size + 7) / 8, mode == 2 ? 1 : 6);
    }
    glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_TEXTURE_UPDATE_BARRIER_BIT);
}
static uint64_t hashBytes(const void *data, size_t size, uint64_t hash = 14695981039346656037ull) {
    auto p = static_cast<const uint8_t *>(data);
    while (size--) {
        hash ^= *p++;
        hash *= 1099511628211ull;
    }
    return hash;
}
void Environment::load(const fs::path &hdr, const fs::path &cache, bool cacheOnly) {
    std::ifstream src(hdr, std::ios::binary);
    std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(src), {}};
    if (bytes.empty())
        throw std::runtime_error("Missing HDRI: " + hdr.string());
    std::ifstream shader(cache.parent_path().parent_path() / "shaders/ibl.comp", std::ios::binary);
    std::string shaderText{std::istreambuf_iterator<char>(shader), {}};
    auto key = hashBytes(bytes.data(), bytes.size(), hashBytes(shaderText.data(), shaderText.size()));
    fs::create_directories(cache);
    auto file = cache / (hdr.stem().string() + "-" + std::to_string(key) + "-v1.bin");
    // Fixed dimensions and half-float payload. Validate size and checksum before uploading any mip.
    size_t words = 6 * 32 * 32 * 4 + 128 * 128 * 2;
    for (int s = 128; s; s >>= 1)
        words += 6 * s * s * 4;
    std::vector<uint16_t> payload(words);
    uint64_t checksum{};
    std::ifstream in(file, std::ios::binary);
    bool hit = in.read((char *)&checksum, sizeof checksum) && in.read((char *)payload.data(), words * 2) &&
               in.peek() == EOF && hashBytes(payload.data(), words * 2) == checksum;
    in.close();
    if (hit && cacheOnly)
        return;
    if (!hit) {
        int w, h, n;
        std::unique_ptr<float, decltype(&stbi_image_free)> pixels(
            stbi_loadf_from_memory(bytes.data(), int(bytes.size()), &w, &h, &n, 4), stbi_image_free);
        if (!pixels)
            throw std::runtime_error("HDR decode failed: " + hdr.string());
        GLuint pano;
        glCreateTextures(GL_TEXTURE_2D, 1, &pano);
        int levels = 1;
        for (int s = std::max(w, h); s > 1; s >>= 1)
            ++levels;
        glTextureStorage2D(pano, levels, GL_RGBA16F, w, h);
        glTextureSubImage2D(pano, 0, 0, 0, w, h, GL_RGBA, GL_FLOAT, pixels.get());
        glTextureParameteri(pano, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenerateTextureMipmap(pano);
        glBindTextureUnit(0, pano);
        bake(0, diffuse);
        bake(1, spec);
        bake(2, lut);
        glDeleteTextures(1, &pano);
    }
    size_t off = 0;
    auto transfer = [&](GLuint tex, int mip, int size, bool cube) {
        size_t n = size * size * (cube ? 24 : 2);
        GLenum fmt = cube ? GL_RGBA : GL_RG;
        if (!hit)
            glGetTextureImage(tex, mip, fmt, GL_HALF_FLOAT, GLsizei(n * 2), payload.data() + off);
        else if (cube)
            glTextureSubImage3D(tex, mip, 0, 0, 0, size, size, 6, fmt, GL_HALF_FLOAT, payload.data() + off);
        else
            glTextureSubImage2D(tex, mip, 0, 0, size, size, fmt, GL_HALF_FLOAT, payload.data() + off);
        off += n;
    };
    // The cache stores six consecutive faces. Array views address those layers
    // directly, including on drivers that reject multi-face DSA cube uploads.
    GLuint layers[2]{};
    if(hit){
        glGenTextures(2,layers);
        glTextureView(layers[0],GL_TEXTURE_2D_ARRAY,diffuse,GL_RGBA16F,0,1,0,6);
        glTextureView(layers[1],GL_TEXTURE_2D_ARRAY,spec,GL_RGBA16F,0,specLevels,0,6);
    }
    transfer(hit?layers[0]:diffuse, 0, 32, true);
    for (int i = 0; i < specLevels; ++i)
        transfer(hit?layers[1]:spec, i, 128 >> i, true);
    glDeleteTextures(2,layers);
    transfer(lut, 0, 128, false);
    if (!hit) {
        auto tmp = file;
        tmp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
        std::ofstream out(tmp, std::ios::binary);
        out.exceptions(std::ios::failbit | std::ios::badbit);
        checksum = hashBytes(payload.data(), words * 2);
        out.write((char *)&checksum, 8);
        out.write((char *)payload.data(), words * 2);
        out.close();
        if (!MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING))
            throw std::runtime_error("Cannot publish IBL cache");
    }
}
void Environment::filterRoom(GLuint source) {
    glBindTextureUnit(1, source);
    bake(3, local);
}
void Environment::bind(bool useRoom) const {
    glBindTextureUnit(8, diffuse);
    glBindTextureUnit(9, spec);
    glBindTextureUnit(10, lut);
    glBindTextureUnit(11, useRoom ? local : spec);
}
} // namespace rs
