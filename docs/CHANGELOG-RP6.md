# SotC RP6 beta builds

Fork of AjncSystem/ShadowOfTheColossus-Android 0.79.1 for the Retroid Pocket 6 (12 GB, Adreno 740),
branch `rp6`. Upstream base: `682117c`.

## How versions work

- Every update that changes the app gets the next beta number: `versionName` `0.79.1-rp6.N` and
  `versionCode` `9100 + N` in `app/build.gradle`, and the same `VERSION` in `BuildConfigLite.java`.
- The version shows in the launcher and the in-game overlay. The GitHub Actions artifact and the
  APK inside it are named `SotC-RP6-0.79.1-rp6.N`.
- Each beta below lists the commit it was built from. To get any beta's source back:
  `git checkout <commit>`. To take one change out: `git revert <commit>` (or its off switch).
- Every change says why it was made, what was measured, and how to switch it off.

## Changes in the current build, and how to remove each

| Change | Since | Off switch (Advanced → extra env, or the toggle) | Commit to revert |
|---|---|---|---|
| Low-memory profile (7 memory settings below) | Beta 1 | Toggle "Low-memory profile (12 GB devices)" | `fc70fef` (Settings part) |
| A740 colour-fix driver as default | Beta 1 | Pick another driver on the Video driver page | `fc70fef` (DriverInstaller, drivers/) |
| Own app id, name "SotC RP6", fixed signing key | Beta 1 | — (needed to install next to the official app) | `fc70fef`, `e866cab` |
| Updater points at this fork | Beta 1 | — | `fc70fef` (Updater.java) |
| Intro-skip label "new game, no saving" | Beta 1 | — (label only) | `0b0b1b4` |
| Numbered versions | Beta 1 | — | `7bf7857`, `62f788b` |
| Textures freed over the GPU cap | Beta 3 | `SOTC_TEX_CAP=0` | `ca6d57a` |
| New GPU memory paced under 900 MiB free | Beta 4 | `SOTC_ALLOC_PACE_MB=0` | `f73981d` |
| Memory reserve given back at the first load | Beta 5 | `SOTC_LOAD_RESERVE_MB=0` | `90806f9` |
| 256 KiB arena pages | Beta 6 | `BB_NONSPARSE_ARENA_KB=512` | `3a80a7a` |
| GPU memory also paced during loads and memory stalls | Beta 7 | `SOTC_ALLOC_PACE_LOAD=0` | `50db522` |
| Android bars hidden whenever they come back | Beta 7 | — | `f410526` |
| Final error written to the log before exit | Beta 8 | — (log only) | `b13e1a0` |
| Load window until the load is over, VMA blocks counted | Beta 9 | `SOTC_ALLOC_PACE_LOAD=0` (all load pacing) | `2b6e982` |
| Reserve given back in step with the load | Beta 9 | `SOTC_LOAD_RESERVE_STEP=0` | `2b6e982` |

Low-memory profile values: `SOTC_EVICT_FREE_MB=2048`, `SOTC_PIPELINE_WORKERS=2`,
`SOTC_ARENA_COMPACT_PCT=50`, `SOTC_GPU_HARD_CAP_MB=3200`, `BB_NONSPARSE_ARENA_KB=256` (512 before Beta 6),
`SOTC_GUEST_COLD_MB=2500`, `SOTC_GUEST_COLD_MODE=pageout`, from Beta 3 `SOTC_TEX_CAP=1`, from Beta 4 `SOTC_ALLOC_PACE_MB=900`,
from Beta 5 `SOTC_LOAD_RESERVE_MB=768`, from Beta 7 `SOTC_ALLOC_PACE_LOAD=1`. Any one can be overridden in extra env.

## Beta 9 — 0.79.1-rp6.9 (27/12/2026) — in testing

Built from `2b6e982`. Includes Beta 8's error logging. Everything here is about the same problem: the
load protections ended before the load's peak.

**Changed: load pacing lasts until the load is over.**
- What: the window opens when a progress save is read or created and stays open for 60 s at most.
  "starting game" sets it to 15 more seconds; after a first load, so does a loading screen coming or
  going, which also covers area changes. Autosaves no longer open it.
- Can't hang: still only 20 ms sleeps, at most 800 ms in a second, and the window always ends.
- Possible cost: longer loads, about 1 s per 100 MB of new GPU memory.

**Changed: the pacing counts the memory really taken.**
- Before, a texture counted as its size in the game's memory, and staging and other buffers not at
  all. They come from VMA, which takes whole blocks from the driver (up to 256 MB by default). Now
  each block counts when it is taken. Memory the driver takes for itself still isn't counted.

**Changed: the reserve (Beta 5) is given back in step with the load (`SOTC_LOAD_RESERVE_STEP=1`).**
- Why: it was all freed when the save was read, up to 17 s before the peak, so other memory could
  fill that room first.
- What: 128 MiB at first, then as much as the load takes; the rest when the window ends, or all at
  once under 800 MiB free.

- Log: `SOTC ALLOC PACE: ... N MiB new (M VMA)`; `SOTC LOAD RESERVE: X MiB given back in step, Y MiB
  now (reason)`; at startup `SOTC VMA: device heap, block size`.
- Measured: only the pacing code on a PC. Not on the RP6 yet.

## Beta 8 — 0.79.1-rp6.8 (27/12/2026) — in testing, diagnostic

Built from `b13e1a0`. No fix for the cutscene crash: its cause isn't known yet.

**Added: the final error is written to `last_run.log` before the game exits.**
- Why: the game's messages go through a pipe that another thread copies to the log. On a fatal error
  the process ended right after writing the message, so the last lines could be lost with the pipe.
- What leads to exit code 23, from the code: (1) any failed check in the GPU library, which includes
  a lost graphics device, a refused memory allocation and other Vulkan errors; (2) a debug exception
  raised by the game itself.
- What: on both paths the game now waits until the log is written and synced to disk (normally
  instant, about 3 s at most), then exits as before. `main.cpp`, `assert.cpp`, `runtime_kernel.c`.
- What to look for at the end of the log: `<Critical> file:line function: Assertion Failed!` with
  the reason, then `STOP: thread '...', exit code 23`. A lost graphics device shows as `Vulkan device
  lost`, `Device lost during ...` or `ErrorDeviceLost`; the driver has no `VK_EXT_device_fault`, so
  it can't say why it was lost. The game's own exception shows as `STOP: guest raised debug exception`.
- A crash by signal (SIGSEGV) or a kill by Android doesn't go through here.
- Measured: not yet.

## Beta 7 — 0.79.1-rp6.7 (27/12/2026)

Built from `f410526`.

**Changed: new GPU memory is also paced during loads and memory stalls (`SOTC_ALLOC_PACE_LOAD=1`,
low-memory profile).**
- Why: the kills at loads are memory stalls with 1.4 GB "free", so the 900 MiB limit of Beta 4's
  pacing never triggered (see Beta 6's measurements).
- What: whatever the free memory, new arenas and textures go at about 100 MiB/s (1) for 15 s after a
  progress save is opened or the game logs "starting game", and (2) while tasks waited for memory
  at least 20% of the last ~100 ms (`/proc/pressure/memory`, which the app can read). An area change
  with no load signal is covered only by (2).
- Can't block a load: it only sleeps, 20 ms at a time, at most 800 ms in a second after a load
  signal (at most 12 s in all) and 500 ms in a stall. A burst faster than that still gets through.
- Possible cost: longer loads, and lower FPS while memory stalls.
- Tuning: `SOTC_ALLOC_PACE_LOAD_RATE_MB` (100), `SOTC_ALLOC_PACE_LOAD_MAX_MS` (800). Beta 4's
  `SOTC_ALLOC_PACE_MB=0` turns all pacing off.
- Log: the `SOTC ALLOC PACE` lines now end in `stall N%` and `, loading`; at startup `memory stalls
  readable`.
- Measured: only the pacing code on a PC, 400 MiB in small pieces: 1.8 s without, 4.0 s with a load
  signal.
- Measured on the RP6 (27/12): 3 of 3 loads got through. The log of the third shows the pacing
  acting (the first two logs were overwritten).
- A fourth load (27/12, recorded over USB) was killed by a memory stall at 52 s with ~1.35 GB free:
  **3 of 4**. The 15 s of pacing began when the save was read (33 s) and ended at ~48 s; the loading
  screen came at 50 s and GPU memory rose ~650 MB between 48 and 51 s. The pacing log accounted for
  only ~125 MB of it. Just before, the 7 GB zone had 40-140 MB free, the other ~1.5 GB, and every
  stalled allocation counted was for the 7 GB zone. A `SOTC GUEST COLD` pageout ran during the
  stall: to be tested on its own later.
- **Open: crash in the intro cutscene of colossus 4**, ~6 min into the third run. Not a memory kill:
  the app ended itself with exit code 23 about two seconds after the picture froze, 1.37 GB free
  ~5 s before, no memory stall. The log doesn't name the error (see Beta 8).
- Open: the crash on closing the game happened again on the first two runs.

**Fixed: Android bars over the game on the first launch.** They covered the bottom of the game and
the stats at the top until a close and relaunch. The game screen never hid them itself; now it does
at the start, on focus, and whenever they come back (`SotcActivity.java`). Confirmed on the RP6 by the user (27/12).

## Beta 6 — 0.79.1-rp6.6 (27/12/2026)

Built from `3a80a7a`.

**Changed: arena pages of 256 KiB instead of 512 (`BB_NONSPARSE_ARENA_KB=256`, low-memory profile).**
- Why: at the Beta 5 area-change kill, arenas (the GPU copies of the game's buffers) held 1635 MiB
  with 857 MiB in use: ~780 MiB empty. An arena commits whole pages and is freed only when nothing
  in it is in use. Compaction (`SOTC_ARENA_COMPACT_PCT`) skips one-page arenas, 34% of the arena
  memory created in that run.
- What: half the page size, so less empty space around small data. Nothing in use is moved or
  evicted harder (`SOTC_ARENA_COMPACT_PCT` stays at 50; 65 closed the game twice).
- `BB_NONSPARSE_ARENA_KB=256` never worked before: the code's minimum page was 512 KiB, so the
  earlier 256 KiB try (docs/RP6.md) ran at 512. The minimum is now 256 KiB (`buffer_cache.h`).
- Possible cost: more, smaller arenas and more merges, so stutter or lower FPS.
- Also new, log only, every 30 s: `SOTC GPU SPLIT: total, VMA held / used, cached textures,
  reserve`. In Beta 5's last two minutes about 1.1 GB of the GPU memory was neither arenas nor
  counted textures; this shows what it is.
- Check in the log: `pages of 256 MiB` at startup (the unit in that line is wrong, it is KiB), and
  the `SOTC ARENA FILL` lines.
- Measured (27/12, two launches recorded over USB, after three memory kills and a self-crash that
  weren't):
  - One was killed loading the save, at 52 s, with 1.4 GB free. Android's reason was "device is not
    responding" (memory stall), not low free memory. The stall peaked at 96%.
  - The other ran 20 min through a colossus with no memory kill, then crashed while shutting down
    after the user backed out (open). Its load stalled up to 61%.
  - Both loads took 300-400 MB of new GPU memory in under two seconds. Pacing never acted: it only
    looked at total free memory.
  - Likely cause, not fully proven: the RAM is in two zones of ~7 and ~4 GB, and GPU and kernel
    memory normally fit only the first. Before the load that survived, that zone had 63 MB free
    and the other 1.4 GB.
  - After the first two minutes: 15-19 FPS, GPU ~90% busy at 680 MHz, no CPU thread near its limit.

## Beta 5 — 0.79.1-rp6.5 (27/12/2026)

Built from `90806f9`.

**Added: memory held back during the title, given back when the first load starts
(`SOTC_LOAD_RESERVE_MB=768`, low-memory profile).**
- Why: Beta 4 is killed at the first load of a new game (27/12, below) with ~1.75 GB "available" a
  moment before. Most of that still has to be reclaimed, and the load needs it faster than that.
  The existing texture drop can't help: it runs at the game's "starting game" line, which the
  crashed runs never reached, and in the 44 min run it freed only 34 textures.
- What: from 3 s after the renderer starts, 768 MiB of GPU memory is taken in 64 MiB steps, while
  over 2560 MiB are available. Android has the title screen's time to make that room (e.g. by
  swapping other apps out). It is all freed when the game opens a progress save (new game or load;
  in the 44 min run ~3 s before "starting game"), or earlier if under 800 MiB are available. It is
  not taken again, so later area loads are as in Beta 4.
- The GPU caps and the eviction headroom don't count the reserve. The memory watcher and the crash
  screen do: up to 0.75 GB more GPU memory shows during the title.
- Possible cost: less free memory during the title.
- Code: `video_core/sotc_load_reserve.h`, thread in `vk_rasterizer.cpp`, trigger in
  `runtime_savedata.c`.
- Log: `SOTC LOAD RESERVE: X of 768 MiB held` and `X MiB given back (reason), A -> B MiB free`.
- Measured (27/12, three launches): 2 of 3 got through the first load (plain Beta 4 that day: none).
  - Launch 1: colossus 1 beaten, closed by the user. Launch 2: closed at the load (no log).
  - Launch 3: 768 MiB held; giving it back took free memory from 2629 to 3398 MiB. Colossus 2
    beaten, then killed at an area change on the way to the 3rd, at 627 s. Crash screen: RSS 2.98
    GB, GPU 3.90 GB, 0.62 GB free, swap free 4.96 GB. Pacing had been acting for about two minutes
    (480-890 MiB free). Average 19.4 FPS.

## Beta 4 — 0.79.1-rp6.4 (20/12/2026)

Built from `f73981d`.

**Added: new GPU memory paced while free memory is short (`SOTC_ALLOC_PACE_MB=900`).**
- Why: Android kills the game when free memory falls under its emergency floor faster than it can
  reclaim, at area changes (developer's per-second trace, MEMORIA-QUEDAS.md 6r: ~1,050 arenas and
  ~850 textures in one second, +0.8 GB). On the RP6 the crash screens show 4.2–4.75 GB of swap
  free at the kill: the room was there, the time was not.
- What: while the phone has under 900 MiB free, new arenas and textures go at most 150 MiB/s
  (75 MiB/s under 450 MiB free). Past that the thread making them waits, 20 ms at a time and at
  most 250 ms per second, so a load is at worst a quarter slower and never stops. Nothing is
  evicted or packed (forced eviction in the peak froze the developer's device, 6n). Above 900 MiB
  free it does nothing.
- Code: `video_core/sotc_alloc_pace.h`, called before a new own-memory arena
  (`buffer_cache.cpp`, `GetBackedArena`) and when a texture is registered (`texture_cache.cpp`,
  `RegisterImage`).
- Possible cost: longer loads, and stutter if free memory is low while riding.
- Tuning: `SOTC_ALLOC_PACE_RATE_MB` (default 150), `SOTC_ALLOC_PACE_MAX_MS` (default 250).
- Log: `SOTC ALLOC PACE: X MiB free (lowest Y), Z MiB new, N allocations paced, slept S ms`.
- Measured (20/12, two runs):
  - Run 1, 60 FPS mode on by mistake: killed ~4 s into loading a save from the title screen,
    1.89 GB free just before. The jump was mostly the game's own memory (RSS 4.13 GB; GPU only
    2.91 → 3.27 GB), which pacing does not cover; no pacing in time.
  - Run 2, 30 FPS mode, no extra env: **31 min, no kill** (save loaded, field and shrine back and
    forth, colossus 3, cutscene, save, closed by the user). Pacing acted in 16 seconds of the run,
    lowest free 662 MiB (earlier kills at 738 MiB), at most 250 ms slept in one second. GPU 3.2–3.7
    GB, FPS mostly 15–18. One run: not proof yet.
  - Run 3 (21/12), same setup: **44 min, no kill** (colossi 1–2, free roaming, closed by the
    user). Pacing acted in 63 seconds; lowest free 218 MiB (paced 56 ms that second); textures
    freed over the cap 21 times; GPU 2.7–4.0 GB; FPS 21.6 average over 43 minutes.

**First-load crashes (27/12), plain Beta 4:** every try closed at the first load of a new game, also
after a reboot. Same settings as the 44 min run. The log of the run after the reboot (60 Hz): save
slot created, loading screen at 58.6 s, end about a second later. GPU 3319 MiB, arenas 1167 MiB (962
in the 44 min run shortly before its load); no pacing in the log. A run at 120 Hz closed the same
way, so the refresh rate isn't the cause. Why the two long runs got through is not known.

**Tested setting, didn't help: `SOTC_PC_MEMORY=0` (27/12, three runs, one log, Beta 4, no new build).**
- Why: turn off the memory sharing with the GPU, so that the game's memory could go to swap (see
  Beta 2).
- Result: fresh game, crashed at the first load, 60 s in, before it was playable. The setting was
  on (the log has no `SOTC PC memory: ... imported on use` line).
- Crash screen: game RSS 3.95 GB, **game swap still 0.00 GB**, GPU 3.12 GB, device free 1.75 GB,
  swap free 6.14 GB.
- Log: two guest cold pageouts ran (2387 and 2009 MiB free), the GPU hard cap triggered at
  3205 MiB, and pacing never acted.
- All three runs crashed, and so does plain Beta 4: the setting neither prevents nor causes it.
  Leave it out of extra env.

**Beta 3 result (20/12, one run, Beta 3 + `SOTC_ARENA_COMPACT_PCT=65` tried after):** the texture
cap worked (up to ~2,100 textures, ~1 GB, freed per episode) but GPU memory still reached 4.0–4.3
GB: arenas grew 1.37 → 1.88 GB in the last 90 s while the old eviction retired 1.3 GB of them
(streaming churn). Killed at a load at 20:39 with 738 MiB free. `SOTC_ARENA_COMPACT_PCT=65`:
two silent closes (a colossus fight, a warp) in two runs: dropped, not to be repeated.

## Beta 3 — 0.79.1-rp6.3 (20/12/2026)

Built from `ca6d57a`.

**Added: textures freed when GPU memory is over the cap (`SOTC_TEX_CAP=1`, low-memory profile).**
- Why: GPU memory can't be swapped or reclaimed by Android. The profile's cap
  (`SOTC_GPU_HARD_CAP_MB=3200`) only freed buffer arenas, so it never held: run 8 reached
  4271 MiB (arenas ~1.9 GB, the rest mostly textures) before the low-memory kill at a load.
- What: while the process's GPU memory (kgsl) is over the cap, the texture collector frees cached
  textures not used for 120 collector ticks, up to 40 a pass. Only textures that can be uploaded
  again from the game's memory; no readbacks, so no stalls. Same code path the port already uses
  when the phone has under 1 GB free (`SOTC_TEX_FREE_MB`), just triggered by the cap too.
- Possible cost: a texture freed and needed again is re-uploaded (a short hitch, or a blurry
  texture for a moment).
- Tuning: `SOTC_TEX_CAP_TICKS` (default 120; lower frees sooner), `SOTC_TEX_CAP_PER_PASS`
  (default 40).
- Log: `SOTC TEX CAP: collecting / still over / back under, GPU X MiB, textures Y MiB, N images
  (Z MiB) freed`.
- Measured: not yet.

## Beta 2 — 0.79.1-rp6.2 (20/12/2026)

Built from `d5f278f`.

**Removed: swap-out at each load start (`SOTC_LOAD_PAGEOUT_S`, Beta 1).**
- Why it was added: push the game's memory to swap before each load, so the load's spike fits.
- Measured (run 8, 23 min, colossi 1–2, killed at a load): 145 swap-out passes (32 in the log).
  The first freed 187 MiB; after that each freed between −61 and +146 MiB (10 on average), for
  230–880 ms of CPU each. The crash screen showed `swap 0.00 GB` for the
  game and `swap free 4.22 GB`: the game never used swap. The run 9 load was also killed.
- Why it can't work: the game's memory is shared with the GPU (`SOTC_PC_MEMORY=1`, the driver's
  user-address import), and the kernel locks memory the GPU uses, so it can't be swapped.
  GPU memory was 4.36 GB at the kill, past the 3.2 GB cap, and that cap can only free buffer
  arenas, not textures.
- Result: the native code is back to upstream `682117c`; only the launcher changes remain.

## Beta 1 — 0.79.1-rp6.1 (19/12/2026)

Built from `9c20f61`. Same code as the unnumbered build of `79387e3`.

- **Low-memory profile**, on by default. Measured before it: memory kills at almost every area
  load. With it: 30 min, colossi 1–2, no kill (18/12); later runs still killed at some loads.
- **Swap-out at each load start** (`SOTC_LOAD_PAGEOUT_S=20`). Removed in Beta 2: no effect.
- **Intro skip relabeled** "new game, no saving": the engine's `+nointro` skips the save system
  (no save loaded or written in any skip-intro run). An automatic X press through the menus kept
  saving working but was dropped: slow, unpleasant boot (`b8fac54`, undone by `0b0b1b4`).
- **A740 colour-fix driver** as default: SotC Turnip R3 rebuilt without
  `tu-vauzi-mutable-ubwc` (fixes red/blue swapped on Adreno 740).
- **Own app id** (`io.github.ajncsystem.sotc.rp6`) and name "SotC RP6": installs next to the
  official app. Fixed signing key, so each build updates the last one in place. Updater on this fork.
- CI builds the `rp6` branch; WSL build script `tools/build_rp6_wsl.sh`.
