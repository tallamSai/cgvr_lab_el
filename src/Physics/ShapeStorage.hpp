#pragma once
#include <Jolt/Core/Memory.h>
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <algorithm>
namespace rs {
// Hull construction makes many short-lived Jolt allocations. Give one complete
// cook a bump arena. A bank becomes reusable only after its last shape reference
// and builder scratch block have both been freed, even on another worker.
class ShapeStorage {
    static constexpr size_t bytes = 8u << 20;
    struct Bank {
        std::atomic<size_t> live{0};
        size_t cursor = 0;
    };
    inline static std::unique_ptr<unsigned char[]> data;
    inline static std::unique_ptr<Bank[]> banks;
    inline static size_t count = 0;
    inline static thread_local int active = -1;
    inline static JPH::AllocateFunction allocateDefault;
    inline static JPH::FreeFunction freeDefault, alignedFreeDefault;
    inline static JPH::AlignedAllocateFunction alignedDefault;
    inline static JPH::ReallocateFunction reallocDefault;
    static int bankOf(void *p) {
        auto offset = reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(data.get());
        return offset < count * bytes ? int(offset / bytes) : -1;
    }
    static void *take(size_t n, size_t align) {
        auto base = reinterpret_cast<uintptr_t>(data.get()) + size_t(active) * bytes;
        auto &b = banks[active];
        auto address = (base + b.cursor + align - 1) & ~uintptr_t(align - 1);
        n = std::max<size_t>(1, n);
        if (n > bytes || address - base > bytes - n)
            throw std::bad_alloc();
        b.cursor = address - base + n;
        b.live.fetch_add(1, std::memory_order_relaxed);
        return reinterpret_cast<void *>(address);
    }
    static void release(void *p, JPH::FreeFunction fallback) {
        int bank = bankOf(p);
        if (bank < 0)
            fallback(p);
        else
            banks[bank].live.fetch_sub(1, std::memory_order_release);
    }

  public:
    static void install(size_t n) {
        if(count)return; // All resident worlds share banks; shape cooks run on the game thread.
        data = std::make_unique<unsigned char[]>(n * bytes);
        banks = std::make_unique<Bank[]>(n);
        count = n;
        allocateDefault = JPH::Allocate;
        alignedDefault = JPH::AlignedAllocate;
        freeDefault = JPH::Free;
        alignedFreeDefault = JPH::AlignedFree;
        reallocDefault = JPH::Reallocate;
        JPH::Allocate = [](size_t n) {
            return active < 0 ? allocateDefault(n) : take(n, std::max<size_t>(16, alignof(std::max_align_t)));
        };
        JPH::AlignedAllocate = [](size_t n, size_t a) {
            return active < 0 ? alignedDefault(n, a) : take(n, a);
        };
        JPH::Free = [](void *p) { release(p, freeDefault); };
        JPH::AlignedFree = [](void *p) { release(p, alignedFreeDefault); };
        JPH::Reallocate = [](void *p, size_t old, size_t n) {
            if (bankOf(p) < 0 && (p || active < 0))
                return reallocDefault(p, old, n);
            void *next = JPH::Allocate(n);
            if (p) {
                std::memcpy(next, p, std::min(old, n));
                JPH::Free(p);
            }
            return next;
        };
    }
    static void uninstall() {
        if (!count)
            return;
        JPH::Allocate = allocateDefault;
        JPH::Free = freeDefault;
        JPH::AlignedAllocate = alignedDefault;
        JPH::AlignedFree = alignedFreeDefault;
        JPH::Reallocate = reallocDefault;
        count = 0;
        banks.reset();
        data.reset();
    }
    ShapeStorage() {
        for (size_t i = 0; i < count; ++i)
            if (!banks[i].live.load(std::memory_order_acquire)) {
                banks[i].cursor = 0;
                active = int(i);
                break;
            }
    }
    bool ready() const { return active >= 0; }
    ~ShapeStorage() { active = -1; }
};
} // namespace rs
