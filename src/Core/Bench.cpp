#include "Core/Bench.hpp"
#include <glm/gtc/matrix_transform.hpp>
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <algorithm>
#include <functional>
#include <string>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <stdexcept>
namespace rs {
glm::mat4 Bench::view(double now, glm::vec3 &eye) {
    if (start < 0)
        start = previous = now;
    const double t = std::min(1.0, (now - start) / 45.0) * 6.28318530718;
    eye = {float(2.25 * std::sin(t)), float(1.55 + 0.23 * std::sin(2 * t)), float(3.65 + 0.85 * std::cos(t))};
    glm::vec3 target(0,1,-1);
    if(room==3){
        // Sample both decks and the powered gateway over the same closed lab tour.
        eye={float(1.34*std::sin(t)),float(1.96+.22*std::sin(2*t)),float(.65+3.55*std::cos(t))};
        target={float(.55*std::sin(t)),1.74f,-4.76f};
    }else if(room){
        // Stay in the visitor aisle for the full loop, away from the vessels and bench.
        eye={float(.38+.52*std::sin(t)),float(1.55+.14*std::sin(2*t)),float(2.86+.63*std::cos(t))};
        target=room==1?glm::vec3(-.50,1.24,-2.55):glm::vec3(.11,1.55,-2.41);
        target.x+=float(1.07*std::sin(t));
    }
    return glm::lookAt(eye, target, glm::vec3(0, 1, 0));
}
bool Bench::complete(double now) {
    if (times.size() == times.capacity())
        throw std::runtime_error("Benchmark frame storage exhausted");
    if(governorEnabled && previous-start<3.)++skippedLowFrames;
    times.push_back((now - previous) * 1000);
    previous = now;
    return now - start >= 45;
}
// WDDM accounts dedicated allocations by process and adapter. Query outside the timed loop.
static double dedicatedMB() {
    PDH_HQUERY q{};
    PDH_HCOUNTER c{};
    if (PdhOpenQueryW(nullptr, 0, &q) != ERROR_SUCCESS)
        return -1;
    const std::wstring path =
        L"\\GPU Process Memory(pid_" + std::to_wstring(GetCurrentProcessId()) + L"_*)\\Dedicated Usage";
    double mb = -1;
    if (PdhAddEnglishCounterW(q, path.c_str(), 0, &c) == ERROR_SUCCESS &&
        PdhCollectQueryData(q) == ERROR_SUCCESS) {
        DWORD bytes = 0, count = 0;
        if (PdhGetFormattedCounterArrayW(c, PDH_FMT_LARGE, &bytes, &count, nullptr) == PDH_MORE_DATA) {
            std::vector<unsigned char> memory(bytes);
            auto items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W *>(memory.data());
            if (PdhGetFormattedCounterArrayW(c, PDH_FMT_LARGE, &bytes, &count, items) == ERROR_SUCCESS) {
                for (DWORD i = 0; i < count; ++i)
                    if (items[i].FmtValue.CStatus <= 1)
                        mb = std::max(0., mb) + items[i].FmtValue.largeValue / 1000000.;
            }
        }
    }
    PdhCloseQuery(q);
    return mb;
}
void Bench::write(const std::filesystem::path &root, int preset, const std::array<double, 13> &gpu,
                  double shadowMs,const GpuTail& gpuTail, ViewMode mode) const {
    auto sorted = times;
    std::sort(sorted.begin(), sorted.end());
    const size_t n=sorted.size(), eligible=n-skippedLowFrames, tail=(eligible+99)/100;
    double lowSum=0.;
    if(skippedLowFrames && eligible){
        std::vector<double> settled(times.begin()+skippedLowFrames,times.end());
        std::partial_sort(settled.begin(),settled.begin()+tail,settled.end(),std::greater<double>());
        lowSum=std::accumulate(settled.begin(),settled.begin()+tail,0.);
    }else if(eligible)lowSum=std::accumulate(sorted.end()-tail,sorted.end(),0.);
    const auto temp = root / ("bench_result." + std::to_string(GetCurrentProcessId()) + ".tmp");
    std::ofstream out(temp);
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out << std::fixed << std::setprecision(3) << "preset=" << presets[preset]
        << " room=" << room << " avg_fps=" << 1000 * n / std::accumulate(sorted.begin(), sorted.end(), 0.)
        << " low_1pct_fps=";
    if(eligible)out<<1000*tail/lowSum;else out<<"unavailable";
    out << " low_1pct_skipped_frames=" << skippedLowFrames
        << " p99_ms=" << sorted[n - 1 - n / 100]
        << " gpu_total_ms=" << std::accumulate(gpu.begin(), gpu.end(), 0.);
    // Each run locks one mode for the entire path. Include every rendering pass
    // so this number can be compared directly with the 8 ms frame target.
    out << " mode=" << modeNames[static_cast<int>(mode)]
        << " mode_gpu_ms=" << std::accumulate(gpu.begin(), gpu.end(), 0.);
    for (size_t i = 0; i < gpu.size(); ++i)
        out << " " << (i == 0 ? "shadow_amortized" : passes[i]) << "_gpu_ms=" << gpu[i];
    const double mb = dedicatedMB();
    out << " cpu_shadow_ms=" << 1000 * sections[0] / n << " cpu_opaque_ms=" << 1000 * sections[1] / n
        << " cpu_post_ms=" << 1000 * sections[2] / n;
    out << " interaction_cpu_ms=" << (interactionFrames?interactionMs/interactionFrames:0.);
    out << " cpu_submit_ms=" << 1000 * submitSeconds / n << " swap_ms=" << 1000 * swapSeconds / n;
    if(gpuTail.frames){
        if(gpuTail.frames!=n) throw std::runtime_error("Incomplete GPU timestamp coverage");
        out<<" gpu_frames="<<gpuTail.frames<<" gpu_p99_ms="<<gpuTail.p99Ms
           <<" gpu_over12_pct="<<100.*gpuTail.above12/gpuTail.frames<<" worst_gpu_frame="<<gpuTail.worstFrame
           <<" worst_gpu_ms="<<gpuTail.worstMs<<" worst_eye_m=("<<gpuTail.eye.x<<","<<gpuTail.eye.y<<","<<gpuTail.eye.z<<")";
        for(size_t i=0;i<gpu.size();++i) out<<" worst_"<<passes[i]<<"_gpu_ms="<<gpuTail.worstPasses[i];
    }
    out << " morph=" << int(morphSequence) << " morph_cpu_ms=" << (1000*morphSeconds/n)
        << " morph_active_ms=" << (morphFrames?1000*morphActiveSeconds/morphFrames:0.)
        << " morph_max_ms=" << 1000*morphMaxSeconds << " upload_bytes=" << morphBytes;
    out<<" phys="<<int(physSequence)<<" governor="<<int(governorEnabled)
       <<" peak_tier="<<peakTier<<" min_render_scale="<<minScale
       <<" physics_ms="<<(physSteps?physicsSum/physSteps:0.)
       <<" active_bodies="<<(physSteps?double(activeSum)/physSteps:0.)<<" contacts="<<(physSteps?double(contactSum)/physSteps:0.)
       <<" max_penetration_m="<<maxPenetration<<" sleeping_bodies="<<sleeping;
    if(governorEnabled)out<<" start_tier="<<startTier<<" start_render_scale="<<startScale<<" start_msaa="<<startSamples;
    if(clockSamples)out<<" gpu_clock_mhz="<<clockSum/clockSamples<<" gpu_max_clock_mhz="<<maxClock
        <<" gpu_temp_c="<<maxTemp<<" throttle_flags=0x"<<std::hex<<throttleFlags<<std::dec;
    out << " shadow_gpu_ms=" << shadowMs << " vram_MB=";
    if (mb >= 0)
        out << mb;
    else
        out << "unavailable";
    out << '\n';
    out.close();
    if (!MoveFileExW(temp.c_str(), (root / "bench_result.txt").c_str(), MOVEFILE_REPLACE_EXISTING))
        throw std::runtime_error("Cannot publish benchmark result");
}
} // namespace rs
