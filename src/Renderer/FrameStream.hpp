#pragma once
#include <glad/gl.h>
#include <array>
#include <cstddef>
#include <stdexcept>
namespace rs {
// Coherent storage avoids updating bytes the GPU is still reading. A fence belongs
// to each submission slot, and is waited on only if the producer laps the GPU.
class FrameStream {
    GLuint buffer{};
    std::byte *mapped{};
    GLsizeiptr stride{}, bytes{};
    std::array<GLsync, 8> fences{};
    size_t slot{};

  public:
    FrameStream() = default;
    FrameStream(const FrameStream &) = delete;
    ~FrameStream() {
        for (auto fence : fences)
            if (fence)
                glDeleteSync(fence);
        glDeleteBuffers(1, &buffer);
    }
    void allocate(GLsizeiptr n, GLenum alignment) {
        GLint a;
        glGetIntegerv(alignment, &a);
        bytes = n;
        stride = (n + a - 1) / a * a;
        GLbitfield flags = GL_MAP_WRITE_BIT | GL_MAP_PERSISTENT_BIT | GL_MAP_COHERENT_BIT;
        glCreateBuffers(1, &buffer);
        glNamedBufferStorage(buffer, stride * fences.size(), nullptr, flags);
        mapped = static_cast<std::byte *>(glMapNamedBufferRange(buffer, 0, stride * fences.size(), flags));
        if (!mapped)
            throw std::runtime_error("Cannot map frame stream");
    }
    void *acquire(GLenum target, GLuint binding) {
        if (auto fence = fences[slot]) {
            if (glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, GL_TIMEOUT_IGNORED) == GL_WAIT_FAILED)
                throw std::runtime_error("Frame stream fence failed");
            glDeleteSync(fence);
            fences[slot] = nullptr;
        }
        glBindBufferRange(target, binding, buffer, slot * stride, bytes);
        return mapped + slot * stride;
    }
    void submitted() {
        fences[slot] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        slot = (slot + 1) % fences.size();
    }
};
} // namespace rs
