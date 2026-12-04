// Spin lock (test-and-test-and-set) with optional exponential backoff.
#pragma once

#include <algorithm>
#include <atomic>
#include <thread>

inline void cpu_relax() {
#if defined(__x86_64__) || defined(__i386__)
    __builtin_ia32_pause();
#elif defined(__aarch64__)
    asm volatile("yield");
#endif
}

// Waits 1, 2, 4, ... 1024 pauses, then also gives the core to the OS, so that a
// preempted lock holder can run when there are more threads than cores.
class Backoff {
    static constexpr int MAX = 1024;
    int limit_ = 1;

public:
    void pause() {
        for (int i = 0; i < limit_; i++) cpu_relax();
        if (limit_ == MAX) std::this_thread::yield();
        limit_ = std::min(limit_ * 2, MAX);
    }
    void reset() { limit_ = 1; }
};

template <bool UseBackoff>
class SpinLock {
    std::atomic<bool> held_{false};

public:
    bool try_lock() {
        return !held_.load(std::memory_order_relaxed) && !held_.exchange(true, std::memory_order_acquire);
    }
    void lock() {
        Backoff backoff;
        int spins = 0;
        while (!try_lock()) {
            if constexpr (UseBackoff) backoff.pause();
            else if (++spins % 4096 == 0) std::this_thread::yield();
            else cpu_relax();
        }
    }
    void unlock() { held_.store(false, std::memory_order_release); }
};

using TtasLock = SpinLock<false>;
using BackoffLock = SpinLock<true>;
