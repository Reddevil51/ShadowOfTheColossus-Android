# SotC-Android: Retroid Pocket 6 fork (branch `rp6`)

Changes on top of upstream v0.79.1, for the Retroid Pocket 6 (Snapdragon 8 Gen 2, Adreno 740,
12 GB, Android 13). Each one can be turned off.

## What changed

| Change | Where | Turn it off |
|---|---|---|
| Own app id `io.github.ajncsystem.sotc.rp6` and name "SotC RP6": installs next to the official app, with its own data and saves | `app/build.gradle`, `AndroidManifest.xml` | - |
| Bundled driver `Turnip_R3_SotC_A740.zip` as the default: the SotC Turnip R3 rebuilt without StevenMXZ's `tu-vauzi-mutable-ubwc.patch` (that patch swaps red and blue on the Adreno 740) | `drivers/`, `DriverInstaller.java` | Video driver page |
| Low-memory profile, on by default (values below) | `Settings.java` | Advanced → "Low-memory profile (12 GB devices)"; `extra_env` overrides each value |
| Intro skip relabeled: "Skip the intro movie and the title screen" uses the engine's `+nointro`, which also skips the save system (no save loaded or written in any skip-intro run, 18/12). An automatic Cross press through the menus worked but was dropped (slow, unpleasant boot) | `Settings.java`, `LauncherActivity.java` | label only |
| Swap-out at each load start (`SOTC_LOAD_PAGEOUT_S=20`, in the low-memory profile): when the game logs `st_gameflow() starting game` (title → game, and every area load), one MADV_PAGEOUT pass over the game memory runs at once, then the free-memory check may act every 2 s (not 10 s) for 20 s. Log: `SOTC GUEST COLD: pageout at load start / during load with X MiB free, Y MiB after`. Only the game's own RAM can go to swap; GPU memory cannot | `runtime_memory.c`, `runtime_file.c`, `Settings.java` | `SOTC_LOAD_PAGEOUT_S=0` |
| In-app updates look at this fork's releases | `Updater.java` | - |
| GitHub build also runs on `rp6`; the Firebase step only on upstream | `.github/workflows/build.yml` | - |
| WSL build script | `tools/build_rp6_wsl.sh` | - |
| Fixed debug signing key `tools/rp6-debug.keystore`: builds from GitHub and from a local machine update each other in place | `app/build.gradle` | - |

## Low-memory profile

```
SOTC_EVICT_FREE_MB=2048      headroom: eviction starts under 2 GB free (default 1536)
SOTC_PIPELINE_WORKERS=2      fewer shader compiles at once, smaller spikes at new areas
SOTC_ARENA_COMPACT_PCT=50    arenas under 50% full are compacted (default 30)
SOTC_GPU_HARD_CAP_MB=3200    GPU memory cap (default 35% of RAM, ~3.9 GB)
BB_NONSPARSE_ARENA_KB=512    512 KiB arena pages (default 1 MiB)
SOTC_GUEST_COLD_MB=2500      idle game memory to swap under 2.5 GB free (default 640)
SOTC_GUEST_COLD_MODE=pageout at once (MADV_PAGEOUT) instead of MADV_COLD
```

Needs swap: turn on 4 GB of "virtual RAM" in the Retroid's handheld settings.

## Measurements (18/12/2026, upstream v0.79.1 APK + the A740 driver, 720p internal, 30 FPS, textures High)

| Settings | Result |
|---|---|
| Defaults | Android's low-memory killer at area loads: 75 s, 203 s, 970 s, ~1044 s; best run 17 min |
| + headroom 2048, 2 workers | killed at 203 s (walking back into the Shrine) |
| + 4 GB virtual RAM | killed at 65 s (loading the save after the title demo) |
| + compaction 50, GPU cap 3200 | killed at 46 s (save load) and 150 s (area change); arenas ~60% full |
| + textures Off | survived the Shrine transition, killed entering colossus 1's area at 258 s; GPU memory unchanged (3.4-3.9 GB): textures are not where the memory is |
| + 512 KiB arena pages (textures High) | 10 min, colossus 1 and its cutscene, killed leaving the Shrine; arenas ~70% full; 21-22 FPS per minute vs 15-19 |
| + guest memory to swap (pageout under 2.5 GB) | **30 min, colossi 1 and 2, on to the 3rd, no memory kill** |
| 256 KiB arena pages | not measured cleanly (the log was overwritten); kept 512 |

Earlier findings: the launcher's "game swap 0.00 GB" did not change in any run; the guest memory is a
shared memfd, so its swap may not be counted there. Almost every kill was at a load or area change,
a 1-2 s spike (e.g. 265 new arenas, +460 MiB, plus the game's own memory) faster than swap.

## Not done yet

- Performance work (next).
- Code changes to the memory paths (back-pressure on arena creation when memory is critical;
  compaction of single-page arenas under pressure) if crashes come back.
