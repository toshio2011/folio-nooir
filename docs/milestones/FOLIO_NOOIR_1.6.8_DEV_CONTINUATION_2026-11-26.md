# Folio Nooir 1.6.8 — original X4 development continuation

**Checkpoint:** 2026-11-27
**Target:** Original XTEINK X4, ESP32-C3, 16 MB flash
**Branch:** `codex/folio-nooir-1.6.8-development`
**Worktree:** `D:\fatiha\side_worktrees\folio-nooir-1.6.8-development-20261126`
**State:** Development only. No release, tag, merge, push, or device flash.

## Source boundary and preserved work

The new worktree starts from the 1.6.7 integrated source plus its latest documentation checkpoint, commit `f39bbd75568c74223217114825cad97c691047a5`. It is isolated from the published 1.6.7 tag and from the separate X4 Pro/Classic S3, Web Emulator, Status Bar, and MihonNooir workstreams. The 1.6.7 artifacts, physical notes, SDK patch, and cumulative audit remain historical evidence and are not relabeled as 1.6.8 results.

All source, PlatformIO environments, dependency stores, builds, caches, temporary files, and logs for this work are on D:. The Windows PlatformIO core is `D:\pio_nooir168`; project-local build/test data is inside this worktree. The build-directory override is documented by [PlatformIO environment variables](https://docs.platformio.org/en/stable/envvars.html).

## Baseline checkpoint
- Native CMake/GoogleTest baseline: **705/705 passed**. After the Spine change, the final full host suite is **706/706 passed**; the planner-specific suite is 30/30. Log: `.logs/ctest-1.6.8-dev-final.log`.
- Python contracts: **57 of 59 files passed**, with 296 cases counted. The two import failures are `test/ble_memory_policy/test_sd_diagnostic_timer_contract.py` and `test/settings_persistence/test_sd_spi_diagnostics_contract.py`; both import the absent `lib/hal/NooirSdSpiDiagnostics.h`. The 1.6.7 source and this development branch both lack that header, so the failures remain recorded as unresolved. Log: `.logs/python-contracts-1.6.8-dev-final.log`.
- Two stale host contracts were aligned with current source behavior: the BLE runtime-floor helper now tests its current eight gates, and the Home snapshot contract checks the current `bookProgress()` fields.
- The 1.6.7 original-X4 PlatformIO compile succeeded with `gh_release_nooir167_official_x4_20261120` in 13:09.723. It emitted 356 compiler object commands, zero errors, and zero `CROSSPOINT_VERSION` redefinition warnings. Preserved artifact: `artifacts/baseline-1.6.7-x4/firmware.bin`, 6,158,688 bytes, SHA-256 `467bc67fba50be31c485387d1685f7a6dc2e08bad493925e2ce1730a2d12a6e0`.
- Version config: `crosspoint.version` and the new `gh_release_nooir168_dev_x4` profile use `1.6.8-dev`; the retained official profile still resolves to one `CROSSPOINT_VERSION="1.6.7"` and descriptor `1.6.7+f39bbd75`. The dev profile resolves to one `CROSSPOINT_VERSION="1.6.8-dev"` and descriptor `1.6.8-dev+f39bbd75`. Two focused version contracts pass.
- Four temporary SD fixtures are seeded for Main one-row and Lite one-, two-, and three-row Spine captures. The pinned simulator host layer is being brought up to date for the current storage, HTTP, Wi-Fi, TCP, and serial interfaces; before/after screenshots are pending.
These checks are build and host evidence only. The 1.6.7 physical gaps remain: the single-session 20-turn EPUB target, backward turns, XTCH, BLE-OFF responsiveness, demanding EPUBs, sleep/wake, long-duration stability, and exact-image X4 acceptance. The no-device Interrupt-WDT and partial NimBLE initialization rollback remain unresolved. Keep the existing memory thresholds and pools unchanged.

## Existing Spine shelf to preserve

The current Spine shelf is implemented by `SpineShelfPlanner` and `RecentBooksActivity`. It already provides fixed-slot one-, two-, and three-row layouts, stable per-book styling and tones, three appearance modes, deterministic plants, page/focus geometry, recent-thumbnail caching and memoized misses, progress marks, RTL-safe labels, shelf furniture, and page-aware cached rendering. Main and Lite have different supported layouts; Lite also supports three rows. Three-row capacities and stack use are especially sensitive.

The first 1.6.8 implementation adds a restrained page-edge detail inside the existing full spine redraw. `PageEdgeGeometry` uses fixed storage, the planner’s stable hash, the existing Subtle/Balanced/Expressive setting, and at most four line marks in the right edge band. It requires at least a 28-pixel-wide, 60-pixel-tall face and remains inside the existing slot. The shared draw path covers Main and Lite without changing packing, navigation, hit geometry, thumbnail/cache reads, memory thresholds, BLE policy, or cover-face rendering. `FOLIO_HOME_DYNAMIC_SPINE_VERSION` advances from 12 to 13 to refresh saved faces. The C++ contract checks determinism, bounds, size guards, and all three style levels. Simulator screenshot and device refresh timing remain validation gates.

## Existing book data and requested features

`BookStateStore` already persists a user rating from 0 to 5 alongside reading status, progress, dates, and reading totals in `/.crosspoint/book-states.json`. The Synopsis and Reading Stats screens open the existing rating picker. `BookStateStore::reset()` deliberately preserves the personal rating when reading progress is reset; this behavior is covered by `BookStateStore.ResetClearsReadingStateButKeepsRating` and must remain intact.

The metadata override store at `/.crosspoint/book-metadata.json` contains explicit title, author, and synopsis edits. There is no personal written review field or book-favorite store today. The existing favorite sleep-image path is a separate sleep-screen feature. The Library already sorts the current directory by filename, filters books by reading status, and supports filename search in the current folder or recursively. Recent/Finished shelves remain ordered by reading recency; a user-selected sort and metadata-aware genre/favorite filters are not present. Settings profiles are global profiles, not per-book reader settings. CBZ reading direction is explicitly session-scoped until a per-book format is defined.

Add personal review text and book favorites only after defining their persistence, path identity, size bounds, lazy-load behavior, export format, and migration. Keep those fields separate from reading progress resets, imported book metadata, existing ratings, and sleep-image favorites. Extend the existing 0–5 rating rather than creating a second rating value. Reuse current Library behavior where it already meets the need, then add metadata-aware sort/filter work with bounded paging.

## INX Pro source review

The comparison baseline is exact commit `c5a6c7b75e9c6fbd8ce9741e6accd519ab6032e0` of [INX Pro](https://github.com/obijuankenobiii/inx-pro/tree/c5a6c7b75e9c6fbd8ce9741e6accd519ab6032e0), not the moving branch head. Its vertical bookshelf provides useful composition and shelf-detail ideas. The implementation also uses a per-book rotated pixel buffer and a larger image/display cache (including a 512 KiB cache budget and 16 KiB I/O buffer), which do not fit this original-X4 C3 memory budget. No INX source code or dynamic buffer/cache design is being copied. The current Nooir Spine planner, thumbnail source cache, and bounded miss memo remain authoritative.

## Ordered 1.6.8 roadmap

1. **Baseline and Spine finish:** the 1.6.7 C3 baseline is built and recorded; the development version and bounded page-edge detail are in place. Finish the simulator captures and final 1.6.8-dev C3 build.
2. **Personal reading notes and favorites:** design bounded review storage and book-favorite behavior, preserve the current rating, and ensure progress-reset and migration contracts.
3. **Library organization:** evaluate metadata-aware favorites, genre/status filters, and user sorting against the existing filename search/status filter and current recency order. Keep list operations paged and avoid eager cover or metadata scans.
4. **Per-book reader options and presets:** define supported override fields, precedence, identity after file moves, persistence/migration, and import/export before implementing. CBZ remains session-only until this contract exists.
5. **Font capability review:** evaluate custom/native font support separately with measured flash/RAM cost and script coverage. Do not bundle a font framework into the first Spine change.

## Acceptance gates

- Host planner tests and the full C++ suite; Python contracts, including the two known missing-header failures; original-X4 release-profile build with BIN/ELF hashes, chip/header validation, flash/RAM report, and exact source commit.
- Simulator screenshots and timing for Main one-row and Lite one-, two-, and three-row Spine. Also compare dense 3-row navigation, focus selection, cover modes, missing thumbnails, and mixed long titles.
- Original-X4 hardware validation on the exact dev candidate after the owner chooses to flash it. Recheck baseline EPUB/XTC/XTCH/BLE/OFF and Main/Lite behavior; no conclusion from simulator replaces device refresh, heap, watchdog, or BLE evidence.
- Keep the four BLE memory thresholds, NimBLE pools, lifecycle teardown, EPUB CSS/images/RTL, XTC/XTCH/CBZ, bookmarks/clippings/dictionaries, statistics, sleep, web/transfer, BLE/IINE, SPI-array plus byte fallback, and X3 source paths protected.
