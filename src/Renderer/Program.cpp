#include "Renderer/Program.hpp"
#include <glad/gl.h>
#include <fstream>
#include <iterator>
#include <stdexcept>
namespace rs {
namespace fs = std::filesystem;
namespace {
unsigned compile(const fs::path &path, GLenum type) {
    std::ifstream in(path);
    if (!in)
        throw std::runtime_error("Missing shader: " + path.string());
    std::string text{std::istreambuf_iterator<char>(in), {}};
    const std::string include = "#include \"post-common.glsl\"";
    auto at = text.find(include);
    if (at != std::string::npos) {
        std::ifstream common(path.parent_path() / "post-common.glsl");
        if (!common)
            throw std::runtime_error("Missing post-common.glsl");
        text.replace(at, include.size(), std::string(std::istreambuf_iterator<char>(common), {}));
    }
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
unsigned loadCompute(const fs::path &file) {
    GLuint shader = compile(file, GL_COMPUTE_SHADER), p = glCreateProgram();
    glAttachShader(p, shader);
    glLinkProgram(p);
    glDeleteShader(shader);
    GLint ok;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[4096]{};
        glGetProgramInfoLog(p, sizeof log, nullptr, log);
        glDeleteProgram(p);
        throw std::runtime_error(file.string() + log);
    }
    return p;
}
unsigned loadProgram(const fs::path &vertex, const fs::path &fragment, const fs::path &geometry) {
    unsigned vert = compile(vertex, GL_VERTEX_SHADER);
    unsigned frag = 0, geom = 0;
    try {
        frag = compile(fragment, GL_FRAGMENT_SHADER);
        if (!geometry.empty()) geom = compile(geometry, GL_GEOMETRY_SHADER);
    } catch (...) {
        glDeleteShader(vert);
        if (frag) glDeleteShader(frag);
        throw;
    }
    unsigned program = glCreateProgram();
    glAttachShader(program, vert);
    glAttachShader(program, frag);
    if (geom) { glAttachShader(program, geom); glDeleteShader(geom); }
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
    return program;
}
} // namespace rs
