# Folio Nooir 1.6.8 original X4 roadmap

**Updated:** 2026-12-02
**Target:** Original XTEINK X4 (ESP32-C3, 16 MB flash)
**Development branch:** `codex/folio-nooir-1.6.8-development`
**Worktree:** `D:\fatiha\side_worktrees\folio-nooir-1.6.8-development-20261126`
**Latest cloud status (2026-12-02):** run 46831484189 at 8324db9aaad7766a98be9f5ea05bd553b05facf5 passed 858/858 and found the FsFile/HalFile mismatch. Follow-up run 46834882689 at 60185aae passed 858/858 after that fix, then found SyncPending calling nonexistent CrossPointSettings::shouldTrackReadingStats(). Current changes use the existing KoReader Sync Stats toggle and await another cloud run. No cloud firmware image has been produced; prior candidates remain preserved.

This is the ordered product and validation plan for the isolated 1.6.8 development branch. The current implementation record and source lineage are in the [1.6.8 continuation checkpoint](../milestones/FOLIO_NOOIR_1.6.8_DEV_CONTINUATION_2026-11-26.md). Keep the published 1.6.7 image, the X4 Pro/Classic S3 port, Web Emulator, Status Bar experiment, MihonNooir, and migration archives separate.

CrossInk-inspired work and its live implementation state are tracked in the [1.6.8 CrossInk enhancement checklist](FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md).

## Unified multi-device acceptance and toolkit safeguards — 2026-12-05

The original X4 product features, phases and guardrails above remain intact. Their multi-device convergence is tracked in the [authoritative unified integration plan](../integration/FOLIO_NOOIR_1.6.8_UNIFIED_INTEGRATION.md), the owner/status/release-gate [completion matrix](FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md#consolidated-cross-device-acceptance-matrix--2026-12-05), and the live [integration queue](../integration/QUEUE.md). These links add acceptance evidence without replacing existing roadmap work.

The current cross-device gates include the C3-owned Reader drawer visual fix and per-spine grayscale Bookish polish; the C3-owned shared touch UI with S3 validation for X4 Pro and Picco-owner validation for BOOX Picco; actual simulator screenshots and visual regression assertions; permanent per-device CrossPoint/CrossInk/FreeInk compatibility tracking; and Website-owned Device Toolkit browser coordination with separate device-specific backup, flashing, debugging and recovery safeguards. The implementation, integration, simulator validation and physical acceptance states are recorded separately. Existing unauthenticated device APIs and all firmware-write/restore/recovery operations remain disabled until their specific trust and per-device safety evidence is accepted. These gates do not pause independent 1.6.8 implementation.

## Guardrails

- Reading stability, BLE admission policy, and existing memory thresholds take priority over decoration and background work. Preserve the adaptive disconnect-render-cleanup-reconnect cycle, worker-owned shutdown, command retention, event-scoped recovery, NimBLE pools, and BLE-OFF behavior.
- Preserve Main and Lite, all current shelf layouts, X3 source compatibility, cached geometry, selection stability, partial redraws, thumbnail memoization, and the existing render/navigation/focus geometry source.
- Use deterministic fixed-size geometry and bounded scratch storage. Do not add repeated SD reads, metadata parsing, thumbnail decoding, large heap buffers, or full-screen redraws to selection/navigation paths.
- Personal ratings/reviews/favorites stay separate from imported EPUB/Calibre metadata and reading progress. Keep reset, rename, move, reread, cache-clear, migration, and atomic-save semantics explicit.
- Report host, emulator, and physical evidence separately. Missing hardware measurements remain open; simulator results cannot establish device timings, heap shape, stack use, refresh quality, watchdog behavior, or BLE stability.
- No public release, stable merge, or physical flashing is authorized. A reviewed push to the Folio 1.6.8 development branch is permitted when explicitly requested; do not push unreviewed source.

## Phases and gates

### 0. Preserve the 1.6.7 comparison point

Keep the exact official 1.6.7 original-X4 source and firmware artifact preserved. Record source identity, build profile, BIN/ELF identity, compiler report, C++ and Python contracts, and upstream SDK patch provenance. Retain existing 1.6.7 hardware and BLE audit results as historical evidence only.

Capture the same simulator fixtures before and after each visual change: Main one-row, Lite one-row, Lite two-row, and Lite three-row. When available, measure cold/warm Home load, shelf navigation and selection, Reader exit, partial redraw/refresh behavior, thumbnail load, dense 400+ book Library navigation, free heap/largest block, stack, and BLE/Reader regression behavior. Label each measurement host, emulator, or physical and state the method.

### 1. Spine visual improvements (active)

Build on `SpineShelfPlanner`, the shared spine renderer, and current Main/Lite layouts. Bookish is an optional decoration preference beside Original Spine; it is not a replacement Home theme. Current source refines title placement from visible glyph bounds, paper edges, natural binding seams, varied book dimensions, bounded lean geometry, ornaments, shelf details, and optional plants/bookends. Geometry remains deterministic and bounded. The focused planner suite passed 35/35 on host. The newest appearance and refresh behavior remain unverified on the consolidated firmware and physical X4.

The current Bookish implementation remains optional beside Original Spine. Focused geometry tests passed; pixel appearance, device refresh behavior, Main/Lite integration, and physical performance remain pending.

### 2. Personal book ratings, reviews, and favorites

Current source integrates the existing 0–5 rating with Featured Book, Book Details, personal reviews, favorites, and Web UI editing. Ratings/reviews are separated from reading-progress reset and sleep-image favorites. Review their bounded persistence, path identity, migration and lazy-load behavior in the current implementation before further changes. Source is present; the current worktree has not completed a fresh firmware build or physical validation. See the CrossInk checklist and 2026-12-01 handoff for evidence.

### 3. Library organization

Current source adds rating/favorite filtering, author/series sorting, tag/collection filters, custom folder.bmp lookup, bounded 24-entry incremental scans, and an index vector that avoids duplicating visible filename strings. These changes remain source-only pending focused tests, large-library fixture/performance coverage, memory measurement, and a fresh target build. Preserve the existing filename search and recency shelves.

### 4. Reader settings and presets

Current source includes global defaults, per-book overrides and named presets, with compact format-specific Reader drawers for EPUB, TXT, XTC/XTCH and CBZ. Controls are scoped to each format, and typography edits preview on the actual page where applicable. Focused drawer/snapshot host suites have passed; persistence, C3 flash/RAM, refresh and physical behavior still require the consolidated target build and device review.

### 5. Upstream feature evaluation and font feasibility

Compatible CrossInk/CrossPoint resource, typography, Dark Mode, drawer, sync, nearby-device, and plugin architecture is tracked in the persistent enhancement checklist. Local language/hyphenation management and Text Darkness are source-implemented; remote catalogs remain blocked on a trusted compatible endpoint/keyset. Keep native TTF/OTF as a measured C3 flash/RAM feasibility decision. Do not duplicate S3-only work.

Reference snapshot: INX Pro commit `c5a6c7b75e9c6fbd8ce9741e6accd519ab6032e0`. Do not copy its per-book byte-per-pixel rotated buffer or its larger cache design into the original-X4 C3 implementation. Preserve license notices and attribution if any upstream code is ever adopted.

### 6. Release-candidate evidence (future gate)

Run C++ and Python contracts, exact original-X4 PlatformIO build, artifact/header checks, and regression review for EPUB CSS/images/RTL, EPUB/XTC/XTCH/CBZ, dictionaries, bookmarks/clippings, stats/achievements, sleep screens, Web UI, BLE/IINE, SPI-array and byte fallback, and X3 source paths. Physically measure the exact candidate for cold/warm Home, all layouts, dense Library, thumbnail loading, reader/page/exit paths, refresh behavior, free heap/largest block, stack, BLE lifecycle, and long-session stability. Keep the no-device watchdog and partial NimBLE initialization rollback open until explicitly resolved. Do not release or flash without separate authorization.

## Current 2026-12-01 checkpoint

The preserved 2026-11-30 1.6.8-dev BIN/ELF pair and 719/719 host regression log remain unchanged. The latest host checks passed: Bookish planner 35/35, status geometry 4/4, Web/clipping contracts 9/9, and BookStateStore/metadata/journal 14/14. The current D:-resident source worktree includes additional Reader, resource, library, and personalization implementation, but the new C3 candidate did not compile in today's attempt. The native build hit a cp1252 UnicodeEncodeError and stopped showing progress; it was interrupted cleanly. No new BIN/ELF or physical test is claimed. The exact feature states, logs, dirty-tree boundaries, and continuation steps are in the [2026-12-01 handoff](../milestones/FOLIO_NOOIR_1.6.8_DEV_HANDOFF_2026-12-01.md) and [C3 build investigation](../investigations/FOLIO_NOOIR_1.6.8_C3_NATIVE_BUILD_2026-12-01.md).

## Cloud continuation checkpoint — 2026-12-02

Continue on codex/folio-nooir-1.6.8-development. Use docs/cloud/FOLIO_NOOIR_1.6.8_CLOUD_BUILD.md for pinned setup and the CrossInk enhancement checklist as feature tracker. The branch workflow runs host regression, then Original-X4 C3 compilation. Local BIN/ELF pairs, historical 719/719 evidence, screenshots, SD-card fixtures, caches, and cleanup manifests remain preserved outside the source commit. Cloud and physical validation are pending. No flashing, stable merge, public release, or cross-workstream edits are part of this handoff.

## C3 continuation checkpoint — 2026-12-04

The accepted exact recovery checkpoint is `17e31968434b6135e1406d38ce4a31e037518a7d`, published on `codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02`. The continuation worktree has the pinned Python 3.12.10 / PlatformIO Core 6.1.19 toolchain and can reach GitHub through the authorized network path. The full host regression passed 890/890 after adding the shared six-position status-bar model/editor; the new Original-X4 C3 build, QEMU run, and repaired SDL2 run still require Actions confirmation. No physical test is claimed.

The six-position layout is shared application code for top/bottom left, center, and right slots. The fixed updater asset names are shared release policy: `firmware.bin` for X3/Original X4, plus `firmware-x4pro.bin`, `firmware-x4c.bin`, and `firmware-picco.bin` for their respective boards. S3 and Picco keep hardware-specific adapters. Manifest signature verification still needs an agreed verifier, public key, and rotation policy; continue offline feature work while that release contract is coordinated.

Continue all roadmap work instead of stopping at OTA or artifact preservation. Outstanding items include the OTA release highlights, paginated/offline release notes and one-time What's New view; Home/Spine/Bookish polish; dense-library performance; reader customization and broader Dark Mode; annotations and reading journal/statistics; CrossPoint-compatible Sync; nearby transfer/sync; trusted catalogs; bounded Plugin Hub; Metalio-inspired BLE/UI work; and measured C3 native-font feasibility. The six-position editor and preview are source- and Cloud-validated; physical pixel appearance remains for acceptance. Preserve prior evidence and do not flash, merge stable, publish a public release, or change firmware-write safeguards.

### Continuation validation — 2026-12-04

Current source checkpoint `b4b50b6b88ff3912038fca937a126c5110842bd9` is pushed to the existing continuation branch. Host CTest passed 903/903 and the Original X4 production C3 profile compiled with QEMU boot smoke passing in [run 47274367648](https://github.com/toshio2011/folio-nooir/actions/runs/47274367648). The final memory summary reports 69,268 / 327,680 bytes static RAM (21.1%) and 6,095,427 / 6,553,600 bytes application flash (93.0%). The BIN is 6,101,216 bytes, SHA-256 `f26bf5771f4a55ef6068df5e618bae41f1f7b25346bee6e6ff578457a3d59e19`; the ELF is 95,123,732 bytes, SHA-256 `ea89baed788a00030ddb162bdafc4861de7ecb6d00eb2f5838b2b049feac3956`. The native SDL2 X3/X4 run [47274367668](https://github.com/toshio2011/folio-nooir/actions/runs/47274367668) also passed its headless five-format assertions. These are Cloud build/emulator checks; no physical display or touch result is claimed.
