# Folio Nooir 1.6.8 CrossInk enhancement checklist

**Updated:** 2026-12-01 17:30 MYT — checkpointed; workstream PAUSED
**Branch:** `codex/folio-nooir-1.6.8-development`
**Worktree:** `D:\fatiha\side_worktrees\folio-nooir-1.6.8-development-20261126`
**Foundation:** Folio Nooir; adapt compatible CrossInk v2.0.0 and CrossPoint subsystems. No foundation migration.

This is the persistent implementation tracker for the CrossInk-inspired enhancements. The broader original-X4 feature plan remains in [Folio Nooir 1.6.8 roadmap](FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md). Keep all builds, tools, caches, temporary files and evidence on D:. The preserved 1.6.8-dev BIN/ELF and 719/719 host-regression candidate remain unchanged until a consolidated milestone is ready. No auto-flash, public release, stable merge, or S3-thread duplication.

## Status key

- **Source implemented** — code is present; this alone does not mean the feature is complete.
- **Host-tested** — focused or consolidated host checks passed; name the test and count.
- **Firmware-compiled** — a production target build completed; link its separate BIN/ELF candidate and measured size.
- **Physically tested** — tested on the stated device/build. A previous similar build does not count.
- **In progress / Pending** — remaining implementation work is stated in the item.
- **Blocked** — the precise external or environment dependency is stated; continue independent items.

Keep these evidence states separate. A feature may be source implemented and host-tested while firmware compilation and physical testing remain pending.

## Format-specific Reader coverage

| Format | Relevant settings surface | Current state |
|---|---|---|
| EPUB | Compact drawer over the rendered page: font family/size, line/margins, word/character spacing, darkness, hyphenation, Dark Mode, top/bottom bar visibility, presets | **Source implemented**; model host-tested; actual-page reflow/preview wired; production firmware compilation blocked on the D: dependency install below; physical drawer unverified. |
| TXT | Compact drawer over the rendered page: font family/size, line spacing/margins, word/character spacing, darkness, Dark Mode, top/bottom bar visibility, presets | **Source implemented**; format-specific model passed 2/2 in the combined 14/14 suite; TXT index cache v6 includes spacing and line spacing; firmware/physical behavior unverified. Hyphenation is intentionally unavailable for TXT. |
| XTC / XTCH | Raster page fit, orientation, reading direction, auto page turn, XTC status position, Dark Mode and presets | **Source implemented:** compact actual-page drawer with only raster-relevant controls. Selection repaints only the drawer; changed rendering settings redraw the current page. Auto page turn pauses while open and restarts with a fresh interval after close. XTC status position is saved in per-book snapshots and presets, with optional-key fallback for existing profiles. **Host-tested:** 3 drawer-model tests plus 3 snapshot tests passed; see `artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/reader-raster-host-test.log`. Firmware/physical behavior remain unverified. |
| CBZ | Image fit/view mode, zoom, reading direction, Dark Mode, top/bottom bar visibility, presets and image page controls | **Source implemented:** the existing page-preserving image options popup opens named presets and exposes independent top/bottom bar visibility. Fit mode, zoom, and reading direction use global Reader defaults and per-book/preset snapshots. Image-only controls remain separate from text typography. Firmware/physical behavior remain unverified. |

EPUB/TXT use the shared text drawer model; XTC/XTCH have a bounded raster-specific model. CBZ keeps its page-preserving image options popup and exposes presets there. Do not expose typography controls in raster/image readers.

## Priority 1 — Resource management

- [x] **Implemented:** English is the built-in locale and fallback; the generator emits English strings while retaining stable language identifiers.
- [x] **Implemented:** language cache/catalog core and stable per-language preference are integrated. Existing SD YAML language packs can be discovered, compiled into the cache, selected, explicitly refreshed, and removed. Removing the active source persists English first; English remains the built-in fallback.
- [ ] **Blocked · remote source compatibility:** remote language catalog/download/update remains disabled until a Nooir-compatible HTTPS asset host is configured. The pinned CrossInk live catalog advertises different source/keyset contracts than this Nooir build (`39d642…`/`29477e…` upstream vs Nooir-generated contracts), so it cannot be used as Nooir's trusted remote catalog. The separate manual SD YAML loader remains available and preserves English fallback for missing strings.
- [x] **Implemented:** bounded hyphenation pack store/cache and external pack lookup are integrated while preserving the ten existing embedded tries.
- [x] **Implemented:** Reader settings now opens a local hyphenation manager. It enumerates built-in tries and valid `.cphyph` SD packs, supports install, update, and removal, and restarts only after a changed pack so mapped-reader pointers stay valid.
- [ ] **Blocked · endpoint not configured:** remote hyphenation catalog/discovery and Wi-Fi installation use CrossInk's compile-time HTTPS endpoint contract, which is intentionally empty by default in both pinned source and this Nooir build. Do not hard-code an unqualified host or accept catalog-provided hosts.
- [x] **Implemented:** CrossInk asset catalog, companion index, language cache, file-publication and core pack parsers are present with MIT attribution.
- [ ] **Blocked until compatible source and endpoint are configured:** connect verified companion-source transactions and the asset installer to Nooir's Wi-Fi lifecycle and existing HTTPS transport without relaxing checks. CrossInk's pinned `AssetDownloadActivity.cpp` defaults both `ASSET_DOWNLOAD_BASE_URL` and redirect URL to empty; its service derives immutable asset URLs from compiled endpoint bases and validates SHA-256, source/keyset, size, and staged publication. Nooir already has the catalog/companion parsers, language cache and pack stores, but its current I18n source/keyset do not match CrossInk's live catalog. Reuse the service contracts and adapters; do not copy a large UI that cannot discover assets.
- [ ] **Pending firmware measurement:** current generator reports 321,121 B for all 31 locale tables and 63,985 B for English-only tables, a 257,136 B (about 251 KiB) source-level pre-link difference. Detailed outputs are in `artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/i18n-all-estimate.log` and `i18n-english-estimate.log`. This is not a measured firmware BIN or app-partition delta. Build matched C3 images after the D:-only toolchain path is available. All ten original embedded hyphenation tries were retained, so no hyphenation flash saving is claimed.

## Priority 2 — Reader experience

- [x] **Implemented:** SD font family discovery/loading, downloaded font families, family selection and discrete 12/14/16/18 pt size selection already exist. No additional font bitmaps are being added until flash/RAM measurements justify them.
- [x] **Implemented:** CrossInk-inspired word spacing for EPUB has nine bounded levels from tighter to wider. Line measurement, wrapping, justification, preview, global settings, per-book overrides and presets use the same value; section-cache format v42 prevents stale pagination. Existing reader profiles without the field default to Normal.
- [x] **Implemented:** character spacing uses eleven bounded half-pixel levels, from -2.5 px through +2.5 px. Matching renderer measurement and drawing cover EPUB/TXT wrapping, CJK no-space breaks, bidi visual order, small caps, SD advance tables, Arabic fallback, and combining/format-mark boundaries. The setting is global, included in per-book overrides and named presets, defaults to Normal for older profiles, and invalidates EPUB section v43 / TXT index v6 caches. **Production C3 build and physical behavior remain unverified.**
- [x] **Implemented:** word spacing now extends to TXT with the same glyph-aware bidi measurement/drawing path as character spacing. TXT page-index cache v6 stores word spacing and line spacing; the EPUB cache remains section v43.
- [x] **Implemented:** global defaults, per-book reader overrides and named presets already exist; Text Darkness is now included in settings and presets.
- [x] **Implemented:** word spacing is saved in the global settings, optional in older per-book profiles, included in named presets and part of the EPUB cache key.
- [x] **Source implemented / Host-tested:** EPUB and TXT Readers open a compact settings drawer over the actual page. Controls use global/per-book snapshots; both drawers link to named presets. Typography edits reflow the page in place; focus movement repaints only the bounded panel. TXT line spacing affects pagination and TXT index cache v6; word/character spacing share bidi-aware measurement and drawing. Touch and physical-button navigation are wired. TXT hyphenation is shown as unavailable. Drawer model passed 5/5 host tests; firmware/physical behavior remain unverified.
- [x] **Source implemented / Host-tested:** XTC/XTCH have a compact raster-only drawer with page fit, status position, auto-turn rate, orientation, reading direction, Dark Mode, presets and the existing full Reader menu. Auto-turn is paused while the overlay is open. Its model plus Reader snapshot suite passed 6/6; evidence is in `artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/reader-raster-host-test.log`.
- [x] **Source implemented:** CBZ's existing actual-page popup now opens named presets; view mode, zoom and direction persist through global settings, per-book overrides and presets. **Firmware and physical behavior remain unverified.**
- [x] **Source implemented:** global CBZ view, zoom and direction defaults are exposed in the Reader settings group. Per-book snapshots override them, named presets include them, and missing optional profile keys inherit current global values. Host equality coverage is included in the 6/6 Reader raster host suite; persistence serialization still needs firmware/target integration validation.
- [x] **Source implemented:** global defaults, per-book overrides, and named presets include independent top/bottom bar visibility and backward-compatible optional JSON fields. The EPUB/TXT/CBZ drawers expose the two visibility toggles; raster settings retain the existing position selector including Both. Persistence and target integration remain firmware-unverified.
- [x] **Implemented:** one configurable Reader status-bar specification and existing XTC status-bar mode are present.
- [x] **Source implemented:** top and bottom bars can be shown independently for EPUB/TXT/CBZ; XTC/XTCH offers Hide/Bottom/Top/Both. Content composition remains shared between edges, so separate per-edge fields (title, count, progress, battery, clock) are pending. Fixed a top-lane overlap when both the progress strip and text lane are enabled by placing the text below the strip. Firmware rendering and physical refresh are unverified.
- [x] **Implemented:** Reader Dark Mode already exists. CrossInk-style **Normal / Dark / Darker** Text Darkness was added for EPUB/TXT glyph rendering and the settings preview.
- [ ] **Pending:** assess broader UI Dark Mode and contrast/palette consistency without changing the existing Nooir visual identity.
- [x] **Source implemented / Host-tested (35/35) · physically unverified:** Bookish remains an optional decoration preference beside Original Spine. Deterministic planner coverage includes visible-glyph title bounds, fuller title fitting, paper-edge/binding reservations, bounded variation in book height/width, lean geometry, shelf placement, optional plants and bookends, and one/two/three-row geometry. The renderer uses fixed small point arrays and bounded line/polygon/rectangle primitives; there is no per-book rotated bitmap or large temporary buffer, and the existing partial-refresh path is retained. Evidence: artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/spine-shelf-host-test.log. The host tests validate planner geometry, not pixel appearance, device refresh behavior, Main/Lite integration, or on-device performance; those remain unverified on the consolidated firmware.
- [ ] **Pending:** consistent focus, spacing, popup, and touch/button behavior across Main, Lite, Spine, Bookish and Reader.

## Priority 3 — Connectivity

- [x] **Implemented:** existing KOReader-compatible progress sync client and Nooir Web UI/server are present.
- [ ] **Pending:** adapt CrossInk's CrossPoint-compatible Sync Server routes and persistence to Nooir's existing web server without breaking its file/library/review APIs or BLE lifecycle.
- [ ] **Pending:** sync reading progress, aggregate/per-book statistics, sessions and clippings/highlights/annotations with explicit opt-in, independent stats/clippings switches, atomic updates, deduplication and conflict resolution.
- [ ] **Pending:** Sync Book, Sync Folder and Sync Books with resumable/incremental transfers, safe canonical file paths, bounded buffers and clear overwrite behavior.
- [ ] **Pending:** Nearby discovery and explicit Send File / Receive File flows. CrossInk's `NearbyBookTransferActivity` is a source reference; integration must fit Nooir's existing network mode lifecycle and X3 C3 memory limits.
- [ ] **Pending:** Nearby Position Sync and Nearby Stats Sync with matching-book identity, version checks, conflict previews and no silent overwrite. CrossInk source references: `NearbyBookPositionSyncActivity` and `NearbyStatsSyncActivity`.
- [ ] **Pending:** separate statistics and clipping sync actions and progress UI, so either can run without the other; preserve current KOReader-compatible progress sync.

## Priority 4 — Extensibility

- [ ] **Pending:** adapt CrossInk's CrossPoint-compatible SD plugin package/runtime, `PluginBundle`, URL policy and reader event outbox behind a strict allowlisted capability boundary; disabled by default until resource budgets are measured.
- [ ] **Pending:** Plugin Hub catalog and install/update/removal using verified packages, staged publication and rollback.
- [ ] **Pending:** manual SD installation, enable/disable, update and removal with recovery-safe manifests.
- [ ] **Pending:** browser-side plugin interfaces through a separate authenticated plugin server and isolated web origin/policy; never expose untrusted plugin content to the existing Web UI session.
- [ ] **Pending:** declarative on-device catalogs and bounded, versioned supported reader events; unknown events and capabilities must fail closed.

## Earlier agreed requirements still in the roadmap

- [x] **Source implemented:** personal ratings/reviews/favorites and Featured Book / Book Details / Web UI editing; per-book ratings/reviews survive reading-progress reset. Preserve existing compatibility and include these in the consolidated candidate.
- [x] **Source implemented:** per-book reader profiles, named presets, global defaults, reading journal, aggregate/per-book reading statistics and favorites. Host-test and firmware/physical evidence are listed separately below.
- [ ] **Pending audit/completion:** highlights and annotations extending existing clippings across EPUB, XTC/XTCH and Web UI; retain existing clipping files and identity.
- [x] **Source implemented / Host-tested:** the existing bounded clipping and note manager is now reachable from EPUB, XTC/XTCH when records exist, Main/Recent library actions, and the Web UI for EPUB, XTC/XTCH, CBZ, TXT, and Markdown paths. Existing note edit/delete semantics and JSON files are reused. The focused web contract suite passed 9/9.
- [ ] **Pending:** creation of page-only annotations in raster/TXT formats, annotation-only records in the existing clipping JSON schema, and a format-aware in-reader edit flow. Text-selection highlights are still EPUB-only; do not mark cross-format annotation creation complete.
- [x] **Source implemented:** EPUB/XTC auto page turn and existing setting persistence. Verify cancel/pause behavior around menus, sleep, BLE and drawer overlays in production and on hardware.
- [ ] **Pending:** reading journal usability and date/time fallback validation; preserve sessions when the RTC is absent and avoid duplicate records.
- [x] **Source implemented · host and target validation pending:** library folder scanning yields in bounded groups of 24 entries, and the visible list stores indices into the single filename catalog rather than duplicate strings. Author/series sorting, tag/collection filters, and folder.bmp thumbnail discovery are wired to existing metadata and folder paths. A source audit found author/series sort resolves metadata and recent-book keys inside the sort comparator, repeating store lookups and path/key string construction. Do not accept its large-library performance until sort keys/lookups are bounded or pre-resolved and measured. Focused host coverage, cancellation/error paths, large-library fixture behavior, memory-peak measurement, and target navigation checks remain pending.
- [ ] **Pending decision gate:** native TTF/OTF feasibility for Original X4 C3. Current Nooir/CrossInk text pipeline consumes EPD bitmap fonts and SD-installed font packs; a FreeType/OpenType rasterizer would add code, glyph-cache RAM and file-cache pressure. Keep TTF/OTF out of C3 until a measured prototype demonstrates acceptable app-flash and peak-heap margins; S3 integration belongs to its separate workstream.
- [ ] **Pending:** assess the preserved Status Bar experiment separately. Reuse only validated rendering/configuration; do not bring its unvalidated BLE or input changes into the shared application.
- [ ] **Pending:** focused host/target validation of library tags, collections, author/series sort, incremental scan behavior and custom folder thumbnail lookup, plus large-library fixture and cache-bound measurements. Cross-format annotations, heatmaps/streaks, journal integrations and remaining clipping usability are still pending.

## Validation and release gates

- [x] **Implemented:** current candidate preserved at `artifacts/1.6.8-dev-roadmap-candidate-20261130-journal/`; BIN/ELF and 719/719 host-regression evidence are retained.
- [x] **Implemented:** focused resource-pack core checks and Text Darkness mapping/snapshot checks have passed on host.
- [x] **Implemented:** English-only translation generation succeeded after adding resource-manager, word-spacing and CBZ-default labels; `git diff --check` is clean apart from existing line-ending notices.
- [x] **Implemented and host-tested:** focused WSL/GTest word-spacing, character-spacing and Reader snapshot suite passed 10/10; source, cached compiler inputs, binary and temporary storage remained on D:.
- [x] **Implemented and host-tested:** bounded Reader drawer model passed 5/5 WSL/GTest checks for selection, visible-row scrolling, enum wrap, bounded range steps and safe TXT line-height scaling. Production firmware compile and physical drawer behavior remain unverified.
- [x] **Host-tested:** raster drawer model and Reader settings snapshot comparison passed 6/6 WSL/GTest checks. The binary and output log are on D:; this validates the pure selection/value model and snapshot comparisons, not the firmware UI task, JSON storage adapter, production flash size or display hardware.
- [x] **Host-tested:** EPUB/TXT/raster drawer and Reader snapshot models passed 14/14 direct GTest cases; log: `artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/reader-statusbar-host-test.log`. Web/clipping static contract suite passed 9/9; log: `artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/web-clippings-route-contract.log`.
- [x] **Host-tested:** status/progress geometry suite passed 4/4, including top text-lane clearance; log: artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/statusbar-geometry-host-test.log.
- [x] **Host-tested:** Bookish/Spine planner geometry suite passed 35/35 after rebuilding only the existing focused test target; log: artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/spine-shelf-host-test.log.
- [x] **Host-tested:** BookStateStore, metadata overrides, and reading journal host suite passed 14/14. Coverage includes personal ratings/reviews/favorites across reset and reread, UTF-8 review bounds, rollback/recovery, tag/collection persistence, and journal validation; log: artifacts/1.6.8-dev-reader-epub-txt-drawer-20261201/logs/book-state-journal-host-test.log.
- [ ] **Pending test harness repair:** the focused CMake configure now succeeds after fixing a missing `)` in `test/reader_word_spacing/CMakeLists.txt`, but CTest reports no discovered tests in that configured tree. Direct GTest binaries were run successfully; whole-suite CTest discovery remains unverified.
- [ ] **Blocked for this attempt · firmware compile not confirmed:** the WSL attempt stopped during slow 3.3.7 library extraction; the later D:-staged native attempt raised a cp1252 UnicodeEncodeError while printing a non-ASCII generated language label and then stopped showing progress. It was interrupted cleanly. No fresh BIN/ELF is present in the candidate directory. Full observations and exact next steps: docs/investigations/FOLIO_NOOIR_1.6.8_C3_NATIVE_BUILD_2026-12-01.md. Partial dependencies, logs and caches remain on D:.
- [ ] **Pending:** consolidated original-X4 C3 BIN/ELF candidate, flash/RAM report, hashes and validation evidence after Priorities 1–4 are ready for candidate evaluation.
- [ ] **Physically unverified:** all changes since the preserved candidate, including resource managers, Text Darkness, word and character spacing, the EPUB/TXT/XTC/XTCH Reader drawers, CBZ settings persistence and the consolidated image.

## Immediate implementation order

1. Resume the existing D:-staged native target build with UTF-8 process output, reuse installed dependencies, confirm visible progress, and keep the fresh candidate separate; do not overwrite the 719/719 BIN/ELF checkpoint.
2. Firmware-compile the EPUB/TXT/XTC/XTCH/CBZ Reader milestone with a measured D:-only staging path; validate the settings JSON adapter, C3 flash/RAM delta and target-specific UI sources.
3. Finish separate per-edge status-bar content controls, improve whole-UI Dark Mode consistency, then continue Bookish and clipping annotations/page-only notes across raster and text readers.
4. Implement CrossPoint sync/Nearby in bounded opt-in slices, then SD plugins/Hub, with focused tests and consolidated C3 builds at meaningful integration points.
5. Reuse CrossInk asset catalog/service contracts once a compatible trusted host and matching catalog are supplied; meanwhile continue local resource management and measure flash with a matched build.
6. Run consolidated regression tests and produce a fresh personal-testing BIN/ELF only after the integrated milestone compiles; keep physical testing pending until the user evaluates it.
