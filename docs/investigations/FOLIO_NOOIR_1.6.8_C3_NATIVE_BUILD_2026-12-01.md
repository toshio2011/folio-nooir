# Folio Nooir 1.6.8 — C3 build staging investigation

**Date:** 2026-12-01
**Worktree:** D:\fatiha\side_worktrees\folio-nooir-1.6.8-development-20261126
**Target:** Original X4 ESP32-C3, gh_release_nooir168_dev_x4
**Result:** No fresh BIN/ELF was produced in this attempt. Existing candidates remain preserved.

## Attempts and observations

- The earlier WSL PlatformIO attempt spent about six minutes unpacking the ESP32 core 3.3.7 library archive through the D: mount and stopped around 10%. Its Python process was waiting in p9_client_rpc; see artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/build.log.
- A native Windows PlatformIO environment was then staged on D: using the existing Python 3.12 runtime and a D:-resident virtual environment. Its D:-resident stage root is D:\fatiha\pio168_nooir_20261201; D:\pio is a short junction to the D:-resident PlatformIO core to stay under Windows path limits. The candidate output directory is artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201.
- The native attempt installed/cached platform, ESP32 core 3.3.7 libraries, ESP-IDF, compiler tools, SCons and local dependencies on D:. It generated the web headers and began language-table generation.
- At about 16:45 MYT, PlatformIO's output callback raised UnicodeEncodeError because a non-ASCII language label was written through the Windows cp1252 console. The worker process remained alive, but the candidate build output tree and log did not show further progress. The operation was interrupted cleanly around 16:52 MYT.
- No fresh firmware.bin or firmware.elf appeared in the new candidate directory. The partial logs, caches, dependencies, and build staging directories remain on D:. Free space was about 8.9 GB when checked. No PlatformIO/SCons process remained after the interrupt.

The Unicode output exception is confirmed. Whether the underlying SCons child had begun compilation before the output thread failed is not established; do not claim a target compile or a compile failure from this attempt.

## Exact continuation

1. Keep using the same D:-resident Python 3.12 virtual environment, PlatformIO packages, short D:\pio junction, stage root, and separate 1.6.8 candidate output. Do not reinstall the packages or use the interrupted WSL extraction path.
2. Before one incremental build attempt, set Python output to UTF-8 for that process using PYTHONUTF8=1 and PYTHONIOENCODING=utf-8, and retain a fresh log in the same candidate logs directory.
3. Confirm the D:-resident build output is advancing. If the console error recurs or output stops, interrupt cleanly and record the exact point; do not repeatedly restart the same SCons operation.
4. Only call the target firmware compiled after the command exits successfully and a matching BIN/ELF pair, size report, hashes, and profile/header checks are recorded. Compare flash and RAM against the preserved prior candidate; do not overwrite it.

## Preserved baseline

The 2026-11-30 candidate at artifacts/1.6.8-dev-roadmap-candidate-20261130-journal contains a matching firmware.bin (6,217,328 bytes) and firmware.elf (90,816,932 bytes). Their SHA-256 hashes are recorded in the 2026-12-01 handoff. The 719/719 host regression log remains at .logs/ctest-1.6.8-dev-candidate-719-20261130.log. These artifacts are not to be overwritten.
