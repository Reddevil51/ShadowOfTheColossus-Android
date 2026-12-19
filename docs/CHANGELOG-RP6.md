# SotC RP6 beta builds

Every update to the `rp6` branch that changes the app gets the next beta number:
`versionName` `0.79.1-rp6.N` and `versionCode` `9100 + N` in `app/build.gradle`, the same `VERSION` in
`BuildConfigLite.java` (shown in the launcher and logged as `SOTC_PORT_VERSION`), an entry here, and
a git tag `v0.79.1-rp6.N` (pushed from the PC: tags cannot be pushed from Claude's workspace). The GitHub Actions artifact and the APK inside it are named
`SotC-RP6-0.79.1-rp6.N`, so a log or a screenshot says which
build it came from.

## Beta 2 — 0.79.1-rp6.2 (next)

- (nothing yet)

## Beta 1 — 0.79.1-rp6.1 (19/12/2026)

First numbered build. Same code as the unnumbered build of 79387e3 that was being tested.

- Low-memory profile for 12 GB devices, on by default (Advanced): 2 GB headroom, 2 pipeline
  workers, arena compaction at 50%, GPU cap 3.2 GB, 512 KiB arena pages, game memory swapped out
  under 2.5 GB free (`MADV_PAGEOUT`).
- Swap-out at each load start (`SOTC_LOAD_PAGEOUT_S=20`): one pass when the game starts a save
  or area load, then passes every 2 s for 20 s. Off: `SOTC_LOAD_PAGEOUT_S=0`.
- Intro skip labeled "new game, no saving": the engine's `+nointro` skips the save system.
- Default driver: SotC Turnip R3 rebuilt without `tu-vauzi-mutable-ubwc` (fixes red/blue swap on
  Adreno 740).
- Own app id (`io.github.ajncsystem.sotc.rp6`) and name "SotC RP6", installs next to the official
  app; fixed signing key, so every build updates the previous one in place; updater on this fork.
- CI builds the `rp6` branch; WSL build script `tools/build_rp6_wsl.sh`.
