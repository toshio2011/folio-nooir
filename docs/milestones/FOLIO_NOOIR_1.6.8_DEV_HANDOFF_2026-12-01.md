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

## Resume addendum — 2026-12-02 11:38 MYT

The user resumed the workstream. The Dec 1 pause record above is historical; current status is ACTIVE. Existing source edits, the Nov 30 719/719 regression evidence, the Nov 30 BIN/ELF, and the Dec 1 calendar/journal candidate remain preserved.

### New since the pause

- Added page-only notes to the existing clipping records for EPUB, TXT, XTC/XTCH, and CBZ, with Web UI edit support. Focused checks passed: ClipFile 10/10, Web streaming contract 10/10, TXT drawer 2/2, XTC drawer 3/3. Binaries and logs: `artifacts/1.6.8-dev-page-annotations-20261202/host/`.
- Added a shared bounded auto-turn rate/deadline helper and enabled the existing per-book setting for TXT and CBZ. EPUB and XTC/XTCH use the same rate semantics; CBZ uses its serialized render/prefetch path and honors RTL. Host timing, wraparound, RTL-order, and TXT/XTC drawer checks passed 9/9. Log: `artifacts/1.6.8-dev-auto-turn-20261202/host/auto-turn-drawer-run.log`.
- Fixed CBZ entry to retain its selected per-book reading direction after loading progress instead of resetting it to LTR.
- The current source is still not firmware-compiled. A Dec 2 incremental attempt stopped before C++ compilation with `ModuleNotFoundError: No module named 'SCons.Tool.FortranCommon'`; details are in `docs/investigations/FOLIO_NOOIR_1.6.8_C3_NATIVE_BUILD_2026-12-01.md` and `.logs/firmware-page-annotations-candidate-20261202.log`.

### Evidence states

- **Implemented and host-tested:** page-only clipping annotations and shared auto-turn timing/rate behavior with TXT/XTC drawer-model coverage.
- **Implemented in source, activity integration not firmware-tested:** TXT/CBZ auto page turn and the CBZ per-book RTL direction correction.
- **Firmware-compiled:** the Dec 1 calendar/journal candidate only (`artifacts/1.6.8-dev-calendar-journal-validation-20261201`, 94.8% app flash). It predates the Dec 2 annotations and auto-turn changes.
- **Physically tested:** no Dec 2 source changes; user testing remains pending.
- **Blocked:** current-source firmware build until the D:-resident SCons package/module resolution is corrected. No new BIN/ELF exists in the page-annotations candidate directory.
- **Pending:** whole-UI Dark Mode, independent top/bottom status contents, trusted online resource catalog, CrossPoint sync/Nearby, SD plugins/Plugin Hub, status experiment review, and measured TTF/OTF C3 feasibility. The roadmap checklist is the status source of truth.

### Resume directly from here

1. Keep current dirty source and the SDK submodule untouched. Do not stage all changes or overwrite any candidate.
2. Diagnose the D:-resident `tool-scons` package mismatch in `D:\pio` without starting another build. The installed platform asks for 4.40801.0 while the last log also requested `~4.41101.0`.
3. Continue independent roadmap implementation while the tool issue is investigated.
4. After the SCons path is resolved, run one incremental C3 build in a separate dated candidate directory. Only mark firmware compiled after successful build, matched BIN/ELF, size report, and hashes.
5. The Dec 1 checkpoint's remote push was unconfirmed. Check the development branch/upstream before any retry; never force-push. Feature edits remain uncommitted and separate.


## Resume addendum — 2026-12-02 12:36 MYT

The workstream is ACTIVE. The earlier Dec 1 PAUSED record and Dec 2 11:38 build-blocker note are historical; current source is now firmware-compiled in a new candidate. Existing changes and artifacts remain preserved.

### Completed since the 11:38 addendum

- Added independent top/bottom Reader status content while retaining shared settings as backward-compatible defaults. Page count, progress percentage, progress strip, title, battery and clock can inherit, show or hide per edge. A bounded settings subactivity exposes these controls; clock configuration is hidden without RTC hardware. Renderer and lane-reservation paths apply the per-edge choice, including XTC overlays.
- Override resolver host smoke passed 11 compile-time checks; evidence is `artifacts/1.6.8-dev-edge-status-bars-20261202/host/status-bar-edge-override-smoke.log`. `git diff --check` passed with only existing line-ending notices.
- Built and preserved `artifacts/1.6.8-dev-edge-status-bars-candidate-20261202/`. BIN 6,066,000 B, SHA-256 `4ACE170D9608D28755AA7A30AC04108C5AE18429DFB5CC62596DFEF0C73681BA`. ELF 93,536,396 B, SHA-256 `48F50A1101DE55563E13A67C1F2060406845E1DC2832F6B6AEBABA3FB951E1`. App flash 92.3%; RAM 21.0%. Build log: `.logs/firmware-edge-status-bars-candidate-20261202.log`.
- Previous Dec 2 candidate and BIN remain unchanged; its BIN hash was reverified. Historical 719/719 host regression remains unchanged and predates both Dec 2 candidates.

### Evidence states

- **Implemented:** independent per-edge status visibility/content, annotations and notes via existing clipping storage, auto page turn, Reader drawers/presets, local resource-pack management, Text Darkness, Bookish and journal/statistics work already listed in the roadmap.
- **Host-tested:** per-edge resolver smoke 11/11 compile-time checks; earlier focused host checks remain as listed in the roadmap. The 719/719 suite is historical, not evidence for the Dec 2 candidates.
- **Firmware-compiled:** status-bar candidate above; compilation does not establish physical behavior.
- **Physically tested:** no current Dec 2 candidate. No flashing occurred.
- **Pending/blocked:** broader Dark Mode; trusted remote resource catalogs pending a compatible configured endpoint; CrossPoint sync/Nearby; SD plugins/Plugin Hub; annotation/highlight expansion; journal heatmaps; large-library runtime bounds; selective Status Bar experiment review; measured TTF/OTF feasibility under the current 92.3% C3 app-flash budget.

### Continue directly

1. Keep all edits on D: and preserve the dirty SDK submodule and prior candidates. Do not stage or clean the worktree wholesale.
2. Continue broader Dark Mode consistency and inspect CrossInk/CrossPoint sync contracts against Nooir's existing progress, stats and clipping storage. Implement bounded opt-in sync primitives with conflict checks and no BLE/input lifecycle changes.
3. Continue annotation/journal and memory work independently of the remote catalog endpoint. Measure large-library and cache memory on the C3 path.
4. Review the preserved Status Bar experiment without importing its unvalidated BLE/input changes. Investigate native font size/heap in a bounded isolated prototype; do not integrate FreeType until measured.
5. Use focused host checks. Do not rebuild until another meaningful source milestone or a concrete compile/runtime defect. The next firmware build must use a new dated directory and retain a matching BIN/ELF.
6. Do not flash, publish, push, merge stable, or touch other workstreams.


## Cloud handoff addendum — 2026-12-02

**Branch:** codex/folio-nooir-1.6.8-development
**Repository:** https://github.com/toshio2011/folio-nooir
**Workstream:** cloud-continuation preparation; other workstreams were not changed.

The implementation, tests, and roadmap are prepared on the authorized branch. Root AGENTS.md, cloud build guide, continuation plan, tracked ESP-IDF lock, and branch workflow define the handoff. This does not complete the remaining roadmap.

The workflow runs CMake/CTest before a clean Original-X4 C3 compile. Local candidate remains artifacts/1.6.8-dev-edge-status-bars-candidate-20261202/ (BIN 6,066,000 B, SHA-256 4ACE170D9608D28755AA7A30AC04108C5AE18429DFB5CC62596DFEF0C73681BA; ELF 93,536,396 B, SHA-256 48F50A1101DE55563E13A67C1F2060406845E1DC2832F6B6AEBABA3FB951E1). It reports 92.3% app flash, 21.0% RAM. Local firmware-compiled evidence only. Current full host regression and cloud C3 compile remain pending. The 719/719 result is from Nov 30 and is historical.

### Keep locally before future environment retirement

- Every candidate under artifacts/, especially matching Dec 2 edge-status BIN/ELF/manifest, separate Dec 2 annotation/auto-turn pair, Nov 30 journal pair, and all other dated checkpoints.
- All .logs/ including historical 719/719 and successful/failed build/environment logs, plus root build/ and .cache/.
- .pio-home-wsl/, .venv-native-pio312/, .venv-wsl/, .tmp/, D:-resident PlatformIO core/junction and historical stage root. Verify junction targets before future retirement.
- Generated sdkconfig.gh_release_nooir168_dev_x4 and sdkconfig.gh_release_nooir167_official_x4_20261120; local only.
- docs/milestones/FOLIO_NOOIR_1.6.8_SPINE_SCREENSHOTS_2026-11-27.md and assets under docs/milestones/assets/1.6.8-spine-comparison-2026-11-27/; local pending privacy review.
- Root fs_* SD cards, books/fonts/covers/metadata.
- D:\fatiha\storage-cleanup\STORAGE_CLEANUP_REPORT_2026-12-02.md plus phase-1-historical-compiler-intermediates-20261202.csv, phase-2-scons-relocatable-cache-objects-20261202.csv, phase-3-secondary-scons-object-caches-20261202.csv, and phase-4-retired-platformio-download-caches-20261202.csv; the emergency cleanup is concluded and records remain preserved.
- Active worktree/Git metadata, SDK checkout, other workstreams, dependencies, and simulator data.

The tracked patch is the portable form of SDK changes. Do not stage/change freeink-sdk or its gitlink. This handoff did not delete caches, worktrees, simulator data, or candidates.

### Resume sequence

1. Open the pushed branch in Codex Cloud; read AGENTS.md, cloud guide, this handoff, and checklist.
2. Check Actions for this revision: first full current-source cloud regression and clean C3 build.
3. Fix concrete failures in focused changes; preserve all BIN/ELF pairs.
4. If green, continue pending Reader, resource catalog, connectivity, extensibility, memory, Dark Mode, and annotation work. Keep the cloud artifact separate. No flashing or release.

Cleanup report and four CSV manifests remain in D:\fatiha\storage-cleanup\ and are not part of the firmware source commit.


### Cloud configure finding — 2026-12-02

GitHub Actions run 46830088071 stopped at CMake configuration because four host suites looked for ArduinoJson under a previously populated .pio/libdeps directory. No host test executable ran, and the firmware job correctly remained skipped. The host test project now FetchContents the firmware-matched ArduinoJson v7.4.2 tag at its root and shares that include path with the four suites. A new branch push will verify the fix; until then the current full cloud regression and C3 compile are pending. This failure did not alter or invalidate any preserved local candidate. Run: https://github.com/toshio2011/folio-nooir/actions/runs/46830088071


### Cloud build finding — 2026-12-02

Run 46830534578 configured successfully and compiled 118 of 261 host build steps before the web-stability test failed on missing generated I18nKeys.h. No CTest cases ran; the firmware job was skipped. Root CMake now invokes the repository translation generator into the build tree and shares that include directory with host targets. The next branch push will verify this clean-checkout path. Existing firmware candidates are unaffected. Run: https://github.com/toshio2011/folio-nooir/actions/runs/46830534578
