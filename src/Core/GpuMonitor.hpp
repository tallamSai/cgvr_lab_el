#pragma once
#include <windows.h>
#include <cstring>
#include <thread>
#include <atomic>
#include <mutex>
#include <condition_variable>
#include <string_view>
namespace rs {
// NVML exposes a C ABI. Resolve only the small, optional subset used here.
class GpuMonitor {
    HMODULE dll{};
    void *device{};
    using Clock = int (*)(void *, unsigned, unsigned *);
    using Reasons = int (*)(void *, unsigned long long *);
    using Shutdown = int (*)();
    Shutdown shutdown{};
    Clock clock{}, maximum{}, temperature{};
    Reasons reasons{};
    std::mutex lock;
    std::condition_variable wake;
    std::thread worker;
    bool stop = false;
    std::atomic<unsigned> sequence{0};
    unsigned readSequence = 0;
    struct Sample {
        unsigned clock{}, maximum{}, temp{};
        unsigned long long flags{};
    } latest;
    void collect() {
        std::unique_lock<std::mutex> guard(lock);
        while (!stop) {
            guard.unlock();
            Sample value;
            if (clock && clock(device, 0, &value.clock))
                value.clock = 0;
            if (maximum && maximum(device, 0, &value.maximum))
                value.maximum = 0;
            if (temperature && temperature(device, 0, &value.temp))
                value.temp = 0;
            if (reasons && reasons(device, &value.flags))
                value.flags = 0;
            guard.lock();
            latest = value;
            sequence.fetch_add(1, std::memory_order_release);
            wake.wait_for(guard, std::chrono::seconds(1), [&] { return stop; });
        }
    }
    template <class T> T symbol(const char *s) { return reinterpret_cast<T>(GetProcAddress(dll, s)); }

  public:
    unsigned mhz = 0, maxMHz = 0, temp = 0;
    unsigned long long flags = 0;
    explicit GpuMonitor(std::string_view renderer) {
        dll = LoadLibraryExW(L"nvml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!dll)
            return;
        auto init = symbol<int (*)()>("nvmlInit_v2");
        if (!init || init())
            return;
        shutdown = symbol<Shutdown>("nvmlShutdown");
        auto count = symbol<int (*)(unsigned *)>("nvmlDeviceGetCount_v2");
        auto handle = symbol<int (*)(unsigned, void **)>("nvmlDeviceGetHandleByIndex_v2");
        auto name = symbol<int (*)(void *, char *, unsigned)>("nvmlDeviceGetName");
        unsigned n = 0;
        if (!count || !handle || !name || count(&n))
            return;
        for (unsigned i = 0; i < n; i++) {
            void *d{};
            char label[128]{};
            if (!handle(i, &d) && !name(d, label, sizeof(label)) && renderer.find(label) != renderer.npos) {
                device = d;
                break;
            }
        }
        clock = symbol<Clock>("nvmlDeviceGetClockInfo");
        maximum = symbol<Clock>("nvmlDeviceGetMaxClockInfo");
        temperature = symbol<Clock>("nvmlDeviceGetTemperature");
        reasons = symbol<Reasons>("nvmlDeviceGetCurrentClocksThrottleReasons");
        if (device)
            worker = std::thread([this] { collect(); });
    }
    ~GpuMonitor() {
        if (worker.joinable()) {
            {
                std::lock_guard<std::mutex> guard(lock);
                stop = true;
            }
            wake.notify_one();
            worker.join();
        }
        if (shutdown)
            shutdown();
        if (dll)
            FreeLibrary(dll);
    }
    bool sample(double) {
        if (sequence.load(std::memory_order_acquire) == readSequence)
            return false;
        std::unique_lock<std::mutex> guard(lock, std::try_to_lock);
        if (!guard)
            return false;
        readSequence = sequence.load(std::memory_order_relaxed);
        mhz = latest.clock;
        maxMHz = latest.maximum;
        temp = latest.temp;
        flags = latest.flags;
        return mhz != 0;
    }
};
} // namespace rs
