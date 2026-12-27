// SPDX-License-Identifier: GPL-2.0-or-later
// rp6 (Beta 5): memory held back during the title and given back when the first load starts.
//
// Why: the first load of a game was killed by Android with ~1.75 GB "available" and ~6 GB of swap
// free one second earlier: most of that available memory still has to be reclaimed, and the load
// asks for it faster than the kernel can. The texture drop at "starting game" comes too late (the
// kill is before it) and frees little (34 images in the 44 min run).
//
// What: SOTC_LOAD_RESERVE_MB (default 0 = off; the rp6 low-memory profile sets 768) of GPU memory
// is taken in 64 MiB steps soon after boot, while over 2560 MiB are available. It is pinned, so
// the kernel makes the room for it (swapping other apps out) at its own pace during the title.
// Beta 9: from the progress save opened (new game or load, 3-17 s before the peak) it is freed in
// step with the load's new GPU memory, so other memory can't fill that room before the peak; what
// is left goes when the load window ends (sotc_alloc_pace.h). SOTC_LOAD_RESERVE_STEP=0: all at once
// when the save is opened, as before. All at once too if under 800 MiB are available. The GPU
// caps and the eviction headroom don't count it. The thread is in vk_rasterizer.cpp.
// Log: "SOTC LOAD RESERVE: ...".
#pragma once

#include <atomic>
#include <cstdint>

namespace SotcLoadReserve {

inline std::atomic<uint64_t> held{0};     ///< bytes held now
inline std::atomic<bool> release{false};  ///< a load is starting
inline std::atomic<bool> stop{false};     ///< the renderer is going away

/// GPU memory of the process without the reserve.
inline uint64_t Without(uint64_t bytes) {
    const uint64_t h = held.load(std::memory_order_relaxed);
    return bytes > h ? bytes - h : 0;
}

} // namespace SotcLoadReserve
