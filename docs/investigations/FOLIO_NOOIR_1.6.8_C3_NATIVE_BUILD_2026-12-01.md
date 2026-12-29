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

## Follow-up — 2026-12-02

The source workstream resumed on 2026-12-02. A separate incremental candidate directory was created at `artifacts/1.6.8-dev-page-annotations-candidate-20261202`; it contains no new BIN or ELF.

The earlier Windows console encoding issue is no longer the observed blocker: the D:-resident Python 3.12 environment reported UTF-8 file and locale encodings with `PYTHONUTF8=1` and `PYTHONIOENCODING=utf-8`. The incremental command completed ESP-IDF/CMake configuration and dependency discovery, then stopped before application C++ compilation with:

```text
ModuleNotFoundError: No module named 'SCons.Tool.FortranCommon'
```

The preserved log is `.logs/firmware-page-annotations-candidate-20261202.log` (82.72 seconds). `PLATFORMIO_CORE_DIR` and the active PlatformIO core were confirmed as `D:\pio`; its installed Espressif platform manifest pins pioarduino `tool-scons` 4.40801.0, while this build log also shows PlatformIO requesting `platformio/tool-scons @ ~4.41101.0`. After the failed run, `D:\pio\packages\tool-scons` was absent; the unrelated user-level C: package still contains SCons 4.8.1. This points to a conflicting or incomplete package resolution, but the exact cause is not yet proven.

Do not repeat the firmware command until the active SCons executable/module path and the two package versions are traced from the D:-resident PlatformIO configuration. Keep any repaired package cache on D:. Then make one incremental C3 attempt in the separate candidate directory. A successful Dec 1 candidate at `artifacts/1.6.8-dev-calendar-journal-validation-20261201` remains a prior checkpoint only; it does not include the Dec 2 page-annotation or auto-turn changes.

Dec 2 source additions include page-only annotations in the existing clipping records and auto page turn in TXT/CBZ, plus the shared auto-turn timing helper. Focused host checks passed 10/10 for ClipFile annotations, 10/10 for web streaming contracts, and 9/9 for auto-turn and TXT/XTC drawer models. These results do not establish firmware compilation or device behavior.


## Follow-up — 2026-12-02 12:36 MYT

A fresh Original-X4 C3 build completed successfully after the D:-resident UTF-8/SCons environment was resolved. It is separate from the earlier page-annotation/auto-turn BIN/ELF and does not overwrite it.

- Candidate: `artifacts/1.6.8-dev-edge-status-bars-candidate-20261202/`
- Profile/toolchain: `gh_release_nooir168_dev_x4`, PlatformIO Core 6.1.19, pioarduino 55.03.37, SCons 4.8.1.
- Build log: `.logs/firmware-edge-status-bars-candidate-20261202.log`; successful build took 369.65 s.
- BIN: 6,066,000 B; SHA-256 `4ACE170D9608D28755AA7A30AC04108C5AE18429DFB5CC62596DFEF0C73681BA`.
- ELF: 93,536,396 B; SHA-256 `48F50A1101DE55563E13A67C1F2060406845E1DC2832F6B6AEBABA3FB951E1`.
- App flash: 6,051,845 / 6,553,600 B (92.3%); RAM: 68,772 / 327,680 B (21.0%).
- Independent top/bottom status-content settings compiled. Existing shared settings remain the default when older profiles omit the new fields.
- Focused override resolver host smoke passed 11 compile-time checks; log: `artifacts/1.6.8-dev-edge-status-bars-20261202/host/status-bar-edge-override-smoke.log`.
- The earlier Dec 2 BIN was rehashed and remains `D69A2C7CB5BB4B64D64AE0E37AB04B777388FBECFF1C780CAA64A47E88B5BAF6`. No physical test or flash was performed.

Continue source work without rebuilding until another meaningful milestone or a concrete defect requires it.


## Cloud continuation and pinned build record — 2026-12-02

Verified versions from the successful local Dec 2 compile and pioarduino 55.03.37 manifest:

- PlatformIO Core 6.1.19; Espressif32 55.03.37.
- Arduino core 3.3.7; ESP-IDF 5.5.2; C3 riscv32 toolchain 14.2.0+20251107.
- SCons 4.8.1 (PlatformIO package 4.40801.0).
- Profile gh_release_nooir168_dev_x4, Original X4 ESP32-C3; board esp32-c3-devkitm-1.
- FreeInk gitlink 958720659ea289ae325e83db20049d0ea844800d. Tracked Nooir patch SHA-256 `e30fbecc7b58f8ab250375839d06741abb3d4a4cc10fc39f2690918c11cb6fa5`; pre-build verifier checks base, patch, and four-file delta.
- Tracked ESP-IDF dependencies.lock records target esp32c3 and component versions/hashes. PlatformIO libraries are in the cloud guide.
- Host regression: CMake/Ninja, C++20, GoogleTest v1.17.0.

.github/workflows/folio-nooir-1.6.8-cloud.yml runs on branch pushes/manual dispatch, checks out recursive submodules, runs CTest, then compiles C3 and uploads BIN/ELF/logs. It uses no cross-run PlatformIO cache to avoid stale SCons conflicts and invokes no flash target.

The local candidate remains artifacts/1.6.8-dev-edge-status-bars-candidate-20261202/ (BIN 6,066,000 B; ELF 93,536,396 B; flash 92.3%; RAM 21.0%). The 719/719 run from Nov 30 is historical. Current cloud tests/build are pending Actions. Preserve caches, sdkconfig diagnostics, artifacts, logs, simulator data, and reference screenshots.


### Cloud configure finding — 2026-12-02

GitHub Actions run 46830088071 stopped at CMake configuration because four host suites looked for ArduinoJson under a previously populated .pio/libdeps directory. No host test executable ran, and the firmware job correctly remained skipped. The host test project now FetchContents the firmware-matched ArduinoJson v7.4.2 tag at its root and shares that include path with the four suites. A new branch push will verify the fix; until then the current full cloud regression and C3 compile are pending. This failure did not alter or invalidate any preserved local candidate. Run: https://github.com/toshio2011/folio-nooir/actions/runs/46830088071


### Cloud build finding — 2026-12-02

Run 46830534578 configured successfully and compiled 118 of 261 host build steps before the web-stability test failed on missing generated I18nKeys.h. No CTest cases ran; the firmware job was skipped. Root CMake now invokes the repository translation generator into the build tree and shares that include directory with host targets. The next branch push will verify this clean-checkout path. Existing firmware candidates are unaffected. Run: https://github.com/toshio2011/folio-nooir/actions/runs/46830534578

## Cloud validation follow-up — 2026-12-02

The first clean cloud firmware attempt is recorded at workflow run 46831484189, source 8324db9aaad7766a98be9f5ea05bd553b05facf5. Host CMake configure/build and CTest passed 858/858. The Original X4 C3 compile did not produce a BIN/ELF: compilation failed in src/sync/SyncFiles.h, SyncIds.cpp, and SyncParked.cpp because the code referred to FsFile, which is not declared by the production lib/hal/HalStorage.h; the production handle class is HalFile. Test stubs aliased FsFile to HalFile, masking the mismatch.

Commit 60185 changes the production references to HalFile and removes the test aliases. Follow-up run 468348 compiled those files successfully before exposing a separate SyncPending settings API mismatch. No local firmware build was started. Validate the current SyncPending fix with the next branch workflow. Do not retire local environments until the complete host regression and C3 build both succeed.

The host log and failed firmware log/tool record remain in GitHub artifacts 15579852381 and 15580999908 respectively (90-day retention); prior local BIN/ELF candidates and cleanup reports/manifests are unchanged.

## Cloud validation follow-up — second clean run

Run 46834882689 at source 60185aae04f884202d1f5683ef264b163464e39f passed CMake configure/build and CTest 858/858. The Original X4 C3 compile then failed in src/sync/SyncPending.cpp because CrossPointSettings has no shouldTrackReadingStats() member. The host-only CrossPointSettings test stub provided that method and hid the firmware mismatch. The Nooir settings model has no separate statistics-tracking preference; KoReader Sync Stats is the existing user-controlled gate.

The current focused change removes the invalid settings dependency, keeps the existing getSyncStats() gate, adds a focused disabled-toggle test, and removes the masking stub. No local build was started and no cloud BIN/ELF was produced. Host and failure logs remain in run artifacts 15581338443 and 15582711719, respectively (90-day retention). Validate this change with the next branch workflow before retiring local dependencies or environments.
