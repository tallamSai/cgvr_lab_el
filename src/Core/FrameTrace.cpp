#include "Core/FrameTrace.hpp"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <numeric>
#include <string>

namespace rs {
void FrameTrace::record(const FrameTimestamps &t, bool keep, bool focused, float gpuMs) {
    if (keep && previousStart >= 0 && !samples.empty()) {
        // Start-to-start includes work from the preceding iteration. Swap-return intervals
        // independently reveal irregularity at the WGL boundary. Neither is a scanout timestamp.
        samples[count++ % samples.size()] = {1000 * (t.start - previousStart),
                                             1000 * (t.afterSwap - previousSwap),
                                             1000 * (t.afterPoll - t.start),
                                             1000 * (t.afterScene - t.afterPoll),
                                             1000 * (t.beforeSwap - t.afterScene),
                                             1000 * (t.afterSwap - t.beforeSwap),
                                             1000 * (t.end - t.afterSwap),
                                             double(focused),
                                             gpuMs};
    }
    previousStart = t.start;
    previousSwap = t.afterSwap;
}

void FrameTrace::write(const std::filesystem::path &directory) const {
    if (!count)
        return;
    const auto path =
        directory / ("frame-trace-" +
                     std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + ".csv");
    std::ofstream output(path);
    output.exceptions(std::ios::badbit | std::ios::failbit);
    output.precision(10);
    output << "frame_ms,present_return_ms,poll_ms,scene_cpu_ms,overlay_and_capture_ms,swap_ms,limiter_ms,"
              "focused,delayed_gpu_ms\n";
    const auto kept = std::min(samples.size(), count);
    std::vector<double> intervals;
    intervals.reserve(kept);
    for (size_t i = count - kept; i < count; ++i) {
        const auto &row = samples[i % samples.size()];
        intervals.push_back(row[0]);
        for (size_t j = 0; j < row.size(); ++j)
            output << (j ? "," : "") << row[j];
        output << '\n';
    }
    output.close();
    // Sorting and I/O happen after the last frame, outside every timed interval.
    std::sort(intervals.rbegin(), intervals.rend());
    const auto slow = (kept + 99) / 100;
    const double total = std::accumulate(intervals.begin(), intervals.end(), 0.0);
    const double tail = std::accumulate(intervals.begin(), intervals.begin() + slow, 0.0);
    std::printf("trace=%s\nprofile_frames=%zu profile_seconds=%.3f average_fps=%.3f low_1pct_fps=%.3f\n",
                path.string().c_str(), kept, total / 1000, 1000 * kept / total, 1000 * slow / tail);
}
} // namespace rs
