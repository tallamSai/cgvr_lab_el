#pragma once
#include <glad/gl.h>
#include <array>
namespace rs {
// Read old queries only once all five passes are available. Never wait in the render loop.
class PassTimers {
    struct Slot {
        GLuint q[14]{};
        bool pending = false, measured = false;
    };
    std::array<Slot, 16> slots{};
    size_t cursor = 0, count = 0;
    bool recording = false;
    std::array<double, 13> sums{};
    void collect(Slot &s) {
        GLuint64 a;
        glGetQueryObjectui64v(s.q[0], GL_QUERY_RESULT, &a);
        for (int i = 0; i < 13; ++i) {
            GLuint64 b;
            glGetQueryObjectui64v(s.q[i + 1], GL_QUERY_RESULT, &b);
            latest[i] = double(b - a) * 1e-6;
            a = b;
            if (s.measured)
                sums[i] += latest[i];
        }
        if (s.measured)
            ++count;
        s.pending = false;
    }

  public:
    std::array<double, 13> latest{};
    PassTimers() {
        for (auto &s : slots)
            glGenQueries(14, s.q);
    }
    ~PassTimers() {
        for (auto &s : slots)
            glDeleteQueries(14, s.q);
    }
    void begin(bool measured) {
        auto &s = slots[cursor];
        if (s.pending) {
            GLint ready;
            glGetQueryObjectiv(s.q[13], GL_QUERY_RESULT_AVAILABLE, &ready);
            if (!ready)
                return;
            collect(s);
        }
        recording = true;
        s.measured = measured;
        glQueryCounter(s.q[0], GL_TIMESTAMP);
    }
    void mark(int i) {
        if (recording)
            glQueryCounter(slots[cursor].q[i], GL_TIMESTAMP);
    }
    void end() {
        if (recording) {
            slots[cursor].pending = true;
            cursor = (cursor + 1) % slots.size();
            recording = false;
        }
    }
    std::array<double, 13> mean() {
        for (auto &s : slots)
            if (s.pending)
                collect(s);
        auto m = sums;
        for (double &v : m)
            v = count ? v / count : 0;
        return m;
    }
};
} // namespace rs
