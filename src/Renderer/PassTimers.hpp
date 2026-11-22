#pragma once
#include "Core/Bench.hpp"
#include <algorithm>
#include <numeric>
#include <stdexcept>
#include <glad/gl.h>
#include <array>
namespace rs {
// Read old queries only once all five passes are available. Never wait in the render loop.
class PassTimers {
    struct Slot {
        GLuint q[14]{};
        glm::vec3 eye{}; size_t frame{};
        int quality=-1;
        bool pending = false, measured = false;
    };
    std::array<Slot, 16> slots{};
    size_t cursor = 0, count = 0;
    size_t pendingCount=0;
    bool recording = false;
    std::array<double, 13> sums{};
    GpuTail tail{};std::vector<double> totals;size_t submitted=0;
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
        if (s.measured){
            ++count;
            double ms=std::accumulate(latest.begin(),latest.end(),0.);
            if(totals.size()==totals.capacity())throw std::runtime_error("GPU benchmark storage exhausted");
            totals.push_back(ms);tail.frames=count;
            if(ms>12.)++tail.above12;
            if(count==1||ms>tail.worstMs){tail.worstMs=ms;tail.worstPasses=latest;tail.eye=s.eye;tail.worstFrame=s.frame;}
        }
        --pendingCount;
        s.pending = false;
    }

  public:
    std::array<double, 13> latest{};
    // Read completed frames in submission order. An unavailable timestamp never stalls adaptation.
    template<class F> void pollReady(F &&observe){
        while(pendingCount){
            auto &s=slots[(cursor+slots.size()-pendingCount)%slots.size()];
            GLint ready=0;glGetQueryObjectiv(s.q[13],GL_QUERY_RESULT_AVAILABLE,&ready);
            if(!ready)break;
            collect(s);
            observe(s.quality,std::accumulate(latest.begin(),latest.end(),0.));
        }
    }
    PassTimers() {
        for (auto &s : slots)
            glGenQueries(14, s.q);
    }
    ~PassTimers() {
        for (auto &s : slots)
            glDeleteQueries(14, s.q);
    }
    void prepareBenchmark(){totals.reserve(500000);}
    const GpuTail& tailReport() const{return tail;}
    void begin(bool measured,glm::vec3 eye,int quality=-1) {
        auto &s = slots[cursor];
        if (s.pending) {
            GLint ready;
            glGetQueryObjectiv(s.q[13], GL_QUERY_RESULT_AVAILABLE, &ready);
            if (!ready && !measured)
                return;
            collect(s);
        }
        recording = true;
        s.quality=quality;
        s.measured = measured; s.eye=eye;if(measured)s.frame=++submitted;
        glQueryCounter(s.q[0], GL_TIMESTAMP);
    }
    void mark(int i) {
        if (recording)
            glQueryCounter(slots[cursor].q[i], GL_TIMESTAMP);
    }
    void end() {
        if (recording) {
            ++pendingCount;slots[cursor].pending = true;
            cursor = (cursor + 1) % slots.size();
            recording = false;
        }
    }
    std::array<double, 13> mean() {
        for (auto &s : slots)
            if (s.pending)
                collect(s);
        if(count){auto rank=totals.begin()+(count-1-count/100);
            std::nth_element(totals.begin(),rank,totals.end());tail.p99Ms=*rank;}
        auto m = sums;
        for (double &v : m)
            v = count ? v / count : 0;
        return m;
    }
};
} // namespace rs
