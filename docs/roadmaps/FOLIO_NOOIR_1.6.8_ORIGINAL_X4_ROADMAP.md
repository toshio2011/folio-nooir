# Folio Nooir 1.6.8 original X4 roadmap

**Updated:** 2026-11-27
**Target:** Original XTEINK X4 (ESP32-C3, 16 MB flash)
**Development branch:** `codex/folio-nooir-1.6.8-development`
**Worktree:** `D:\fatiha\side_worktrees\folio-nooir-1.6.8-development-20261126`

This is the ordered product and validation plan for the isolated 1.6.8 development branch. The current implementation record and source lineage are in the [1.6.8 continuation checkpoint](../milestones/FOLIO_NOOIR_1.6.8_DEV_CONTINUATION_2026-11-26.md). Keep the published 1.6.7 image, the X4 Pro/Classic S3 port, Web Emulator, Status Bar experiment, MihonNooir, and migration archives separate.

## Guardrails

- Reading stability, BLE admission policy, and existing memory thresholds take priority over decoration and background work. Preserve the adaptive disconnect-render-cleanup-reconnect cycle, worker-owned shutdown, command retention, event-scoped recovery, NimBLE pools, and BLE-OFF behavior.
- Preserve Main and Lite, all current shelf layouts, X3 source compatibility, cached geometry, selection stability, partial redraws, thumbnail memoization, and the existing render/navigation/focus geometry source.
- Use deterministic fixed-size geometry and bounded scratch storage. Do not add repeated SD reads, metadata parsing, thumbnail decoding, large heap buffers, or full-screen redraws to selection/navigation paths.
- Personal ratings/reviews/favorites stay separate from imported EPUB/Calibre metadata and reading progress. Keep reset, rename, move, reread, cache-clear, migration, and atomic-save semantics explicit.
- Report host, emulator, and physical evidence separately. Missing hardware measurements remain open; simulator results cannot establish device timings, heap shape, stack use, refresh quality, watchdog behavior, or BLE stability.
- No public release, tag, merge, push, or physical flash is authorized by this roadmap.

## Phases and gates

### 0. Preserve the 1.6.7 comparison point

Keep the exact official 1.6.7 original-X4 source and firmware artifact preserved. Record source identity, build profile, BIN/ELF identity, compiler report, C++ and Python contracts, and upstream SDK patch provenance. Retain existing 1.6.7 hardware and BLE audit results as historical evidence only.

Capture the same simulator fixtures before and after each visual change: Main one-row, Lite one-row, Lite two-row, and Lite three-row. When available, measure cold/warm Home load, shelf navigation and selection, Reader exit, partial redraw/refresh behavior, thumbnail load, dense 400+ book Library navigation, free heap/largest block, stack, and BLE/Reader regression behavior. Label each measurement host, emulator, or physical and state the method.

### 1. Spine visual improvements (active)

Build on `SpineShelfPlanner`, the shared spine renderer, and current Main/Lite layouts. Explore page-edge texture, binding/border detail, restrained shelf depth and shadows, title readability, deterministic width/height variation, and mixed spine/cover faces while retaining current plants and appearance settings. Reuse planned/cached geometry and existing drawing primitives. Do not add a theme or replacement Home system.

Current increment: fixed-size, deterministic page-edge detail in the existing full-spine redraw. It adds bounded marks to the existing face, preserves cover rendering and navigation geometry, and bumps the saved-face version so cached pixels refresh. Acceptance requires simulator before/after captures for all four supported layout cases, a review of dense shelf/focus behavior, unchanged host contracts, final firmware compilation, and physical refresh/performance follow-up before any device claim.

### 2. Personal book ratings, reviews, and favorites

Reuse the existing personal 0–5 rating and picker. Audit and then enhance rating presentation on Featured Book and Book Details. Define a bounded, lazily loaded personal-review store and book favorites; support editing on-device and through Web UI, with short Home previews only if the load and memory bounds are measured. Keep sleep-image favorites distinct. Specify stable identity across rename/move, migration, import/export, cache clearing, and progress reset before implementation. Never load every full review into RAM at startup.

### 3. Library organization

Preserve existing directory filename sorting, filename search, reading-status filters, and recency shelves. Evaluate user sorting, rating/favorite filters, and metadata filters against current code first. Use bounded/paged list operations; do not add repeated full-card metadata, SD, or thumbnail scans to navigation.

### 4. Reader settings and presets

Investigate per-book reader settings, named presets, and Novel/light novel/manga/custom profiles. Define global defaults, per-book override precedence, identity after rename/move, backwards-compatible persistence, and import/export before coding. Changes must invalidate only affected pagination caches. Keep CBZ direction session-scoped until its per-book contract is designed.

### 5. Upstream feature evaluation and font feasibility

For INX Pro, compare pre-generated EPUB thumbnails, book-state storage, indexing, metadata caching, lazy loading, favorites/tags, custom folder thumbnails, annotations/highlights, auto page turn, and heatmaps/widgets with Nooir's current behavior. Adopt only ideas that improve user value without repeated scans or C3 RAM pressure; benchmark architectural changes first. Keep native TTF/OTF rasterization as a separate flash/RAM/script-coverage feasibility study.

Reference snapshot: INX Pro commit `c5a6c7b75e9c6fbd8ce9741e6accd519ab6032e0`. Do not copy its per-book byte-per-pixel rotated buffer or its larger cache design into the original-X4 C3 implementation. Preserve license notices and attribution if any upstream code is ever adopted.

### 6. Release-candidate evidence (future gate)

Run C++ and Python contracts, exact original-X4 PlatformIO build, artifact/header checks, and regression review for EPUB CSS/images/RTL, EPUB/XTC/XTCH/CBZ, dictionaries, bookmarks/clippings, stats/achievements, sleep screens, Web UI, BLE/IINE, SPI-array and byte fallback, and X3 source paths. Physically measure the exact candidate for cold/warm Home, all layouts, dense Library, thumbnail loading, reader/page/exit paths, refresh behavior, free heap/largest block, stack, BLE lifecycle, and long-session stability. Keep the no-device watchdog and partial NimBLE initialization rollback open until explicitly resolved. Do not release or flash without separate authorization.

## Current 2026-11-27 checkpoint

The 1.6.7 baseline build and post-change host suite are documented in the linked continuation checkpoint. The initial fixed-size Spine detail is implemented. The X4 simulator build and captures and the final 1.6.8-dev C3 build are still in progress; update this section and the handoff only when verified results exist.
