# Folio Nooir S3 1.6.7 — Continuation Notes

## Current checkpoint — candidate-03 native font integration (2026-12-02)

**State: ACTIVE.** Authoritative source checkout: `D:\fatiha\side\_worktrees\nooir-hardware-foundation-feasibility-20261127`, branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, base `a813188726288d2efb28e78e099cd5c49eae55aa`. The pinned D: PlatformIO Core 6.2.0.post1 wrapper was verified and both BLE-enabled profiles built successfully. Exact BIN/ELF/log hashes and resource usage are at the top of `PORT_HANDOFF.md`; all candidate-01/02 BIN/ELF pairs remain unchanged.

Native TTF/static OTF support is now wired through S3-gated SD family discovery, lazy Reader font loading, streamed `HalFile` access, FreeInk `FtFont`/`FontChain`, the existing runtime `EpdFontFamily` registration, and the existing font-owner release path. `.cpfont` still takes precedence when both forms share a family; built-in fallback remains available. The file limit is 24 MiB, the shared glyph workspace is 16 KiB, and GSUB/GPOS budgets are 64/128 KiB. PSRAM allocation now retries internal memory only after rechecking the 24 KiB internal reserve and largest block. Focused adapter/policy validation passed 9/9.

Candidate-03 is a successful **compile checkpoint only**. No TTF/OTF was loaded on an emulator or device, and no cold/warm timing or runtime heap/PSRAM measurement exists. The source now compile-time-gates the native-font owner member when the S3 feature is absent; that C3-only layout cleanup happened after candidate-03, while the S3 macro expands to the same built code. No C3 firmware was rebuilt.

The shared 1.6.8 `ReaderSettingsDrawerModel` is currently only in its separate dirty worktree. It was inspected read-only; this branch must not copy it. The S3 edge-swipe classifier remains input-only. Pro drawer rendering and action wiring wait for that model to stabilize; Classic remains touchless/button-driven.

**Next:** create a disposable virtual SD with a redistributable TTF/OTF fixture and exercise the real loader through Reader open/close, malformed fonts, fallback, and memory logging. Then connect only Pro input/rendering adapters to the shared drawer model when its owner provides a stable integration point. Review IRAM map attribution before another feature build. No repeat QEMU/SDL2 session unless the font or touch change under test is exercised. Physical testing, BLE/USB/Wi-Fi/SDMMC coexistence, deep sleep, recovery, and safe firmware installation remain open.

## Earlier checkpoint — candidate-01 renderer adapter (2026-12-02)

**State: ACTIVE.** Authoritative source checkout: `D:\fatiha\side\_worktrees\nooir-hardware-foundation-feasibility-20261127`, branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, base source revision before this implementation `a813188726288d2efb28e78e099cd5c49eae55aa`. The D: PlatformIO Core 6.2.0.post1 wrapper and `semantic_version` are available; retain its pinned package home and do not switch to the separate Core 6.1.19 installation.

The FreeInk renderer adapter supports a `FontChain` and passed the focused EpdFont/allocator policy group 8/8. `FreeInkFontMemory` configures a reserve-aware FreeType allocator before `FtFont` initialization in both device profiles. This is partial native-font integration: current Nooir registry/reader selection still loads `.cpfont`; no `FtFont` is instantiated in the application. Discovery, file/EPUB loaders, glyph caching, UI fallback and native-font visual/performance behavior remain unimplemented or unverified.

Fresh BLE-enabled candidate pairs are preserved under `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\milestones\s3-font-psram-20261202\candidate-01\`. The top of `PORT_HANDOFF.md` contains their exact BIN/ELF hashes and memory reports; build logs are in `...\logs\s3-font-psram-20261202\`. The prior Dec 1 pairs were re-hashed and remain unchanged. Both current builds are app-only, marked `NOT FOR FLASHING`, and have not been run in eink-qemu or SDL2. No physical device was flashed.

Continue with bounded native-font loading through existing SD font family and renderer ownership paths, retaining cpfont and built-in fallback. Do not create a parallel font settings model. Pro touch drawer integration remains dependent on the shared original-X4 1.6.8 `ReaderSettingsDrawerModel`; Classic remains button-only. Firmware update/recovery safeguards remain enabled, and physical backup/recovery is still a prerequisite to any separately approved device write.

Earlier notes below are historical and remain intact.

**Updated:** 2026-11-27. **State:** hardware-readiness and parity work resumed for documentation/research. Physical writes remain unauthorized. No firmware rebuild, simulator rerun, or physical test was performed in this continuation.

## Authoritative project state

- Workspace: `D:\fatiha\side\_worktrees\nooir-s3-167-upgrade-20261124`
- Branch: `codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124`
- Base HEAD for this docs-only continuation: `315840fdb4b22ef3709a317f75f98703f2ae407d`
- D: output/evidence roots remain `D:\p\run3`, `D:\p\run4`, and `D:\p\run5`; all preserved. The generated build cache at `D:\fatiha\side\_builds\nooir-s3-v1.6.7-20261124\build-cache` is untracked and must be preserved/excluded.
- Current worktree before this continuation had no tracked source diff. The only untracked item was the cache. Keep any unrelated workspace/release, Web Emulator, Status Bar, and MihonNooir files out of this branch.

## Certified run3 artifact checkpoint (preserve unchanged)

| Device | BIN SHA-256 | ELF SHA-256 | Output |
|---|---|---|---|
| X4 Pro | `03dfc9e157df4d18adb864d87e2bc5a05df34c76e5e77a2304e166f156ba6002` | `3364471f3d65a2a745221a7a31dcae865f1751ed7f166c0c3af849434ce7bb8d` | `D:\p\run3\artifacts\FolioNooir_1.6.7-X4Pro-Experimental.{bin,elf}` |
| X4 Classic | `9fdee5dbd9c5fe9d3bd355627cd74773e71f3ab564d56b2aa39894e7df86ff6b` | `3bc85fdf23f04f9df6d047a42b1509b477f3ec5b4a46aea94b74ddcde12354a7` | `D:\p\run3\artifacts\FolioNooir_1.6.7-X4Classic-Experimental.{bin,elf}` |

Both builds previously succeeded with PlatformIO 6.1.19, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, Xtensa 14.2.0+20251107, 16 MiB DIO flash, 8 MiB OPI PSRAM and the v1.6.6 partition CSV. This continuation re-hashed all four files; hashes matched. No rebuild or overwrite occurred. These are app-only experimental images, not cleared for physical flashing.

## Verified software evidence — do not repeat without a reason

- Exact Pro run3 BIN in eink-qemu 0.9.2, machine `x4pro`, panel `uc8279-68`, known 50,000 ms virtual Power-hold workaround: Reader flow passed 30/30; separate cold QEMU process reopened saved progress and passed 14/14. Exact logs, metrics, screenshots and hashes are in `D:\p\run4\qemu\pro-run3-reader-reopen-fast` and `...\pro-run3-progress-reopen-after-cold-boot`. The older 27/27 is historical and refers to an earlier BIN.
- Run3 QEMU measured Reader page-render median 1,323 ms (samples 2,132/1,310/1,323), BW median 44 ms, 23 panel refreshes in 12,257 ms; QEMU showed about 7.69 MiB allocatable SPIRAM and zero corrupt blocks. These are QEMU baselines, not physical throughput or PSRAM training. Internal heap minima and stack high-water marks were not recorded as comparable baseline metrics.
- USB Drive host harness passed against the activity control flow on 2026-11-26; preserved at `D:\p\run5\logs\usb-drive-activity-host-20261126-final.log`, SHA-256 `4e065e8ea0eb08c44c8b9e571a2e8ca201a51bde095cfc93881fbbb8e41effd0`. It uses stubs and does not test S3 execution, TinyUSB, host transfers, or real SDMMC ownership.
- Classic SDL2 host simulator earlier passed Home/Library, EPUB open, page navigation, Reader exit, and progress-write flow. It is not the Classic S3 BIN; there is no Classic QEMU. No Classic retest was run.
- No physical testing, firmware writes, QEMU reruns, Classic simulator reruns, or firmware builds were performed in this continuation.

## Current implementation and upstream review

The S3 profiles keep Pro and Classic definitions separate. Pro enables GT911 touch, frontlight/warm light and USB MSC; Classic disables touch/light and enables USB MSC. Both request OPI PSRAM and native 1-bit SDMMC. Firmware update routes are disabled in the experimental profiles: OTA check/install return `NO_UPDATE`; the SD FirmwareFlasher APIs are blocked by `NOOIR_DISABLE_FIRMWARE_FLASHING=1`. This is a software write guard, not a recovery system.

The branch’s local `freeink-sdk-s3` submodule remains pinned at `995d9bd523b9c45b18710bca17a3158ce724a7f4`. Current upstream source references reviewed on 2026-11-27:

- CrossPoint Reader `fb72db9614fd474153edb0a58ec78ed0f6b7e8c2`, SDK submodule `de19f154ef0963879592f3baf6da68606122797c`.
- CrossInk `d53849e1c620b7d600d9fe02b544fdf1534d4f51`, SDK submodule `f7fa9b6871192ea27d8aa37a03beaa749462c3ab`.
- Inx Pro `c5a6c7b75e9c6fbd8ce9741e6accd519ab6032e0`, SDK submodule `c996d1b90d5725519f3e479eed99c592c5b081b7`.
- FreeInk SDK main reviewed at `57cd928e7e2e59c109b4389d708e24633be8c7e5`.

These references are MIT licensed. No upstream source was copied in this docs-only continuation. Preserve their notices and attribution if code is imported later. Links and feature comparison are in the updated parity matrix and handoff.

## Open gaps and implementation decisions

- Runtime TTF/OTF is not implemented. Existing firmware reads converted `.cpfont`; FreeType appears in the host conversion pipeline. Do not add runtime parsing/shaping/cache work without a bounded PSRAM/DRAM design, font-license review, same-fixture performance comparison and regression coverage.
- S3 BLE HID is disabled (`FREEINK_CAP_BLE_HID_HOST=0`; BLE excluded in the S3 profile). Do not enable by analogy to C3. First measure BLE/Wi-Fi/USB/Reader coexistence, heap/stack, connection loss and power on the S3.
- USB MSC code and host stubs are present and run3 builds succeeded. Do not repeat/reimplement it absent a concrete defect. TinyUSB enumeration, host transfers, safe eject, real cache release, SDMMC ownership and recovery remain physical-only gaps.
- Battery/charge, RTC, Classic IMU/tilt, orientation, panel variation, Pro touch/frontlight, SDMMC, physical PSRAM, USB, sleep/wake and current draw are source- or SDK-supported to varying degrees but not validated on either Nooir device. Checklists mark these separately.
- No source change was justified by current evidence. Preserve reading stability and the existing BIN/ELF pairs; no build was run.

## Restart priority

1. Identify the exact retail Classic and Pro hardware revisions, panel, connection method, flash/security state and OEM partition maps with read-only collection.
2. Back up SD/user data and internal flash where read access permits; keep confidential D: copies. Validate an independent stock/ROM recovery route on identical spare hardware. Until then, neither BIN is physically flash-ready.
3. Use the model-specific checklists with serial logging and expendable cards only after a separately approved hardware session and recovery gate.
4. Capture physical PSRAM/heap/stack, SDMMC, display, controls, power, USB/eject and persistence baselines separately for each device.
5. Only then consider discrete source changes: first hardware-proven fixes; next font runtime or BLE as isolated opt-in experiments with benchmarks and full reader-format regression.
6. Preserve all earlier artifact/evidence paths. Any justified rebuild gets a new directory/name and hashes; never overwrite run3.

No merge, public release, deployment, physical write, or unrelated project work is part of this checkpoint.


## 2026-11-27 continuation — hardware-foundation feasibility

Current isolated D: branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, base `02d8080d7e6c66dc687071438df5994df9c8f8dc`; candidate SDK pin `de19f154ef0963879592f3baf6da68606122797c`. No app source changed. Two candidate S3 builds and the Pro QEMU Reader/persistence session are preserved. The full review is in `docs/HARDWARE_FOUNDATION_FEASIBILITY_2026-11-27.md`; raw outputs stay under `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127`.

### Next work, in priority order

1. Keep the four run3 and candidate BIN/ELF pairs unchanged; do not rebuild just to regenerate hashes. Do not flash; candidate firmware has no validated safe backup/recovery route.
2. If performance work resumes, first add timing spans for SD read, EPUB decompress, image/glyph decode, render, panel phases, and QEMU host wall time. Reuse an identical fixture and pacing for old Nooir, candidate Nooir and stable CrossPoint; collect enough samples to make p95 useful.
3. Capture reproducible Nooir Lite, Featured Book, Spine, populated Recent/Library/Finished, each reader format, Settings, USB Drive and Pro touch/frontlight screens using genuine cover assets. Record fixture, app identity, screenshot path and hash. Do not compare unrelated UI screens as if they were the same feature.
4. Add timed workloads for selection, shelf pagination, thumbnail cache, 400+ books, warm/cold boot, book open/exit, partial refresh, memory and task stack; USB start/eject/remount remains a separate real-device requirement.
5. Keep Classic SDL2 evidence labeled host-only. If Classic firmware execution is needed before hardware is available, first identify a maintained Classic-capable emulator; eink-qemu currently has no Classic machine.
6. Hardware work starts with exact retail revision identification and a board-matched backup/recovery route, followed by separately approved Pro and Classic acceptance runs. Never use the QEMU full image physically.

The latest test does not justify claiming performance parity or a finished/polished UI. The provisional SDK-layer approach preserves app behavior and builds both profiles, while the remaining evidence above is the gate for any stronger claim.

## 2026-11-27 full UX validation continuation

The Pro QEMU review is extended with a generated EPUB, a 400-file EPUB folder listing, and two-page XTC, XTCH and CBZ smoke tests on the exact preserved candidate Pro image. See `docs/HARDWARE_FOUNDATION_FEASIBILITY_2026-11-27.md` and the D:-only `evidence-index.json` for raw serial logs, screenshots, heaps and hashes. These are emulator results only; CBZ shows a visible next-page cache progress strip.

The prior Classic SDL2 button-navigation pass and screenshots remain host-only. A current-source WSL simulator build was attempted using D:-hosted caches but failed after 18m42s because `FREEINK_CAP_USB_MSC` is undefined for the simulator target. The failed build log is preserved at `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\evidence\full-ux-validation-20261127\logs\classic-simulator-build-attempt02.log`. No source workaround, app build, device flash, or physical test occurred.

The matched QEMU 20-turn comparison shows candidate Nooir at the original Nooir timing level, with no meaningful speedup. The outstanding work is the missing screen-mode review, book-selection/pagination/thumbnail timing, storage/decode/display attribution, current host simulator configuration, and all physical bring-up/recovery checks. Keep the 16 MiB QEMU image emulator-only.

## 2026-12-01 active continuation — priority order

Authoritative workspace remains `D:\fatiha\side\_worktrees\nooir-hardware-foundation-feasibility-20261127` (`D:\ns3`), branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, source base `04bda759eb0fa67fd05e41bd59752c9c4c87aafc`, SDK base `de19f154ef0963879592f3baf6da68606122797c`. The worktree is intentionally dirty; preserve uncommitted SDK USB/Nearby changes and simulator launchers, and do not clean it.

The BLE-enabled Pro/Classic BIN/ELF pair paths and hashes are recorded in `PORT_HANDOFF.md`. They predate the new S3 transient-memory policy. The latest focused host checks are preserved under `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\milestones\s3-capability-20261201\logs\priority1-20261201`.

### Continuation order

1. Reconcile the pinned D: native PlatformIO launcher: default import fails for missing `semantic_version`; the current cache-assisted process reports Core 6.1.19, while the previous handoff records Core 6.2.0.post1. Do not install packages into a shared environment or silently use a different Core. Once exact identity is confirmed, build Pro and Classic into new named output folders and verify BIN/ELF/pair manifests and link maps.
2. Measure memory separately: internal free/largest block, PSRAM free/largest block, IRAM/DIRAM linker sections, task stack watermarks, and BLE allocation/reclaim across Home, EPUB open/render, USB entry/exit, Wi-Fi, and sleep. Existing host policy tests do not replace runtime evidence.
3. Review `FreeInkFont` integration at SDK `de19f154ef0963879592f3baf6da68606122797c` against CrossPoint `4ad46a1875eb082edada02615940b9f195944537` and CrossInk v2.0.0 app commit `2cdd6117568c8877c3180d5fac8d5b20e55d1ac7`. Prototype static TTF/static OTF and bounded glyph caches behind an S3-only opt-in; keep cpfont fallback; measure text layout, draw, cold/warm performance, stack, PSRAM and flash before broader enablement.
4. Build reusable Pro drawer/touch rendering and input adapters against the shared 1.6.8 action/settings model; do not add a second settings model. Preserve button navigation and no-touch capability for Classic.
5. Add shared radio/storage session ownership before linking Nearby or shared sync. Sync/Nearby/plugin UX, protocol, conflicts, and Dark Mode stay owned by original-X4 1.6.8. While MSC is active, all firmware SD access must yield.
6. Keep OTA and SD firmware write safeguards enabled. Physical bring-up remains blocked on exact-model full backup and independent recovery validation; no physical flashing is authorized.

Current code updates: bounded PSRAM reserve policy and pool telemetry for PixelCache; XTC/XTCH external headroom guard; USB activity BLE-sensitivity source gate; focused source/host checks passed. No firmware rebuild, QEMU run, SDL2 rerun, or physical test occurred after these code changes.

## 2026-12-01 capability follow-through

The preserved BLE Pro/Classic pairs are still the latest certified firmware; neither includes the newly added bounded transient PSRAM policy. Their sidecars identify root source commit 04bda759eb0fa67fd05e41bd59752c9c4c87aafc, dirty source state, and build-manifest SHA-256 1b8adae97f0b8650baa94cd1eee2a7f722640871810202681849553d26d012bb. Do not rebuild with the cache-assisted PlatformIO Core 6.1.19 in place of the pair's recorded 6.2.0.post1.

Completed since the prior handoff: bounded allocation policy for PixelCache and XTC/XTCH; separated internal/PSRAM free and largest-block telemetry on PixelCache; USB MSC now gates BLE entry and requests lifecycle re-evaluation on exit; the SDK MSC test now proves 40-sector aligned transfers service the watchdog and yield at each 16-sector chunk. Focused test logs and hashes are recorded in PORT_HANDOFF.md and PORT_SOURCE_DELTA.json.

The shared FreeInk SDK source changes are committed locally as 2418201 on codex/nooir-s3-capability-20261201. They include BLE host admission/reconnect control, Nearby radio ownership, and USB MSC watchdog/sync work. The source commit is not on a remote: upstream write access was unavailable and automatic review blocked transfer to the user's separate SDK fork without explicit authorization. Preserve the local commit. Once the destination is authorized, back up that branch and update the Nooir SDK gitlink deliberately.

Next: restore the exact D: PlatformIO Core 6.2.0.post1 launch without package installation or shared-environment changes; then build both profiles into new artifact folders. Measure internal and PSRAM free/largest/minimum heap separately, linker IRAM/DIRAM, and task stack watermarks. Prototype the FreeInkFont bridge while preserving cpfont, and keep it opt-in until flash/stack/performance are measured. Implement Pro touch presentation only as an adapter to the shared 1.6.8 Reader action/settings model. Add app-level radio/storage leases before linking Nearby or sync. Hardware BLE/MSC/SDMMC, deep-sleep, display/touch, and recovery remain unverified.

## 2026-12-01 follow-up — published SDK pin and cpfont PSRAM tier

The user's approval now covers `toshio2011/freeink-sdk`; the reviewed 20-file SDK tree is backed up on `codex/nooir-s3-capability-20261201` at `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Its tree exactly matches the local `241820166e4cfd120e969ead80e31d70e284c946`; the API-created commit SHA differs, but both use parent `de19f154ef0963879592f3baf6da68606122797c`. The Nooir S3 submodule URL and gitlink now point to the published fork revision. The earlier pending-approval notes in this file are historical.

New root-source change: the `.cpfont` per-page bitmap byte arena may use PSRAM at 8 KiB or larger, only if both the 64 KiB total and 16 KiB largest-block PSRAM reserves survive. Metrics and lookup structures stay internal; fallback uses the existing internal admission policy. Pure policy tests passed 2/2, but the S3 allocator branch has not been firmware-compiled. The BLE BIN/ELF pairs remain unchanged and do not include this change.

CrossInk v2.0.0 app commit is `2cdd6117568c8877c3180d5fac8d5b20e55d1ac7`, pinned to SDK `f7fa9b6871192ea27d8aa37a03beaa749462c3ab`. Nooir's SDK pin `de19f154ef0963879592f3baf6da68606122797c` descends from that SDK commit. Source review found the `HalScalableFont` FreeType adapter, streaming windows, fixed PSRAM arenas, and bounded caches; Nooir's app still uses cpfont and does not link FreeInkFont. See the new handoff section and upstream comparison addendum for the integration gap and feature list.

The exact PlatformIO Core mismatch remains unresolved, so do not start firmware builds until the D:-only launch is restored. Keep native-font work opt-in, preserve cpfont, and do not duplicate shared 1.6.8 Reader settings or menu models. Before hardware, retain firmware-write safeguards and require exact-model backup plus independently validated recovery.

## 2026-12-01 continuation correction — SDK backup and font memory tier

This status supersedes earlier statements in this continuation that the SDK changes were local-only or that the Nooir parent still needed approval to update the SDK pin. The user approved `toshio2011/freeink-sdk` and the dedicated development branch. Published SDK commit `4d01f71ec5f322987cad4a309684ae2f6f6dc047` (tree `f9c3b30b320dbe7658c9d9e447d2cd881539806d`) matches the reviewed local SDK tree at commit `241820166e4cfd120e969ead80e31d70e284c946`. The Nooir `freeink-sdk-s3` submodule URL and gitlink now point to that fork revision. CrossInk v2.0.0's exact SDK gitlink is `f7fa9b6871192ea27d8aa37a03beaa749462c3ab`; Nooir SDK base `de19f154ef0963879592f3baf6da68606122797c` descends from it and is seven commits ahead.

The `.cpfont` mini bitmap arena has a new guarded PSRAM placement path for requests >=8 KiB, reserving 64 KiB external free memory and 16 KiB external largest block. Internal metadata and fallback remain. The pure host policy tests passed 2/2; no firmware build or target-runtime measurement was made. Keep the certified BLE BIN/ELF pairs unchanged.

Next implementation sequence: restore the exact certified D: PlatformIO Core, then build only after the S3 font allocator and dependency changes are ready; prototype FreeInkFont behind an S3-only opt-in with cpfont fallback and measure flash/IRAM, internal heap, PSRAM, stack, cold/warm draw and page layout; then build Pro touch drawer input/presentation adapters against the shared 1.6.8 action/settings model. Add application-level radio/storage leases before connecting shared Nearby or sync. Preserve Classic's button-only path. OTA/SD writes stay disabled pending independently proven recovery; no physical flash is authorized.

### 2026-12-01 Pro drawer input groundwork

Added a pure, allocation-free edge-swipe classifier in `src/activities/reader/ReaderDrawerGesture.h`, with separate left/right open/dismiss transitions and explicit Pro touch/settings gates. Focused CMake host validation passed 4/4; log and SHA-256 are recorded in `PORT_HANDOFF.md` and the source-delta manifest. This is not wired into the active menu, so do not describe the Reader UI as having a drawer or live-page preview. Continue only once the shared 1.6.8 menu/action contract is available. The current full-screen menu and top-edge gesture remain unchanged; Classic receives no touch behavior.

### 2026-12-01 reserve-gate correction and validation

The cpfont PSRAM path now requires both external-memory headroom and the 24 KiB internal Reader reserve. It also calls the existing Reader allocation-admission hook with no internal contiguous allocation request before using PSRAM, so the memory-policy tier does not bypass render safety gates. A combined focused CMake run passed **7/7** policy and drawer tests. The log is `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\logs\priority1-20261201\s3-memory-and-drawer-focused-test-02.log`, SHA-256 `3e416b9c2a0c60131f5c193c0eac48fa543a0a4c65bfdab63e2d146a76588316`. This validates pure policy and gesture logic only; the `BOARD_HAS_PSRAM` firmware allocator branch remains uncompiled because the only local PlatformIO Core is 6.1.19 and missing `semantic_version`.

### Drawer adapter portability re-run

After switching the new header to standard fixed-width integer names and adding final newlines, the focused `ReaderDrawerGesture` target rebuilt and passed 4/4 again. Log: `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\logs\priority1-20261201\s3-pro-drawer-gesture-final-test-03.log`; SHA-256 `b9495f7902d63f4fa2c37246c9ecc82673234c79209b3f618703af5764b1429d`. No gesture behavior changed in this cleanup.

### Native font raster bridge groundwork

`src/util/S3RasterGlyphAdapter.h` adds an allocation-free conversion from FreeInkFont-style 8-bit glyph coverage to the existing packed 2-bit `EpdFont` bitmap order. It bounds dimensions to `EpdGlyph` limits, validates caller-owned capacity before writing, and leaves the current `.cpfont` renderer untouched. Combined focused tests passed **10/10** (three memory-policy, four drawer-policy, three raster packing tests). Log: `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\logs\priority1-20261201\s3-font-gesture-memory-tests-04.log`; SHA-256 `f7087444caebf788c12aa60c983637654fccaab559b4493137558d286fecd7cd`. This helper is not yet called by `GfxRenderer` and does not implement TTF/OTF discovery, embedded-font decoding, layout metrics, fallback, or a glyph cache. No firmware build or font timing measurement was made.


## 2026-12-01 handoff — FreeInk render-path bridge

D: Core 6.2.0.post1 PlatformIO environment has been restored with semantic_version in the pinned Python/home; wrapper: `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\tooling\platformio\run-pio-core-6.2.ps1`. No firmware build was attempted. A native font adapter is connected to EpdFont/GfxRenderer callbacks and passed its 3 focused host tests. Next: add a lifetime-safe FreeInk font owner/loader and family discovery/selection, embedded EPUB font handling and UI fallback; keep cpfont as fallback. Then compile both profiles with the pinned wrapper and collect flash/IRAM/DIRAM/internal heap/largest-block/PSRAM data.

For Pro touch, wait for the shared 1.6.8 ReaderSettingsDrawerModel before wiring edge gestures to the Reader. The current classifier alone does not implement a drawer. Preserve Classic touchless. Uncommitted USB MSC/exporter/launcher changes are separate local work and were not in the font commit.
