// SPDX-License-Identifier: GPL-2.0-or-later
// rp6 (Beta 4): pacing of new GPU memory while the device is short of free memory.
//
// Why: the low memory killer closes the game when free memory falls under the kernel's min
// watermark faster than the kernel can reclaim (MEMORIA-QUEDAS.md 6r: at an area change ~1,050
// arenas and ~850 images appear in one second, GPU +0.8 GB; rp6 crash screens: swap 4.2-4.75 GB
// free at the kill, so the kernel had room to swap, not the time). Evicting in that peak froze the
// device (6n: the eviction's read-back staging needs memory itself), so nothing is evicted here.
//
// What: while MemAvailable is under SOTC_ALLOC_PACE_MB (default 0 = off; the rp6 low-memory
// profile sets 900), new arenas and images (bytes noted by Note) go at most SOTC_ALLOC_PACE_RATE_MB
// per second (default 150; half of it under half the threshold). Past that the allocating thread
// sleeps, in steps of at most 20 ms, and at most SOTC_ALLOC_PACE_MAX_MS (default 250) per second,
// so a load gets slower by a quarter at worst and never stops. Nothing is held back above the
// threshold. Log, once a second while pacing: "SOTC ALLOC PACE: ...".
#pragma once

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

namespace SotcPace {

inline void Note(uint64_t bytes) {
#ifdef __ANDROID__
    using clock = std::chrono::steady_clock;
    struct Config {
        uint64_t threshold;
        double rate; // bytes per second
        int64_t max_sleep_ms;
    };
    static const Config cfg = [] {
        const char* t = std::getenv("SOTC_ALLOC_PACE_MB");
        const char* r = std::getenv("SOTC_ALLOC_PACE_RATE_MB");
        const char* m = std::getenv("SOTC_ALLOC_PACE_MAX_MS");
        Config c{};
        c.threshold = (t ? std::strtoull(t, nullptr, 10) : 0ull) << 20;
        c.rate = static_cast<double>((r ? std::strtoull(r, nullptr, 10) : 150ull) << 20);
        c.max_sleep_ms = m ? std::strtoll(m, nullptr, 10) : 250;
        if (c.threshold) {
            std::fprintf(stderr, "SOTC ALLOC PACE: under %llu MiB free, %llu MiB/s, at most %lld ms/s\n",
                         static_cast<unsigned long long>(c.threshold >> 20),
                         static_cast<unsigned long long>(static_cast<uint64_t>(c.rate) >> 20),
                         static_cast<long long>(c.max_sleep_ms));
        }
        return c;
    }();
    if (cfg.threshold == 0 || cfg.rate <= 0.0 || bytes == 0) {
        return;
    }
    static std::mutex mutex;
    static clock::time_point last_read{}, last_refill{}, second_start{};
    static uint64_t avail = ~0ull;
    static double budget = 0.0;
    static int64_t slept_this_second = 0;
    static uint64_t paced_count = 0, paced_bytes = 0, noted_bytes = 0;
    static uint64_t min_avail = ~0ull;

    int64_t sleep_ms = 0;
    {
        std::scoped_lock lock{mutex};
        const auto now = clock::now();
        if (now - last_read >= std::chrono::milliseconds(100)) {
            last_read = now;
            if (FILE* f = std::fopen("/proc/meminfo", "r")) {
                char line[128];
                while (std::fgets(line, sizeof(line), f)) {
                    unsigned long long kb = 0;
                    if (std::sscanf(line, "MemAvailable: %llu kB", &kb) == 1) {
                        avail = static_cast<uint64_t>(kb) << 10;
                        break;
                    }
                }
                std::fclose(f);
            }
        }
        const bool low = avail < cfg.threshold;
        if (now - second_start >= std::chrono::seconds(1)) {
            if (paced_count) {
                std::fprintf(stderr,
                             "SOTC ALLOC PACE: %llu MiB free (lowest %llu), %llu MiB new, %llu "
                             "allocations (%llu MiB) paced, slept %lld ms\n",
                             static_cast<unsigned long long>(avail >> 20),
                             static_cast<unsigned long long>(min_avail >> 20),
                             static_cast<unsigned long long>(noted_bytes >> 20),
                             static_cast<unsigned long long>(paced_count),
                             static_cast<unsigned long long>(paced_bytes >> 20),
                             static_cast<long long>(slept_this_second));
            }
            second_start = now;
            slept_this_second = 0;
            paced_count = paced_bytes = noted_bytes = 0;
            min_avail = ~0ull;
        }
        if (!low) {
            budget = 0.0;
            last_refill = now;
            return;
        }
        min_avail = avail < min_avail ? avail : min_avail;
        noted_bytes += bytes;
        const double rate = avail < cfg.threshold / 2 ? cfg.rate / 2 : cfg.rate;
        const double elapsed = std::chrono::duration<double>(now - last_refill).count();
        last_refill = now;
        budget += rate * elapsed;
        if (budget > rate * 0.2) {
            budget = rate * 0.2; // at most 0.2 s of allocations at once
        }
        budget -= static_cast<double>(bytes);
        if (budget < -rate) {
            budget = -rate; // debt of at most 1 s: pacing ends soon after the burst does
        }
        if (budget < 0.0 && slept_this_second < cfg.max_sleep_ms) {
            sleep_ms = static_cast<int64_t>(-budget / rate * 1000.0) + 1;
            if (sleep_ms > 20) {
                sleep_ms = 20;
            }
            if (sleep_ms > cfg.max_sleep_ms - slept_this_second) {
                sleep_ms = cfg.max_sleep_ms - slept_this_second;
            }
            slept_this_second += sleep_ms;
            ++paced_count;
            paced_bytes += bytes;
        }
    }
    if (sleep_ms > 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
    }
#else
    (void)bytes;
#endif
}

} // namespace SotcPace
