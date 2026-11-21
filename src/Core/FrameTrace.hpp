#pragma once

#include <array>
#include <cstddef>
#include <filesystem>
#include <vector>

namespace rs {
struct FrameTimestamps {
    double start, afterPoll, afterScene, beforeSwap, afterSwap, end;
};

// Finite runs retain every sample. Interactive profiling uses a bounded circular history.
class FrameTrace {
  public:
    explicit FrameTrace(std::size_t capacity) : samples(capacity) {}
    void record(const FrameTimestamps &t, bool keep, bool focused, float lastGpuMs);
    void write(const std::filesystem::path &directory) const;

  private:
    std::vector<std::array<double, 9>> samples;
    std::size_t count = 0;
    double previousStart = -1, previousSwap = -1;
};
} // namespace rs
