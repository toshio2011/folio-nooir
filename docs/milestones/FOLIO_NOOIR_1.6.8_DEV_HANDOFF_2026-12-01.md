# Folio Nooir 1.6.8 — end-of-day handoff

**Checkpoint date:** 2026-12-01
**Checkpoint time:** 2026-12-01 17:30 MYT (Asia/Kuala_Lumpur), completed
**Workstream status:** PAUSED — ready to resume
**Branch:** codex/folio-nooir-1.6.8-development
**Worktree:** D:\fatiha\side_worktrees\folio-nooir-1.6.8-development-20261126

## Current state and safety

The current D:-resident source changes, prior checkpoints, host evidence, build caches, tools, dependencies, and simulator data are preserved. No physical flash, public release, stable merge, or cross-workstream edit was performed.

The new Original-X4 firmware attempt was stopped cleanly after PlatformIO's Windows output callback raised UnicodeEncodeError and the build stopped making observable progress. No fresh BIN/ELF was produced. No PlatformIO, SCons, simulator, or QEMU process was left running at the checkpoint.

The parent worktree contains a large, unfinished feature integration with modified source, new source/tests, generated local files, and D:-resident build caches. Feature source and tests remain uncommitted pending target compilation and integration review; only roadmap/handoff/investigation documentation is staged for a separate checkpoint commit. The FreeInk SDK submodule is dirty in four files under SDCardManager and BleKeyboardHost; those changes were not edited or staged in this checkpoint. Do not clean, reset, or stage that submodule as part of the Nooir app checkpoint. The untracked sdkconfig.gh_release_nooir167_official_x4_20261120 and local Python/PlatformIO caches must not be staged.

D: had about 8.9 GB free when checked. All new candidate logs, venvs, PlatformIO packages, compiler tools, temporary storage, and staging directories are on D:. The preinstalled Python 3.12 runtime itself is outside the worktree; its project virtual environment and packages are on D:.

## Feature status

### Implemented in source

- Personal ratings, reviews, favorites, Featured Book preview, Book Details, Web UI editing, and progress-reset preservation.
- Global reader defaults, per-book reader overrides, named presets, and format-specific compact drawers for EPUB, TXT, XTC/XTCH, and CBZ.
- Text Darkness, existing font-family/size selection, word and character spacing, actual-page preview/reflow, and independent Reader top/bottom visibility controls.
- Local SD language and hyphenation pack discovery/selection/installation/removal with built-in English fallback. Online catalogs/downloads remain disabled pending a trusted compatible endpoint and matching catalog contract.
- Bookish as an optional spine-decoration style beside Original Spine; bounded planner geometry includes title glyph-centering, paper/binding reservations, size variation, lean, plants/bookends, and shelf details.
- Library source includes tag/collection filters, author/series sorting, bounded incremental directory scanning, index-backed visible entries, and conventional folder.bmp thumbnail lookup.
- Existing clipping/note manager route discovery expanded to EPUB, XTC/XTCH, CBZ, TXT, and Markdown. This exposes existing clipping records and edit flows; it does not implement page-only annotation creation for every format.
- Existing EPUB/XTC auto page turn and reading journal/statistics source remain in the worktree.

These are source states only unless a host result is listed below. Do not infer current firmware integration from the prior candidate.

### Host-tested

- Preserved 2026-11-30 full host regression: 719/719 passed. Log: .logs/ctest-1.6.8-dev-candidate-719-20261130.log.
- Reader drawer and snapshot model suites passed 14/14. Log: artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/reader-statusbar-host-test.log.
- Raster drawer and Reader snapshot suite passed 6/6. Log: artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/reader-raster-host-test.log.
- Web/clipping route contract suite passed 9/9. Log: artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/web-clippings-route-contract.log.
- Status progress and top text-lane geometry suite passed 4/4. Log: artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/statusbar-geometry-host-test.log.
- Updated Bookish/Spine planner target rebuilt and passed 35/35. Log: artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/spine-shelf-host-test.log.
- Updated BookStateStore, BookMetadataOverrides, and ReadingJournalStore target rebuilt and passed 14/14, covering reset/reread preservation, UTF-8 review bounds, rollback/recovery, tags/collections, and journal validation. Log: artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/book-state-journal-host-test.log.
- Earlier focused spacing/snapshot tests passed 10/10 and bounded Reader drawer model passed 5/5; see the persistent CrossInk enhancement checklist.
- git diff --check passed, with existing CRLF notices only.

These host checks do not validate firmware display behavior, C3 memory, device refresh, BLE lifecycle, or physical compatibility.

### Firmware-compiled

The preserved 2026-11-30 candidate is a matching BIN/ELF pair at artifacts/1.6.8-dev-roadmap-candidate-20261130-journal:
- firmware.bin: 6,217,328 bytes; SHA-256 53160277854A27F1F5C8F5BD0E013E88741B4FE1F120582BDDE945D1735BC555
- firmware.elf: 90,816,932 bytes; SHA-256 51113FE08363F7E40FD9810B78FF3DCD567101C081C7D5007E39E980FC058696

That candidate predates the current local source integration and must not be described as compiling the current worktree. Preserve it unchanged. A separate earlier roadmap-b2 build also remains at build/firmware-1.6.8-roadmap-b2/gh_release_nooir168_dev_x4.

### Physically tested

The user physically evaluated an earlier Bookish candidate and requested stronger visual refinement. The latest Bookish planner changes, all Reader drawers, resource changes, library changes, and the consolidated current source have not been physically tested. No physical test was performed in this checkpoint.

### Pending or blocked

- Fresh Original-X4 C3 firmware build, current app flash measurement against the prior approximately 94.7% observation, RAM report, matching BIN/ELF hashes, and target/profile checks.
- Final visible Bookish appearance/performance on the X4; maintain Original Spine unchanged as the alternative. The source-level lightweight rendering audit is at docs/investigations/FOLIO_NOOIR_1.6.8_BOOKISH_RENDER_AUDIT_2026-12-01.md.
- Focused tests and large-library/performance/memory validation for the new library scan, filters, sorting, and folder thumbnail paths. The author/series comparator currently resolves metadata/recent keys repeatedly and constructs strings per comparison; see docs/investigations/FOLIO_NOOIR_1.6.8_LIBRARY_SORT_PERFORMANCE_2026-12-01.md and optimize before claiming large-library performance.
- Cross-format annotation creation and editing; date/time fallback and duplicate-session checks for the reading journal.
- Independent status-bar content composition, broader UI Dark Mode consistency, and remaining Main/Lite/Reader UI polish.
- Online language/hyphenation catalog download/update: no trusted configured endpoint and the pinned CrossInk catalog's contract does not match Nooir's generated keysets.
- CrossPoint-compatible sync routes, independent progress/statistics/clipping sync, incremental transfer/conflict resolution, Nearby file/position/stats sync.
- SD plugins, Plugin Hub, authenticated browser-side plugin surface, and bounded reader events.
- Native TTF/OTF feasibility under C3 flash/heap limits.
- CTest discovery: focused CMake configuration succeeds, but one configured tree reported no discovered tests; direct focused binaries were used.
- The new firmware attempt is inconclusive. The native Python 3.12 PlatformIO process raised a cp1252 UnicodeEncodeError while printing a non-ASCII generated language label; visible build progress stopped. It was interrupted cleanly. The earlier WSL attempt stalled during 3.3.7 library extraction. Full details: docs/investigations/FOLIO_NOOIR_1.6.8_C3_NATIVE_BUILD_2026-12-01.md.

## Tomorrow: exact continuation

1. Reopen this worktree on D: and keep the current branch and dirty source intact. Inspect parent and submodule status before staging anything. Do not run clean/reset or touch other workstreams.
2. Reuse the existing D:-resident virtual environment at D:\fatiha\side_worktrees\folio-nooir-1.6.8-development-20261126\.venv-native-pio312 and installed PlatformIO packages. Do not reinstall dependencies.
3. Set PYTHONUTF8=1 and PYTHONIOENCODING=utf-8 for the single incremental target attempt. Keep these D:-only paths: PLATFORMIO_CORE_DIR=D:\pio; PLATFORMIO_WORKSPACE_DIR=D:\fatiha\pio168_nooir_20261201\workspace; PLATFORMIO_BUILD_DIR=D:\fatiha\pio168_nooir_20261201\build; PLATFORMIO_BUILD_CACHE_DIR=D:\fatiha\pio168_nooir_20261201\build-cache; PLATFORMIO_LIBDEPS_DIR=D:\fatiha\pio168_nooir_20261201\workspace\libdeps; TEMP and TMP=D:\fatiha\pio168_nooir_20261201\temp. Use the separate candidate artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201 and retain each attempt log there. The profile command is .venv-native-pio312\Scripts\platformio.exe run -e gh_release_nooir168_dev_x4 -j 2.
4. Watch the D:-resident build output for real progress. If the same output error or stall occurs, stop cleanly and preserve the log. Do not repeatedly restart SCons.
5. If compilation succeeds, verify target/profile/header, BIN/ELF pairing and hashes, flash/RAM usage, and compare to the preserved candidate before calling the current source firmware-compiled. Keep the old BIN/ELF and 719/719 evidence unchanged.
6. Resume pending feature work in order: complete Reader/status/Dark Mode and Bookish integration checks; first pre-resolve or index library sort keys and test the large-library scan/sort path, then complete remaining library memory checks; complete annotation/journal gaps; continue resource catalogs only after trusted endpoint compatibility is resolved; then implement CrossPoint sync/Nearby and plugins in bounded opt-in slices.
7. Keep TTF/OTF as a measured C3 feasibility decision. Run physical tests only when the user chooses to test the exact new personal candidate; never auto-flash, publish, or merge stable.

## Checkpoint actions

Completed at 17:30 MYT: preserved all current source changes, the prior firmware candidate and host evidence; verified no build or simulator process was active; refreshed the checklist and handoff; and committed only the six reviewed documentation files as a local docs-only checkpoint. A non-force push to origin/codex/folio-nooir-1.6.8-development was attempted, but the remote operation produced no response for about 90 seconds and was interrupted; remote publication is unconfirmed and must be retried tomorrow after checking connectivity. Do not force-push. Feature source, dirty SDK submodule, artifacts, logs, caches, and simulator data remain preserved separately and uncommitted. No build, test, flash, release, or stable merge was started.
