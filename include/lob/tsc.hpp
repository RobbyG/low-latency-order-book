#pragma once

#include <chrono>
#include <cstdint>
#include <thread>

namespace lob {

inline std::uint64_t read_tsc() noexcept {
#if defined(__x86_64__) || defined(__i386__)
    return __builtin_ia32_rdtsc();
#else
#error "Unsupported architecture for read_tsc"
#endif
}

inline double tsc_ticks_per_ns() {
    using clock = std::chrono::steady_clock;
    const auto t0 = clock::now();
    const auto c0 = read_tsc();
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    const auto t1 = clock::now();
    const auto c1 = read_tsc();
    return double(c1 - c0) / std::chrono::duration<double, std::nano>(t1 - t0).count();
}

} // namespace lob