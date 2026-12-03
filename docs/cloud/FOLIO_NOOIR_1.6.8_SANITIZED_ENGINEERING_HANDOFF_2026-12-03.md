# Folio Nooir 1.6.8 — sanitized engineering handoff

**Prepared:** 2026-12-03

**Workstream:** shared Folio Nooir application, Original X4 / X3 ESP32-C3

**Continuation branch:** `codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02`

**Verified starting source:** `45a9f2cb44059e44e075a058a75ed2241d22b3bc`

**Published cloud checkpoint before this handoff:** `4e76082cbdbca26632fbb0d2fa1902c85a220633`

This handoff is the safe continuation entry point for a fresh Codex Cloud session. It summarizes the technical state of the 1.6.8 workstream, preserves the evidence boundaries, and links only to repository-relative paths. It does not replace or rewrite `HANDOFF.md`, the earlier local handoff, or the unpublished roadmap edits. Private paths, personal information, credentials, private reference images, and personal simulator content are intentionally absent.

## Immediate recovery steps

1. Check out this continuation branch, including recursive submodules. Confirm the current branch head and do not update `codex/folio-nooir-1.6.8-development`.
2. Read `AGENTS.md`, `.skills/SKILL.md`, this handoff, `docs/cloud/FOLIO_NOOIR_1.6.8_CLOUD_BUILD.md`, and `docs/cloud/FOLIO_NOOIR_1.6.8_REUSABLE_ENVIRONMENT_SPEC_2026-12-03.md`.
3. Read `docs/contributing/architecture.md`, `docs/file-formats.md`, `docs/activity-manager.md`, the source-safe records under `docs/investigations/`, and the current roadmap status below. Do not treat the older unsanitized `HANDOFF.md` or local roadmap copies as publication sources.
4. Check GitHub Actions for the current continuation head. Keep native SDL2 host simulation, C3 QEMU firmware execution, C3 compilation, host regression, and physical-device validation as distinct evidence classes.
5. Use the exact Cloud environment configuration and setup instructions in the reusable environment spec. If it is not yet published, complete that through the Cloud Environments settings UI and verify it in a newly provisioned task.
6. Make a focused source change only after checking whether the work already exists in this 1.6.8 tree. Preserve all candidate files and tests. Keep reviewed GitHub checkpoints on this branch.

## Architecture and decisions

- `src/main.cpp` owns boot, input, activity execution, power/sleep behavior, and runtime coordination. Screen flows are `Activity` implementations under `src/activities/`; nested flows use `ActivityWithSubactivity`.
- `SETTINGS` (`src/CrossPointSettings.h`) stores preferences. `APP_STATE` (`src/CrossPointState.h`) stores current book, resume, and sleep/session context. Book state, metadata overrides, favorites/reviews, reader profiles, journal, progress, and clippings have separate persistence responsibilities.
- `lib/hal/` wraps the pinned FreeInk SDK. `lib/Epub/`, `lib/Txt/`, `lib/Xtc/`, and format-specific reader activities provide format parsing, layout, caching, and page rendering. Reader dispatch supports EPUB, TXT/Markdown, XTC, XTCH, and CBZ where the application path supports them.
- `GfxRenderer` and the HAL own display drawing/refresh. Preserve partial redraws, deterministic bounded geometry, serialized page rendering and image prefetch, SD-first caches, and low-memory behavior. The C3 has constrained RAM and no PSRAM in the Original X4 profile.
- Existing activity/BLE ownership transitions are deliberately conservative: BLE cleanup is worker-owned and event-scoped; preserve adaptive disconnect/render/cleanup/reconnect behavior, command retention, NimBLE pools, memory thresholds, and BLE-OFF responsiveness. Do not import experimental input/BLE lifecycle changes as part of UI work.
- Nooir is the application foundation. Reuse compatible CrossInk v2.0.0 and CrossPoint services/contracts while preserving Nooir storage, web APIs, settings, reader behavior, Main/Lite layouts, and unique features. Do not migrate the product foundation to CrossInk.
- C3 / 1.6.8 owns shared app behavior. X4 Pro/Classic S3 owns model-specific hardware integrations. Coordinate data models and interfaces with that workstream, but do not edit or merge it here. The eventual product goal is one shared Folio Nooir application foundation with per-model capability selection and firmware packages sharing a release version.

## Source checkpoint and completed build fixes

Key commits in the published source lineage:

| Commit | Change |
| --- | --- |
| `bc445d4` | Preserve the existing Sync Stats setting and remove the nonexistent `CrossPointSettings::shouldTrackReadingStats()` dependency; add a focused regression check. |
| `2fc354a5` | Replace the unavailable firmware `uzlib_crc32` dependency with the shared streaming CRC32 implementation and correct CMake source wiring. |
| `06c1cfe6` | Remove obsolete `uzlib.h` test dependency and clean up dependency references. |
| `45a9f2cb44059e44e075a058a75ed2241d22b3bc` | Make repeat firmware-copy callbacks idempotent only when the existing output bytes match; preserve the no-overwrite safeguard. This is the source tested by the successful 2026-12-02 cloud run. |
| `4e76082cbdbca26632fbb0d2fa1902c85a220633` | Create the isolated cloud continuation branch, fix final memory-summary selection, add pinned cloud setup guidance, and add the initial Linux SDL2 workflow. |
| `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5` | Decouple settings persistence from device-specific control visibility; add touch/tilt policy and regression coverage. Exact source commit for S3 integration. |

Other clean-build corrections in the `45a9f2cb` source include host tests retrieving pinned ArduinoJson independently of PlatformIO libraries; generated English i18n headers being produced during host CMake configuration; production storage using `HalFile`; and removal of masking host-test aliases. The successful run is evidence for the integrated source at `45a9f2cb`, not for later changes unless a later workflow says so.

### Shared settings persistence correction for S3

The shared correction is `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5`, parent `4e76082cbdbca26632fbb0d2fa1902c85a220633`. It adds `getPersistedSettingsList()` over the static model catalog and moves hardware visibility checks into `SettingsControlAvailability`. `CrossPointSettings::toJson()` and `fromJsonForProfile()` now read the model catalog regardless of touch or IMU capability. The `touchReaderControls`, `frontButtonFollowOrientation`, `fadingFix`, and `tiltPageTurn` model fields remain persisted on every model; device UI and web GET/POST continue to show or accept only controls supported by that device. The special sleep-screen mode mapping, legacy migration, validator, atomic replacement and backup recovery remain in place.

The audit found four capability-filtered controls in the shared settings catalog: touch-reader controls, front-button orientation follow, sunlight fading fix, and tilt page turn. The tilt descriptor is now unconditional in the model catalog and filtered by IMU capability only for UI/web access. No other hardware-conditional settings-list serializer exclusions were found. The web API also rejects POSTs for unsupported controls.

The full task Cloud host regression passed **866/866** against this source worktree using the clean CMake/Ninja build. Added coverage checks current and legacy documents across touch/non-touch shapes, rejects missing `fadingFix`, confirms malformed documents remain incompatible rather than recoverable corruption, tests capability policy for X3/X4-style devices, and carries hidden fields through restart and existing interrupted-write/backup-recovery paths. The exact-source GitHub Actions host run and C3 firmware compile were still pending when this handoff was prepared; do not claim those until run completion. Integration details for S3 are in `docs/integration/C3_S3_SETTINGS_PERSISTENCE_FIX_2026-12-03.md`. Cherry-pick only `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5` after S3 review; the S3 branch was not modified here.

## Validation evidence

### Successful C3 and host run

- GitHub Actions: [run 46844624822](https://github.com/toshio2011/folio-nooir/actions/runs/46844624822), source `45a9f2cb44059e44e075a058a75ed2241d22b3bc`.
- Full clean Linux host regression: **859/859 passed**, job `143338631026`, host log artifact `15587372335`.
- Original X4 ESP32-C3 firmware compile: **passed**, profile `gh_release_nooir168_dev_x4`, job `143339976636`, firmware artifact `15587382938`.
- GitHub-reported artifact ZIP SHA-256: `ec7c472bd81a2c6b32468fc098acd9a3c0f981623dd2eec717d96acc37dd60e1`.
- Build manifest/log report `firmware.bin`: 6,082,816 bytes; SHA-256 `461a93cb183bf25f290c5b8c71bc6c66796fa56d500ace2a99a9b9e56ce29b3a`.
- Build manifest/log report `firmware.elf`: 94,153,328 bytes; SHA-256 `97b8dc90a874c6e20dbff98e58cc17848fc19983886f8dc8739b3c597cb59cc0`.
- The continuation task has not yet independently rehashed the firmware ZIP or BIN/ELF bytes; the private archive workflow will compare recovered image bytes to the manifest before marking the checkpoint recovered.
- Final linker values from the build log: flash 6,068,661 / 6,553,600 bytes (92.6%); static RAM 69,252 / 327,680 bytes (21.1%). The older uploaded manifest selected intermediate values. The branch correction selects the last ANSI-stripped RAM and linker Flash summaries and fails if absent. It does not rebuild or overwrite the successful candidate.
- This was a clean host regression and firmware compile only. No BIN was flashed. It establishes neither physical-device acceptance nor QEMU execution.

### Focused feature evidence

Prior to the clean 859-test run, focused host evidence recorded in the roadmap includes: Bookish planner 35/35; reader drawer/snapshot 14/14; raster drawer/snapshot 6/6; Web/clipping contracts 9/9 or later focused clip/web suites 10/10 each; status geometry 4/4; book state/metadata/journal 14/14; text and raster auto-turn/drawer 9/9; and bounded library sort smoke 6/6. These focused suites support only the named models/contracts. The clean 859/859 cloud suite supersedes the older 719/719 run for the source it tested, but neither establishes physical behavior.

### Evidence labels

- **Host regression:** CMake/CTest and focused host tests; do not infer device memory or refresh behavior.
- **Native SDL2 simulator:** real Nooir application/activity code through a host HAL. It can test navigation, screens, rendering code, fixture readers, and host resource use. It is not the ESP32-C3 firmware image.
- **C3 QEMU:** actual firmware executing in Espressif QEMU through the first app hardware-discovery serial marker. C3 QEMU does not emulate the Nooir e-ink panel, GP SPI, Bluetooth, Wi-Fi, or the full GUI.
- **Firmware compile:** production C3 compile/link and artifacts only.
- **Physical:** only a named exact image tested on a named device with recorded method. No 1.6.8 physical validation is established here.

## Toolchain and dependency pins

Canonical build instructions: `docs/cloud/FOLIO_NOOIR_1.6.8_CLOUD_BUILD.md`.

- Python `3.12.10`; pioarduino PlatformIO Core `6.1.19`.
- pioarduino Espressif32 `55.03.37`; profile `gh_release_nooir168_dev_x4`; board `esp32-c3-devkitm-1`.
- Arduino `3.3.7`; ESP-IDF `5.5.2`; C3 `riscv32-esp-elf 14.2.0+20251107`; SCons `4.8.1` / PlatformIO package `4.40801.0`.
- FreeInk SDK gitlink `958720659ea289ae325e83db20049d0ea844800d`.
- Nooir SDK patch `patches/freeink-sdk/nooir-1.6.7_20261120_04.patch`, SHA-256 `3d2e37ac22cf8727bd1e6aff6431617a3f60b071e972a2d01e7857ec048b191f`; checked by `scripts/apply_nooir_freeink_patch.py` and the cloud setup verifier. Never commit a dirty SDK checkout or change the gitlink as a side effect.
- PlatformIO libraries: ArduinoJson `7.4.2`, QRCode `0.0.1`, PNGdec `1.1.6`, JPEGDEC commit `86282979224c8a32fd51e091ed5a35b0c699a52b`, WebSockets `2.7.3`, Arduino-wolfSSL `5.7.2`, NimBLE-Arduino `2.5.1`.
- Host suite: C++20, CMake >=3.16, Ninja, GoogleTest `v1.17.0`, and pinned ArduinoJson `v7.4.2`; host tests must not depend on preinstalled PlatformIO libraries.
- ESP-IDF component versions and hashes are pinned in root `dependencies.lock`, target `esp32c3`.
- The QEMU workflow pins Espressif QEMU `esp-develop-9.2.2-20260417`; Linux x86-64 archive SHA-256 `547f03e04701a92cbb699f7f7d015adc1f5b5ef93cbb94c0dd9b7107e2d84e77`.

## Technical investigations and decisions

- **Cloud clean-build failures:** run `46830088071` found host suites depending on locally populated PlatformIO libraries for ArduinoJson; the clean host project now retrieves pinned ArduinoJson `7.4.2` independently. Run `46830534578` compiled host sources but stopped when generated `I18nKeys.h` was absent; CMake now generates English i18n headers in its build directory. Run `46831484189` passed 858/858 host tests but exposed production `FsFile` references masked by test aliases; production storage now consistently uses `HalFile`. Run `46834882689` passed 858/858 and exposed a nonexistent `CrossPointSettings::shouldTrackReadingStats()` firmware API; the fix retains the existing Sync Stats toggle and adds a focused regression. The later `46844624822` run verifies the integrated corrections at `45a9f2cb`.
- **Firmware CRC dependency:** the selected firmware dependency set did not provide `uzlib_crc32`; code now uses the shared streaming CRC32 implementation, with CMake source wiring corrected and the obsolete `uzlib.h` host dependency removed.
- **Artifact safety/reporting:** the copy hook may repeat, so it accepts only byte-identical existing outputs and still refuses a different candidate. Cloud firmware output is commit-specific. The old manifest selected intermediate PlatformIO memory lines; the continuation workflow strips ANSI color and retains the final RAM and linker Flash rows, failing if either is missing. This reporting change does not rebuild the `45a9f2cb` candidate.
- **Library sort:** the original comparator repeatedly constructed paths, searched metadata overrides and recent-book state, and created sort keys during `O(n log n)` comparisons. The integrated path resolves keys once per sort with bounded scratch and falls back to the established comparator when the bounded plan is unavailable. Its focused host smoke passed 6/6. Large-library C3 latency, peak allocation and cancellation/error-path measurements are still open.
- **Bookish renderer:** the rendering audit found fixed-size planner rectangles, small stack point arrays, and bounded polygon/line/rectangle calls. It does not allocate rotated per-book bitmaps and reuses the existing partial-refresh structure. The planner suite passed 35/35; that does not establish pixel appearance, refresh correctness, Main/Lite integration or device cost.
- **Resource catalogs:** local language and hyphenation managers and their parsers/stores are implemented. A remote catalog is not safe to enable yet: pinned CrossInk URLs are empty by default and its live language catalog uses a different source/keyset contract from the Nooir-generated resources. Select a trusted origin and matching immutable catalog contract before wiring downloads; keep remote access disabled until hash/size/TLS/redirect, staging, cancellation and rollback checks are complete.
- **Font feasibility:** the successful cloud candidate leaves `484,939` bytes of application flash within the configured 6,553,600-byte app partition and Original X4 C3 has no PSRAM. Treat TTF/OTF as an isolated feasibility experiment; profile flash delta, peak heap/largest block, glyph cache and latency before considering integration.
- **C3 build staging:** the earlier local build interruption came from host output encoding and a slow SDK extraction path. The successful Linux Actions build with UTF-8 output and pinned dependencies supersedes that attempt for cloud evidence. It does not justify deleting or replacing any local toolchain or candidate.

### Reported offline candidate checksums

The earlier roadmap records two local-only matching pairs. They were not available for independent rehashing in this Cloud task and are not tied here to an exact published source commit. Keep these as reconciliation references only; they are not the GitHub Actions artifact above and establish no physical validation.

| Candidate description | BIN | ELF | Reported linker usage |
| --- | --- | --- | --- |
| Reader annotations/auto-turn | 6,058,400 bytes; SHA-256 `d69a2c7cb5bb4b64d64ae0e37ab04b777388fbecff1c780caa64a47e88b5baf6` | 93,123,224 bytes; SHA-256 `a5df7ce3478f7822f3eb61eb366763e7da151126937e7dcff5eb906a99eafb2d` | Flash 92.2%; RAM 21.0% |
| Independent status-bar content | 6,066,000 bytes; SHA-256 `4ace170d9608d28755aa7a30ac04108c5ae18429dfb5cc62596dfef0c73681ba` | 93,536,396 bytes; SHA-256 `48f50a1101de55563e13a67c1f2060406845e1dc2832f6baebaba3fb951e1` | Flash 92.3%; RAM 21.0% |

Do not refresh pins casually. A pin update must update setup/build documentation and provenance in the same reviewed checkpoint. Keep TLS verification enabled.

## Current implementation status

“Source present” is not acceptance. Verify current source and focused test coverage before changing any row; never restart a completed implementation solely because this summary lists it.

| Area | Source / host status | Remaining validation or work |
| --- | --- | --- |
| Ratings, reviews, favorites, Featured Book, Book Details, Web editing | Integrated source; BookStateStore/metadata/journal focused host suite passed 14/14. | C3 build exists at `45a9f2cb`; verify whole regression for future changes. Review path identity, migration, lazy load, bounded persistence, reset/reread semantics; no physical validation. |
| Journal and statistics | Journal and aggregate/per-book statistics source integrated. | Date/time fallback, duplicate-session integrity, heatmaps/streaks, cross-format event integration and usability. |
| Collections, tags, library filters | Source includes rating/favorite and tag/collection filters, author/series sort, custom folder thumbnail lookup, incremental scan and index-backed visible entries. | Validate key precedence, folder navigation, cancellation/error paths, large fixture latency, memory/cache bounds, filter UX on C3; initial sort pre-resolution smoke 6/6 is host-only. |
| Per-book settings and presets | Global defaults, per-book profiles, named presets exist. | Preserve old-profile defaults and migration, conflict/atomic save, and verify all format integrations. |
| EPUB/TXT drawers and preview | Source has actual-page compact drawers; typography edits reflow, focus redraws only the panel; cache versions EPUB section v43 and TXT index v6. | Actual native screen assertion and physical reflow/refresh checks; TXT hyphenation is intentionally unavailable. |
| XTC/XTCH and CBZ controls | Source has raster-specific drawer/options, page fit, orientation/direction, status position, Dark Mode, auto-turn, presets, and per-book values. | Native fixture screens and C3 execution; physical page data, refresh, orientation, grayscale and controls remain open. |
| Fonts, spacing, darkness | SD font selection and existing sizes; EPUB/TXT word/character spacing; Text Darkness; shared bidi-aware measurement/drawing; spacing in snapshots/cache keys. | Visual/regression matrix for CJK, bidi, combining marks, embedded CSS, cache rebuild; native TTF/OTF remains a measured C3 feasibility gate. |
| Independent status bars | Per-edge visibility/content model and bounded controls are source-integrated and present in the compiled `45a9f2cb` candidate. | Screen assertions, Main/Lite/format layout and partial-redraw/device review; selective status experiment review must exclude unverified BLE/input changes. |
| Language/hyphenation resources | Local SD language and `.cphyph` pack manager/cache/parser with English fallback and existing embedded tries. CrossInk catalog/parser components are present. | Remote catalog/download remains disabled until a trusted HTTPS origin and matching source/keyset contract exist; size/hash validation, staging, atomic publication, cancellation and rollback acceptance. |
| Bookish shelves | Optional style beside Original Spine; bounded geometry planner, existing partial refresh; planner host suite passed 35/35. | Pixel appearance, Main/Lite integration, refresh cost, memory and device performance. Preserve Original Spine and all existing layouts. |
| Clippings and annotations | Existing clipping storage extended for page notes across EPUB/TXT/XTC/XTCH/CBZ; Web editor and route contracts; EPUB text-selection highlight path remains. | Cross-format text highlights, creation/editing checks, journal linking, dedupe/migration and end-to-end UI. |
| Auto page turn | Shared bounded rate/deadline logic across EPUB/TXT/XTC/XTCH/CBZ, with explicit input precedence, no timer catch-up, RTL and overlay pause rules; focused suite 9/9. | Confirm simulator behavior and physical sleep/wake, format-by-format rendering, input and BLE responsiveness. |

## Full outstanding 1.6.8 roadmap

These work items remain open even when source code exists. Use the persistent tracker for detailed checklist and evidence: `docs/roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md` and `docs/roadmaps/FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md`. Do not publish those older local copies until independently sanitized.

1. **Reader modernization, all supported formats:** complete EPUB/TXT/XTC/XTCH/CBZ drawer/menu behavior, actual-page preview, per-book profiles/presets, auto-turn timing, Dark Mode, status overlays, annotations/highlights, RTL, page fit, navigation, cache invalidation, and stability. Maintain format-specific controls and focus-only partial repaint.
2. **Dark Mode consistency:** audit Home, Library, settings, dialogs, Web/settings surfaces that render on device, and all Reader formats. Define consistent contrast and inversion policy, avoid bitmap/paper inversion artifacts, and test focus/selection, partial redraw and caches.
3. **Trusted remote catalogs:** select a Nooir-compatible HTTPS origin and immutable catalog/companion contracts; pin allowed origins/keysets; validate source identity, size, SHA-256, TLS, redirects, staging and atomic publication; handle cancellation/update/removal/rollback. Keep remote access disabled until these acceptance criteria are met. Current pinned CrossInk live catalog keysets do not match Nooir-generated contracts and upstream endpoints default empty.
4. **Sync Books and reading state:** adapt CrossPoint-compatible APIs/storage to Nooir's existing web server without breaking file/library/review routes. Implement opt-in book transfer and compatible reading progress, sessions/statistics, clippings and highlights; explicit conflict preview, matching identity/version, deduplication, bounded incremental transfers, atomic commit/rollback, and no silent overwrite. Preserve current KOReader sync and existing Sync Stats toggle.
5. **Nearby transfer/sync:** discovery plus explicit Send/Receive File, Position Sync and Stats Sync. Require matching-book identity, schema/version checks, user-visible conflict handling, safe network lifecycle, explicit consent, bounded C3 memory, and no BLE/input lifecycle change.
6. **Plugin runtime and Plugin Hub:** adapt compatible CrossPoint/SD package and manifest contracts; signed/hashed bundle verification, immutable source URLs, strict origin/redirect policy, capability allowlist, no arbitrary native code, reader-event outbox, opt-in lifecycle, auth isolation, size/heap budgets, disable/uninstall/recovery behavior, and compatibility tests. Keep disabled by default until budgets and security boundaries are measured.
7. **Cross-format annotation and journal integration:** add explicit creation/editing where missing, unify identities across file formats, retain EPUB text selection, integrate clipping/highlight events with the journal, prevent duplicate imports, validate old records, and test rename/move/reset/migration behavior.
8. **Bookish and Library refinement:** preserve bounded deterministic drawing and partial redraws; measure Main/Lite shelf rendering and selection. For Library, maintain one filename catalog/index, pre-resolve author/series keys within bounded scratch memory, test 400+ book fixtures, incremental scan/cancel/error paths, caches, thumbnail lookup, and C3 latency/heap. The original comparator audit found repeated path/store/recent lookups per comparison; the integration has a bounded key-cache path and a focused host smoke, but representative large-library target measurements remain open.
9. **C3 native TTF/OTF feasibility:** profile a minimal isolated rasterizer prototype for flash delta, peak heap/largest block, glyph cache, stack and rendering latency. At the proven `45a9f2cb` linker result only 484,939 app bytes remain (6,553,600 minus 6,068,661), and Original X4 has no PSRAM. Keep bitmap fonts unless the measured prototype fits with adequate margin. Pro/Classic font work is outside this workstream.
10. **Status Bar experiment:** inspect only compatible rendering/model pieces; keep BLE/input lifecycle changes out. Record provenance and full build/test status before selective adaptation.
11. **Original X4/X3 acceptance:** both simulator profiles, source compile targets, settings/cache migration, e-ink partial refresh, memory and long-reader stability, BLE enabled/disabled, sleep/wake, large EPUB boundaries/images/CSS, XTC/XTCH, CBZ/TXT, and touch/button behavior need evidence by type. The current C3 build workflow compiles Original X4 only; X3 firmware compile and physical acceptance are separate open gates.
12. **Release gate:** no stable merge/release until exact-source regression/build/artifact provenance is complete and the authorized physical acceptance plan is run. Do not flash as part of cloud migration.

## Simulator migration

The pinned CrossPoint native simulator (`2b5806df5fbf07389c182540faa7efcf0b2c5b44`) provides host SDL2 profiles: `simulator_x4` at 480×800 and `simulator_x3` at 528×792. It executes shared Nooir application/activity code via a host HAL. Inputs are Up/Down/Left/Right/Return/Escape/P/S, plus A/D tilt events on X3. It is not C3 firmware emulation.

The continuation branch's initial workflow is `.github/workflows/folio-nooir-1.6.8-cloud-simulator.yml`. This checkpoint adds deterministic synthetic EPUB, TXT, CBZ, XTC and XTCH fixtures; XTC/XTCH structural validation; actual SDL/X11 keyboard input under Xvfb; OCR/title checks; screenshot pixel-difference assertions; Home → Library → Reader pages/back → Settings navigation; screenshot hashes, events, logs, startup time and sampled process RSS. Both X3 and X4 profiles run in separate simulator output directories. The X3 profile also injects A/D gyro impulses through the host tilt HAL and asserts that the rendered page changes in both directions. **This expanded harness is newly prepared and not yet validated by an Actions run at handoff preparation time.** Update this section with exact run and artifact IDs after Actions completes; do not describe it as passing in advance.

Remaining simulator acceptance:

- Inspect Actions artifact assertions/screenshots/logs and repair any fixture, navigation or OCR issues from evidence. Add stable reviewed screenshot baselines with region/tolerance comparisons (current pixel-difference checks prove screen change only, not visual equality).
- Exercise fonts, Dark Mode, both independent status bars, Bookish and X3 A/D tilt; include explicit setting toggles and return-to-reader checks.
- Add repeatable Reader startup/page-turn/exit timing, cold/warm cache comparison, larger fixture batches, scan cancellation, peak RSS sampling and cache-size reports. Host RSS is not C3 heap evidence.
- Keep synthetic SD fixtures isolated and disposable; store only generic generated content and upload screenshots, logs, trace, hashes and reports as finite-retention Actions artifacts.
- Investigate phone access using a separately reviewed Cloud preview/route. The native SDL2 window on Xvfb has no interactive browser control as currently configured. Espressif's browser ESP32-C3 emulator can load a merged flash image and expose serial/GPIO, but does not display Nooir's e-ink UI; GP SPI/display components are not emulated by Espressif QEMU. Any custom board/peripheral bridge or Web Emulator change requires its own approved design and must not expose a public unauthenticated control surface.
- MihonNooir's remote Android emulator pattern is evidence-handling inspiration only; do not edit that project.

## Actual firmware QEMU migration

The current prepared cloud workflow merges bootloader, partition table and firmware into an exact 16 MiB input from the pinned PlatformIO build's `flash_args`, stages and hashes each component, downloads the pinned Espressif QEMU archive with HTTPS verification, verifies the archive SHA-256, runs actual ESP32-C3 firmware, and expects serial marker `Hardware detect: X4`. It keeps the C3 BIN/ELF candidate artifact separate from the QEMU input/log artifacts. This work is not validated until a workflow run completes. A successful marker means firmware reached app hardware discovery; it does not mean the display/UI, Wi-Fi/Bluetooth, physical board, or any device interaction was emulated.

## Artifact archive migration

The central private archive `toshio2011/nooir-artifact-archive` (repository ID `1481560591`) now has a shared S3/C3 structure, LFS policy, and index. Archive main checkpoint `e26ba7ef15bf9f219e1ebe8162c2752de9610692` adds the C3 archive workflow and aligns `ARCHIVE_POLICY.md` to the S3-established `folio-nooir/<workstream>/checkpoints/YYYY-MM-DD-<source-short-sha>/` convention. The archive index still has the C3 row awaiting its first recovered bundle. The preceding S3 checkpoint records fresh checkout, actual LFS retrieval and checksum validation for its 183,887,976-byte bundle. Keep profile metadata under each checkpoint's `profiles/` directory; do not create a competing index or directory scheme.

For the existing C3 candidate, run `46844624822` produced firmware artifact `15587382938` (45,991,886 bytes, GitHub-reported archive SHA-256 `ec7c472bd81a2c6b32468fc098acd9a3c0f981623dd2eec717d96acc37dd60e1`, expires 2027-03-02) and host-log artifact `15587372335` (28,782 bytes, GitHub-reported archive SHA-256 `f3a078dfe0853f272c39a35d126f661d16def402cde843f833a34466e60bd501`). I downloaded the host ZIP and verified that digest. Its `ctest.log` is 185,514 bytes. The firmware ZIP is above the direct download limit, so its manifest, BIN/ELF file hashes and final build log are still awaiting independent retrieval. Do not treat the previously reported candidate checksums as re-verified and do not mark C3 recovery complete.

The continuation branch has a recovery workflow that retrieves the retained Actions artifact without rebuilding it, validates the embedded BIN/ELF manifest and byte-identical copy, and splits the ELF into bounded recovery artifacts. The archive now has `.github/workflows/archive-folio-nooir-c3-candidate.yml`, which downloads the original run artifacts, validates the image hashes, preserves the original manifest, corrects its memory report from the final rows in the original build log, uploads one LFS bundle, and verifies it from a fresh checkout. It needs the secret `FOLIO_NOOIR_ARTIFACT_READ_TOKEN` scoped to `toshio2011/folio-nooir` with Contents:Read and Actions:Read. Add it only in the private archive's Actions secrets. Then run the workflow manually. Keep the source Actions artifact until the fresh-checkout LFS gate passes.

Use this shared layout for all Nooir projects, with an index entry per immutable milestone and one canonical payload location per SHA-256:

```text
ARTIFACT_INDEX.md
ARCHIVE_POLICY.md
folio-nooir/c3/checkpoints/YYYY-MM-DD-<source-short-sha>/
folio-nooir/s3/checkpoints/YYYY-MM-DD-<source-short-sha>/
folio-nooir/cross-device/checkpoints/YYYY-MM-DD-<source-short-sha>/
mihonnooir/android/checkpoints/YYYY-MM-DD-<source-short-sha>/
mihonnooir/windows/checkpoints/YYYY-MM-DD-<source-short-sha>/
mihonnooir/backend/checkpoints/YYYY-MM-DD-<source-short-sha>/
nooir-web-emulator/checkpoints/YYYY-MM-DD-<source-short-sha>/
experiments/<project>/checkpoints/YYYY-MM-DD-<source-short-sha>/
```

Use Git LFS for BIN/ELF pairs, large merged firmware images, QEMU inputs, simulator fixture archives, and screenshot bundles. Keep manifests, index metadata, source revisions and pins as ordinary Git files. Before adding a payload, compare its SHA-256 against the index and reuse an existing canonical path if identical. Never store credentials, private reference material, personal books, signing keys or personal simulator data. The archive remains private.

Recovery must use a fresh clone, `git lfs install`, `git lfs pull`, `git lfs ls-files --long`, and `sha256sum -c` against the archived manifest. A Git LFS pointer alone is not recovery evidence. Until the C3 BIN/ELF hashes, matching manifest and LFS objects are recovered, do not mark it archived or expire its Actions artifact. See `docs/archive/NOOIR_ARTIFACT_ARCHIVE_POLICY.md` for the agreed directory, index and recovery gate.

## Environment setup and secure network

Exact reusable environment settings and manual publication steps are in `docs/cloud/FOLIO_NOOIR_1.6.8_REUSABLE_ENVIRONMENT_SPEC_2026-12-03.md`. Environment name: `Folio-Nooir-C3`; repository ID `1323697471`; continuation branch ref; required OS packages; package-manager preset; restricted trusted host list; no secrets. Setup uses:

```bash
bash scripts/cloud/setup_folio_nooir_cloud.sh
source scripts/cloud/activate_folio_nooir_cloud.sh
```

The setup verifies the SDK gitlink and patch hash. Keep normal TLS certificate/host verification. During preparation, the inherited shell proxy failed, while separate direct HTTPS checks with normal TLS validation returned HTTP `200` for GitHub, the PlatformIO Registry API and the pinned pioarduino Core archive. The host regression then fetched its pinned test dependencies and passed. This task instance still has an enforced unrestricted policy, is not the named reusable environment, and does not prove that the requested restricted allowlist is published. Confirm from a task created from `Folio-Nooir-C3`; use diagnostics and narrow host additions if needed. Do not use TLS bypass flags or an unrestricted policy for the reusable environment.

## Known limitations and acceptance criteria

- The successful `45a9f2cb` source result has no physical-device validation. No claim of checksum or test result may be extrapolated to a later source commit.
- The firmware manifest fix changes reporting selection only; the existing candidate must not be overwritten just to fix the report.
- Simulator screen changes and OCR are host assertions, not device image-quality comparisons. Reviewed baselines and format/settings matrix remain to be established.
- QEMU only covers actual C3 boot to `Hardware detect: X4`; no e-ink panel or UI emulation is available in this setup.
- X3 native simulator profile exists; production X3 firmware compile and physical hardware checks are not proven by Original X4 compile.
- Existing no-device Interrupt-WDT and partial NimBLE initialization rollback findings from the prior X4 BLE work remain open until explicitly resolved. Do not claim a watchdog or BLE stability resolution from host tests.
- Trusted language and hyphenation remote catalogs are blocked by endpoint/keyset incompatibility. Keep them disabled and require HTTPS/TLS, pinned origin, hash/size checks, staged atomic writes and rollback.
- TTF/OTF is a feasibility investigation, not an accepted feature. Current free app flash is about 7.4% and memory budgets are constrained.
- Sync, Nearby and plugins must be opt-in, bounded, identity/version checked, conflict-visible, atomic where persistent, and independent of BLE hardware lifecycle.

## Source control and publication boundaries

- Build and validation workflows are `.github/workflows/folio-nooir-1.6.8-cloud.yml` and `.github/workflows/folio-nooir-1.6.8-cloud-simulator.yml`.
- Cloud setup and simulator/QEMU harnesses live under `scripts/cloud/`.
- Build instructions and environment specification live under `docs/cloud/`.
- Do not stage or publish the existing `HANDOFF.md`, older roadmap/handoff copies, local-only candidate manifests, private images, personal books/SD fixtures, local logs, credentials, or local environment data unless separately reconciled and reviewed. This sanitized document summarizes the technical knowledge needed to continue; repository-relative technical docs remain the source of detail.
- Keep the original development branch unchanged. Use the continuation branch and reviewed checkpoints. No physical flash, stable merge, public release, S3/Mihon/Web Emulator change, or local file deletion is included.
