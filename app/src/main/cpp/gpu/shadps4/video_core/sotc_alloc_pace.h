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
//
// Beta 7: SOTC_ALLOC_PACE_LOAD=1 (default 0; the rp6 low-memory profile sets 1). The loads that
// were killed had 1.4+ GB "free": Android's reason was a memory stall, and GPU memory fits only
// part of that free memory. So pacing also acts, whatever MemAvailable says:
//  - while a load runs. Beta 9: from the progress save opened for reading or created (60 s at
//    most: a load came 17 s after it, past Beta 7's fixed 15 s) to 15 s after "starting game";
//    after that, for 15 s from each loading screen;
//  - while tasks waited for memory at least 20% of the last ~100 ms (/proc/pressure/memory "some").
// Then the rate is 100 MB/s (SOTC_ALLOC_PACE_LOAD_RATE_MB) and the sleep at most 800 ms in a second
// (SOTC_ALLOC_PACE_LOAD_MAX_MS) after a load starts and 500 ms in a stall, in steps of 20 ms. So a
// load window adds at most 48 s (in practice new memory / 100 MB/s), and nothing waits for a
// condition: it can't deadlock.
// Beta 9 also counts the real blocks VMA takes for textures, staging and other buffers (NoteVma);
// before, only arenas and the guest size of textures were counted.
#pragma once

#include <algorithm>
#include <atomic>

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

namespace SotcPace {

/// Steady clock, in ms, until which a load counts as running.
inline std::atomic<int64_t> load_until_ms{0};

inline int64_t NowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

inline std::atomic<bool> load_seen{false};
/// New GPU memory since the load window opened (the reserve is given back in step with it).
inline std::atomic<uint64_t> load_new_bytes{0};
inline std::atomic<uint64_t> vma_pending{0}; ///< taken by VMA, not paced yet
inline std::atomic<bool> vma_counted{false};

inline bool Loading() {
    return NowMs() < load_until_ms.load(std::memory_order_relaxed);
}

/// A progress save was opened to load it, or created: the load follows, maybe much later.
inline void LoadExpected() {
    if (!Loading()) {
        load_new_bytes.store(0, std::memory_order_relaxed);
    }
    load_seen.store(true, std::memory_order_relaxed);
    load_until_ms.store(NowMs() + 60000, std::memory_order_relaxed);
}

/// "starting game": the load itself; it ends the long wait above.
inline void LoadStarted() {
    if (!Loading()) {
        load_new_bytes.store(0, std::memory_order_relaxed);
    }
    load_seen.store(true, std::memory_order_relaxed);
    load_until_ms.store(NowMs() + 15000, std::memory_order_relaxed);
}

/// The loading screen came or went. Not before the first load (boot, title).
inline void LoadingScreenChanged() {
    if (load_seen.load(std::memory_order_relaxed)) {
        const int64_t until = NowMs() + 15000;
        if (load_until_ms.load(std::memory_order_relaxed) < until) {
            load_until_ms.store(until, std::memory_order_relaxed);
        }
    }
}

/// From VMA's allocation callback, under its lock: only counted, paid at the next Note.
inline void NoteVma(uint64_t bytes) {
    vma_pending.fetch_add(bytes, std::memory_order_relaxed);
}

inline void Note(uint64_t bytes) {
#ifdef __ANDROID__
    using clock = std::chrono::steady_clock;
    struct Config {
        uint64_t threshold;
        double rate; // bytes per second
        int64_t max_sleep_ms;
        bool load;
        double load_rate;
        int64_t load_max_sleep_ms;
    };
    static const Config cfg = [] {
        const char* t = std::getenv("SOTC_ALLOC_PACE_MB");
        const char* r = std::getenv("SOTC_ALLOC_PACE_RATE_MB");
        const char* m = std::getenv("SOTC_ALLOC_PACE_MAX_MS");
        Config c{};
        c.threshold = (t ? std::strtoull(t, nullptr, 10) : 0ull) << 20;
        c.rate = static_cast<double>((r ? std::strtoull(r, nullptr, 10) : 150ull) << 20);
        c.max_sleep_ms = m ? std::strtoll(m, nullptr, 10) : 250;
        const char* l = std::getenv("SOTC_ALLOC_PACE_LOAD");
        const char* lr = std::getenv("SOTC_ALLOC_PACE_LOAD_RATE_MB");
        const char* lm = std::getenv("SOTC_ALLOC_PACE_LOAD_MAX_MS");
        c.load = c.threshold != 0 && l && l[0] == '1';
        c.load_rate = static_cast<double>((lr ? std::strtoull(lr, nullptr, 10) : 100ull) << 20);
        c.load_max_sleep_ms = lm ? std::strtoll(lm, nullptr, 10) : 800;
        if (c.load_max_sleep_ms > 900) {
            c.load_max_sleep_ms = 900; // the load always moves on
        }
        if (c.load_rate <= 0.0) {
            c.load = false;
        }
        if (c.load) {
            std::fprintf(stderr, "SOTC ALLOC PACE: loads and memory stalls: %.0f MiB/s, at most %lld ms/s\n",
                         c.load_rate / 1048576.0, static_cast<long long>(c.load_max_sleep_ms));
        }
        if (c.threshold) {
            std::fprintf(stderr, "SOTC ALLOC PACE: under %llu MiB free, %llu MiB/s, at most %lld ms/s\n",
                         static_cast<unsigned long long>(c.threshold >> 20),
                         static_cast<unsigned long long>(static_cast<uint64_t>(c.rate) >> 20),
                         static_cast<long long>(c.max_sleep_ms));
        }
        return c;
    }();
    const uint64_t vma = vma_pending.exchange(0, std::memory_order_relaxed);
    bytes += vma;
    if (cfg.threshold == 0 || cfg.rate <= 0.0 || bytes == 0) {
        return;
    }
    if (Loading()) {
        load_new_bytes.fetch_add(bytes, std::memory_order_relaxed);
    }
    static std::mutex mutex;
    static clock::time_point last_read{}, last_refill{}, second_start{};
    static uint64_t avail = ~0ull;
    static double budget = 0.0;
    static int64_t slept_this_second = 0;
    static uint64_t paced_count = 0, paced_bytes = 0, noted_bytes = 0, noted_vma = 0;
    static uint64_t min_avail = ~0ull;
    static unsigned long long stall_total = 0; // us, since boot
    static int stall_pct = 0, max_stall_pct = 0;
    static bool stall_known = false;

    int64_t sleep_ms = 0;
    {
        std::scoped_lock lock{mutex};
        const auto now = clock::now();
        if (now - last_read >= std::chrono::milliseconds(100)) {
            const auto since_us =
                std::chrono::duration_cast<std::chrono::microseconds>(now - last_read).count();
            last_read = now;
            if (cfg.load) {
                unsigned long long total = 0;
                bool ok = false;
                if (FILE* f = std::fopen("/proc/pressure/memory", "r")) {
                    ok = std::fscanf(f, "some avg10=%*f avg60=%*f avg300=%*f total=%llu", &total) == 1;
                    std::fclose(f);
                }
                static bool said = false;
                if (!said) {
                    said = true;
                    std::fprintf(stderr, "SOTC ALLOC PACE: memory stalls %s\n",
                                 ok ? "readable" : "not readable, loads only");
                }
                // A read after a pause of allocations only sets the base.
                stall_pct = ok && stall_known && since_us < 1000000 && total >= stall_total
                                ? static_cast<int>((total - stall_total) * 100 / since_us)
                                : 0;
                stall_known = ok;
                stall_total = total;
            }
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
        const bool loading = cfg.load && Loading();
        const bool stalled = cfg.load && stall_pct >= 20;
        const bool hard = loading || stalled;
        const bool low = hard || avail < cfg.threshold;
        const int64_t max_sleep_ms = loading   ? cfg.load_max_sleep_ms
                                     : stalled ? std::min<int64_t>(cfg.load_max_sleep_ms, 500)
                                               : cfg.max_sleep_ms;
        if (now - second_start >= std::chrono::seconds(1)) {
            if (paced_count) {
                std::fprintf(stderr,
                             "SOTC ALLOC PACE: %llu MiB free (lowest %llu), %llu MiB new (%llu VMA), %llu "
                             "allocations (%llu MiB) paced, slept %lld ms, stall %d%%%s\n",
                             static_cast<unsigned long long>(avail >> 20),
                             static_cast<unsigned long long>(min_avail >> 20),
                             static_cast<unsigned long long>(noted_bytes >> 20),
                             static_cast<unsigned long long>(noted_vma >> 20),
                             static_cast<unsigned long long>(paced_count),
                             static_cast<unsigned long long>(paced_bytes >> 20),
                             static_cast<long long>(slept_this_second), max_stall_pct,
                             loading ? ", loading" : "");
            }
            max_stall_pct = 0;
            second_start = now;
            slept_this_second = 0;
            paced_count = paced_bytes = noted_bytes = noted_vma = 0;
            min_avail = ~0ull;
        }
        if (!low) {
            budget = 0.0;
            last_refill = now;
            return;
        }
        max_stall_pct = stall_pct > max_stall_pct ? stall_pct : max_stall_pct;
        min_avail = avail < min_avail ? avail : min_avail;
        noted_bytes += bytes;
        noted_vma += vma;
        double rate = avail < cfg.threshold / 2 ? cfg.rate / 2 : cfg.rate;
        if (hard && cfg.load_rate < rate) {
            rate = cfg.load_rate;
        }
        const double elapsed = std::chrono::duration<double>(now - last_refill).count();
        last_refill = now;
        budget += rate * elapsed;
        if (budget > rate * 0.2) {
            budget = rate * 0.2; // at most 0.2 s of allocations at once
        }
        budget -= static_cast<double>(bytes);
        const double max_debt = hard ? rate * 3.0 : rate;
        if (budget < -max_debt) {
            budget = -max_debt; // 1 s (3 s in a load): pacing ends soon after the burst does
        }
        if (budget < 0.0 && slept_this_second < max_sleep_ms) {
            sleep_ms = static_cast<int64_t>(-budget / rate * 1000.0) + 1;
            if (sleep_ms > 20) {
                sleep_ms = 20;
            }
            if (sleep_ms > max_sleep_ms - slept_this_second) {
                sleep_ms = max_sleep_ms - slept_this_second;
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

/// A texture of this guest size was made. With VMA's blocks counted only those are paid.
inline void NoteImage(uint64_t guest_size) {
    Note(vma_counted.load(std::memory_order_relaxed) ? 0 : guest_size);
}

} // namespace SotcPace
