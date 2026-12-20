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
| Textures freed over the GPU cap | Beta 3 | `SOTC_TEX_CAP=0` | Beta 3 commit |

Low-memory profile values: `SOTC_EVICT_FREE_MB=2048`, `SOTC_PIPELINE_WORKERS=2`,
`SOTC_ARENA_COMPACT_PCT=50`, `SOTC_GPU_HARD_CAP_MB=3200`, `BB_NONSPARSE_ARENA_KB=512`,
`SOTC_GUEST_COLD_MB=2500`, `SOTC_GUEST_COLD_MODE=pageout`, and from Beta 3 `SOTC_TEX_CAP=1`. Any one can be overridden in extra env.

## Beta 3 — 0.79.1-rp6.3 (20/12/2026) — in testing

Built from the Beta 3 commit (see `git log`; filled in after the build).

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
