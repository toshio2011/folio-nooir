# Folio Nooir 1.6.8 — sanitized engineering handoff

**Prepared:** 2026-12-03

**Workstream:** shared Folio Nooir application, Original X4 / X3 ESP32-C3

**Continuation branch:** `codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02`

**Verified starting source:** `45a9f2cb44059e44e075a058a75ed2241d22b3bc`

**Validated source and simulator-harness commits:** shared-app option safety `17bc01b2855987d81bf96f304e2faef5424afd50`; portable simulator evidence packaging `89d9ecb51a6153ac459c35161467117b1646dd27`.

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
| `17bc01b2855987d81bf96f304e2faef5424afd50` | Normalize persisted status-bar style, thickness, and title options before UI index use; add valid/out-of-range edge regression cases. |
| `89d9ecb51a6153ac459c35161467117b1646dd27` | Write simulator screenshot checksum manifests with portable relative paths and verify them before artifact upload. |
| `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5` | Decouple settings persistence from device-specific control visibility; add touch/tilt policy and regression coverage. Exact source commit for S3 integration. |
| `66319727c7c215d737c169fe68b790d23cda20ad` | Fix CBZ page identity after persistent-cache replay; use the supported headless QEMU invocation. Host, C3 build, and QEMU boot validation passed at this checkpoint. |

Other clean-build corrections in the `45a9f2cb` source include host tests retrieving pinned ArduinoJson independently of PlatformIO libraries; generated English i18n headers being produced during host CMake configuration; production storage using `HalFile`; and removal of masking host-test aliases. The successful run is evidence for the integrated source at `45a9f2cb`, not for later changes unless a later workflow says so.

### Shared settings persistence correction for S3

The shared correction is `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5`, parent `4e76082cbdbca26632fbb0d2fa1902c85a220633`. It adds `getPersistedSettingsList()` over the static model catalog and moves hardware visibility checks into `SettingsControlAvailability`. `CrossPointSettings::toJson()` and `fromJsonForProfile()` now read the model catalog regardless of touch or IMU capability. The `touchReaderControls`, `frontButtonFollowOrientation`, `fadingFix`, and `tiltPageTurn` model fields remain persisted on every model; device UI and web GET/POST continue to show or accept only controls supported by that device. The special sleep-screen mode mapping, legacy migration, validator, atomic replacement and backup recovery remain in place.

The audit found four capability-filtered controls in the shared settings catalog: touch-reader controls, front-button orientation follow, sunlight fading fix, and tilt page turn. The tilt descriptor is now unconditional in the model catalog and filtered by IMU capability only for UI/web access. No other hardware-conditional settings-list serializer exclusions were found. The web API also rejects POSTs for unsupported controls.

The clean task Cloud host regression passed **866/866** using CMake/Ninja. Coverage checks current and legacy settings across touch/non-touch shapes, missing `fadingFix`, malformed documents, capability policy, restart persistence, and existing interrupted-write/backup-recovery paths. GitHub Actions run `47061502034` then passed the same 866-test suite, Original X4 C3 compile, and C3 QEMU boot at descendant commit `66319727c7c215d737c169fe68b790d23cda20ad`. GitHub's compare confirms the settings source files were unchanged between `435787a8` and that tested descendant. This validates the shared correction in the tested C3 descendant, not the separate S3 migration QEMU scenario or a physical device. Integration details are in `docs/integration/C3_S3_SETTINGS_PERSISTENCE_FIX_2026-12-03.md`. Cherry-pick only `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5` after S3 review; the S3 branch was not modified here.

## Validation evidence

### Successful C3 and host run

- GitHub Actions: [run 46844624822](https://github.com/toshio2011/folio-nooir/actions/runs/46844624822), source `45a9f2cb44059e44e075a058a75ed2241d22b3bc`.
- Full clean Linux host regression: **859/859 passed**, job `143338631026`, host log artifact `15587372335`.
- Original X4 ESP32-C3 firmware compile: **passed**, profile `gh_release_nooir168_dev_x4`, job `143339976636`, firmware artifact `15587382938`.
- GitHub-reported source artifact ZIP SHA-256: `ec7c472bd81a2c6b32468fc098acd9a3c0f981623dd2eec717d96acc37dd60e1`.
- Recovered `firmware.bin`: 6,082,816 bytes; SHA-256 `461a93cb183bf25f290c5b8c71bc6c66796fa56d500ace2a99a9b9e56ce29b3a`.
- Recovered `firmware.elf`: 94,153,328 bytes; SHA-256 `97b8dc90a874c6e20dbff98e58cc17848fc19983886f8dc8739b3c597cb59cc0`.
- Original final build log: 700,344 bytes; SHA-256 `d3f6223e9986df67f80820dc7bd85440bb643b9cf8d85e8550fd54b596063d0f`.
- Final linker values from the build log: flash 6,068,661 / 6,553,600 bytes (92.6%); static RAM 69,252 / 327,680 bytes (21.1%). The original manifest selected intermediate PlatformIO values; recovery generated a corrected report from the final ANSI-stripped RAM and linker Flash rows. It did not rebuild or overwrite the successful candidate.
- Recovery was performed without rebuilding by run `47067404103` from source `1195050a488e93a4df1d3d6ce959146d01b858b2`. Metadata artifact `15698854439` (outer ZIP SHA-256 `ba0932d671d9c848d24ecebb313f2c064c57685d4cc2fd9335e22ef211e2312f`) included the original log, manifest, corrected report, and BIN. The 94,153,328-byte ELF was reassembled from chunk artifacts `15701475123`, `15698669560`, `15700625075`, `15698894451`, `15699119389`, and `15701480152`; each downloaded archive digest, chunk size, and final ELF hash were checked. This independently verifies the image payload against the recovery manifest; the original 45 MB Actions ZIP itself was not directly downloaded into this task.
- The 2026-12-02 run proves host regression and firmware compilation for `45a9f2cb`. Later source checkpoints have separate evidence below. Nothing was flashed.

### Continuation validation after the starting candidate

- GitHub Actions run `47061502034` tested `66319727c7c215d737c169fe68b790d23cda20ad`, a descendant of the S3 settings fix. Host regression passed **866/866**; Original X4 C3 firmware compilation passed; actual C3 QEMU boot reached `Hardware detect: X4`.
- Candidate artifact `15698276492` (outer ZIP SHA-256 `d38882505020e5ea1601da573b7d0ef2dc3112456c5c654f7c29931fd2e15dae`) contains BIN/ELF. BIN: 6,080,272 bytes, SHA-256 `ab2645cb609c512a96e5e523ff7bdab9938c6fc8b5c89e26002c56596c8421df`. ELF: 93,995,204 bytes, SHA-256 `804c31c84d9fe342bdf249d41ce7ddcadbff505b5610d673a6d2a23d686d7ae7`. Final linker values: flash 6,066,115 / 6,553,600 bytes (92.6%); static RAM 69,244 / 327,680 bytes (21.1%).
- QEMU input artifact `15698331478` is 8,317,347 bytes, SHA-256 `b35dc7ea7998f3c84e09e7be83f109f2981de03a1f618812868bee2da047dac2`. QEMU report artifact `15699260844` is 3,418 bytes, SHA-256 `f0949039652f089d2acf522d3c2c9d9b28ca5f7c1fc462fa5e2744b0496274b1`. The QEMU input is the staged pre-boot flash image; QEMU may modify flash while running.
- Integrated Reader-settings milestone commit `cb3a9d359a28e0a9a227e105de6e5dac5e9bd7ce` passed Actions run [47075546583](https://github.com/toshio2011/folio-nooir/actions/runs/47075546583): full host regression **869/869**, Original X4 C3 compile, and actual firmware QEMU boot to the X4 hardware-discovery marker. The dev-only artifact `15704812866` (45,937,656 bytes; ZIP SHA-256 `a21c32032c3b0b8429ac2f0579c1147d70c5f1dc39a4be8a5a7627a441f3bfb7`) contains matched BIN/ELF, manifest and logs. BIN: 6,080,784 bytes, SHA-256 `9ba080cbee1c32ba6c25170eda57d93e1017ed08945c8ef585de28a037c8a493`; ELF: 94,008,032 bytes, SHA-256 `35740dbec3e8f41e6484a7eb51f430cbb9768362b3f2153d677b021c91b60bfe`. Final PlatformIO report: flash 6,066,633 / 6,553,600 bytes (92.6%); static RAM 69,244 / 327,680 bytes (21.1%). This is a development artifact; it was not flashed.
- Status-bar option safety commit `17bc01b2855987d81bf96f304e2faef5424afd50` passed cloud validation run [47084609396](https://github.com/toshio2011/folio-nooir/actions/runs/47084609396): host regression **871/871**, Original X4 C3 production compile, and actual C3 QEMU boot to X4 hardware discovery.
- Firmware artifact `15708444852` is 45,938,868 bytes; GitHub reports ZIP SHA-256 `5f77581e170c852f613ce46f44405c2a42a4d3767403d3f64e6d0ae5eccd0060`. Manifest/final job log report BIN `6,080,800` bytes, SHA-256 `85a7f576a4cf78b5eca6fcd4a5b487498a9677ab4235cd7c6b39fa38d6b67dae`; ELF `94,008,596` bytes, SHA-256 `8fcd803b5a3a330a2112d399702b0a79f6af27772e4a932d9408aa7052be58df`. Final production flash: `6,066,641 / 6,553,600` bytes (92.6%); static RAM: `69,244 / 327,680` bytes (21.1%). The 45 MB firmware ZIP exceeds this task's 32 MiB direct-transfer limit; its manifest, build log, and GitHub artifact metadata remain available in Actions.
- QEMU input artifact `15710055275` (8,318,387 bytes; ZIP SHA-256 `14b446d85eefc5128754715defd785204aea5f0667770f7a60b0e05787c32809`) was downloaded; its 16 MiB flash image matched manifest SHA-256 `204f7499910d61b880696005609c8d623649b9a9d4689e60072fe9289d1694ec`. Boot report `15708059430` (3,418 bytes; ZIP SHA-256 `599114f938fdf5623466ff02150d7fd84b06f0fc3ce43ce3eb8e5ed48b4d8520`) reports exit code 0, marker reached, and 1.010 seconds. Timer-group watchdogs were disabled for this diagnostic; watchdog behavior remains unvalidated.
- Simulator package fix `89d9ecb51a6153ac459c35161467117b1646dd27` and Actions run [47086844035](https://github.com/toshio2011/folio-nooir/actions/runs/47086844035) passed both X3/Original X4 profiles and all five synthetic formats. Artifact `15710196317` is 1,286,510 bytes, SHA-256 `a2ea474d8a4224b7105e7c845b863ddd5729e23b276c61e2f7fbb2ec9337314b`, independently matched after download; all screenshot checksum lists passed. X3: 71 assertions / 59 screenshots / 64 navigation events / 545 ms startup / 129,192 KiB peak host RSS. X4: 68 / 57 / 62 / 1,846 ms / 136,572 KiB. This is native host simulation, not C3 memory evidence or physical validation.
- QEMU input artifact `15704603589` (8,318,347 bytes; ZIP SHA-256 `44fdb1b2b2c6d0e06be650a4cb08dffe39885aec689cc68525284771beae526b`) records merged flash SHA-256 `ae6bcc63eeda391abb5119f7313fbaf8642d618a5d60680c98cdaf70d9e8009e`. Boot report artifact `15706126081` (3,428 bytes; ZIP SHA-256 `cfbbf819e65f52f161bbace6b5c93bca0381798b27d1f9b9403e00edbe31a7fb`) confirms the app hardware-discovery marker. QEMU archive was Espressif `9.2.2 (esp_develop_9.2.2_20260417)`, SHA-256 `547f03e04701a92cbb699f7f7d015adc1f5b5ef93cbb94c0dd9b7107e2d84e77`.
- Reader-settings simulator run [47075545797](https://github.com/toshio2011/folio-nooir/actions/runs/47075545797) at `cb3a9d3` passed both native profiles and its headless smoke; it is historical and its detailed metrics are superseded by the later run below.
- The artifact-recovery workflow edit also matched the broad C3 workflow path filter and triggered redundant run `47067404039` at `1195050a488e93a4df1d3d6ce959146d01b858b2`. Its host, Original X4 C3 firmware, and QEMU jobs all completed successfully. It was a recovery/documentation checkpoint and did not replace the `45a9f2cb` candidate.

### Focused feature evidence

Reader-settings debounce milestone `cb3a9d359a28e0a9a227e105de6e5dac5e9bd7ce` adds a fixed-size wraparound-safe quiet-period timer shared by the EPUB/TXT drawer paths: 180 ms before relayout and 300 ms before persistence, with pending saves flushed at close/child/activity transitions and selected SD-font loading deferred until relayout. Three timer unit tests cover rescheduling, flush consumption and `millis()` wraparound; the complete host suite passed 869/869 in run `47075546583`. The SDL2 X3/X4 smoke also passed on this source. This does not establish physical redraw timing or device page-turn performance.

Prior to the clean 859-test run, focused host evidence recorded in the roadmap includes: Bookish planner 35/35; reader drawer/snapshot 14/14; raster drawer/snapshot 6/6; Web/clipping contracts 9/9 or later focused clip/web suites 10/10 each; status geometry 4/4; book state/metadata/journal 14/14; text and raster auto-turn/drawer 9/9; and bounded library sort smoke 6/6. These focused suites support only the named models/contracts. At source `45a9f2cb`, the clean suite passed 859/859; the later `cb3a9d3` suite passed 869/869. Both are host regression evidence, not physical validation.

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
- Nooir SDK patch `patches/freeink-sdk/nooir-1.6.7_20261120_04.patch`, SHA-256 `e30fbecc7b58f8ab250375839d06741abb3d4a4cc10fc39f2690918c11cb6fa5`; checked by `scripts/apply_nooir_freeink_patch.py` and the cloud setup verifier. A fresh build applies this committed patch to the pinned gitlink; the resulting SDK worktree is expected to be dirty and must not be committed as a submodule change.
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

### Metalio upstream investigation and selective adoption

The detailed, source-cited review is maintained in `docs/roadmaps/FOLIO_NOOIR_1.6.8_UPSTREAM_ADOPTION_MATRIX.md` (published at commit `2baa2661b5804a67a135710233e8c8e8f2f4e3bb`). It covers Metalio E-Ink4-Plus commit `2742932aa324ee3b08280068e1be2b961400969e` and sibling E-Ink4 commit `d12f481f4a42420634bb56a928f3959a977367d4`, both MIT at the reviewed root.

The hardware and display stacks differ from Nooir's C3/S3 devices: Plus is ESP32-S31 with a 1216×684 EPDiy parallel panel; sibling E-Ink4 is ESP32-S3 with SSD1677 at 800×480. Do not transfer their panel drivers, LUTs, pins, or refresh assumptions. No code or assets were copied.

Useful concepts to validate selectively: explicit BLE HID Report Reference/CCCD discovery; debounced and cancellable reader-layout work that preserves the reading anchor; a richer status-bar editor preview; measured dithering for Bookish/card rendering; and immutable, hash-checked, resumable resource downloads with atomic manifest recovery. No verified BLE decoder gap exists against Nooir's current generic HID parser, learning, profiles, lifecycle generations, and bounded queues; add a decoder only from a reproducible raw report. Keep native TTF/OTF on C3 as an isolated memory/flash/latency feasibility study. Do not port PSRAM-heavy worker assumptions or Metalio's proprietary backend/native ELF execution.

The first selective adoption milestone is complete on Nooir commit `cb3a9d359a28e0a9a227e105de6e5dac5e9bd7ce`: a fixed-size 180 ms EPUB/TXT relayout coalescer and 300 ms preference-save coalescer, with deferred font loads and explicit flush paths. It passes three focused timer tests, host 869/869, both SDL2 profiles, Original X4 C3 compilation and QEMU boot-to-discovery. No Metalio code or assets were copied. Remaining checks are screen/page-anchor behavior and target performance. Next, continue BLE gap investigation only from raw report evidence, then evaluate the existing status-bar editor and Bookish dithering against stable simulator baselines. The matrix now carries the expanded Dec 3 study checklist and acceptance gates.

Do not refresh pins casually. A pin update must update setup/build documentation and provenance in the same reviewed checkpoint. Keep TLS verification enabled.

## Current implementation status

“Source present” is not acceptance. Verify current source and focused test coverage before changing any row; never restart a completed implementation solely because this summary lists it.

| Area | Source / host status | Remaining validation or work |
| --- | --- | --- |
| Ratings, reviews, favorites, Featured Book, Book Details, Web editing | Integrated source; BookStateStore/metadata/journal focused host suite passed 14/14. | C3 build exists at `45a9f2cb`; verify whole regression for future changes. Review path identity, migration, lazy load, bounded persistence, reset/reread semantics; no physical validation. |
| Journal and statistics | Journal and aggregate/per-book statistics source integrated. | Date/time fallback, duplicate-session integrity, heatmaps/streaks, cross-format event integration and usability. |
| Collections, tags, library filters | Source includes rating/favorite and tag/collection filters, author/series sort, custom folder thumbnail lookup, incremental scan and index-backed visible entries. | Validate key precedence, folder navigation, cancellation/error paths, large fixture latency, memory/cache bounds, filter UX on C3; initial sort pre-resolution smoke 6/6 is host-only. |
| Per-book settings and presets | Global defaults, per-book profiles, named presets exist. | Preserve old-profile defaults and migration, conflict/atomic save, and verify all format integrations. |
| EPUB/TXT drawers and preview | Actual-page compact drawers; typography edits reflow, focus redraws only the panel; cache versions EPUB section v43 and TXT index v6. Commit `cb3a9d3` adds fixed-size relayout/save coalescing (180/300 ms), deferred font loading, and close/child/exit flushes. | Host suite 869/869, both SDL2 profiles, Original X4 C3 compile and QEMU boot smoke passed at `cb3a9d3`. Still verify live page-anchor preservation, actual screenshot states, physical reflow/refresh, and target latency; TXT hyphenation is intentionally unavailable. |
| XTC/XTCH and CBZ controls | Source has raster-specific drawer/options, page fit, orientation/direction, status position, Dark Mode, auto-turn, presets, and per-book values. | Native fixture screens and C3 execution; physical page data, refresh, orientation, grayscale and controls remain open. |
| Fonts, spacing, darkness | SD font selection and existing sizes; EPUB/TXT word/character spacing; Text Darkness; shared bidi-aware measurement/drawing; spacing in snapshots/cache keys. | Visual/regression matrix for CJK, bidi, combining marks, embedded CSS, cache rebuild; native TTF/OTF remains a measured C3 feasibility gate. |
| Independent status bars | Per-edge visibility/content and bounded controls are present; commit `17bc01b` adds range normalization before selector indexing, covered in host suite 871/871 and the five-format SDL2 run. | The six-position multi-field preview/editor remains roadmap work; continue Main/Lite/format layout, partial redraw, orientation and device review. |
| Language/hyphenation resources | Local SD language and `.cphyph` pack manager/cache/parser with English fallback and existing embedded tries. CrossInk catalog/parser components are present. | Remote catalog/download remains disabled until a trusted HTTPS origin and matching source/keyset contract exist; size/hash validation, staging, atomic publication, cancellation and rollback acceptance. |
| Bookish shelves | Optional style beside Original Spine; bounded geometry planner, existing partial refresh; planner host suite passed 35/35. | Pixel appearance, Main/Lite integration, refresh cost, memory and device performance. Preserve Original Spine and all existing layouts. |
| Clippings and annotations | Existing clipping storage extended for page notes across EPUB/TXT/XTC/XTCH/CBZ; Web editor and route contracts; EPUB text-selection highlight path remains. | Cross-format text highlights, creation/editing checks, journal linking, dedupe/migration and end-to-end UI. |
| Auto page turn | Shared bounded rate/deadline logic across EPUB/TXT/XTC/XTCH/CBZ, with explicit input precedence, no timer catch-up, RTL and overlay pause rules; focused suite 9/9. | Confirm simulator behavior and physical sleep/wake, format-by-format rendering, input and BLE responsiveness. |

## Full outstanding 1.6.8 roadmap

These work items remain open even when source code exists. Use the persistent tracker for detailed checklist and evidence: `docs/roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md` and `docs/roadmaps/FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md`. Do not publish those older local copies until independently sanitized.

1. **Reader modernization, all supported formats:** complete EPUB/TXT/XTC/XTCH/CBZ drawer/menu behavior, actual-page preview, per-book profiles/presets, auto-turn timing, Dark Mode, status overlays, annotations/highlights, RTL, page fit, navigation, cache invalidation, and stability. EPUB/TXT layout/save coalescing landed at `cb3a9d3`; keep its page-anchor/render/performance acceptance open. Maintain format-specific controls and focus-only partial repaint.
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

The pinned CrossPoint native simulator (`2b5806df5fbf07389c182540faa7efcf0b2c5b44`) provides host SDL2 profiles: `simulator_x4` at 480×800 and `simulator_x3` at 528×792. It runs shared Nooir application/activity code via a host HAL, not the ESP32-C3 firmware image. Detailed source review, test coverage, artifacts and mobile-browser feasibility are in `docs/cloud/FOLIO_NOOIR_1.6.8_CLOUD_SIMULATOR_MIGRATION.md`.

The cloud workflow is `.github/workflows/folio-nooir-1.6.8-cloud-simulator.yml`. Run `47066853137` passed X3 and Original X4 at source `5bd38ccc8dfe6572f2595c4003e49e8efc4b808d`. Artifact `15701331210` is 1,237,893 bytes; GitHub SHA-256 `b4d54e7afa458f1febc69a0e2abfbbebdec671780a91252ac779d6024dcaf575`. It includes synthetic EPUB, TXT, CBZ, XTC, and XTCH fixtures, screenshots, event traces, assertions, comparisons, and reports.

| Profile | Assertions | Screenshots | Navigation events | Screen-change comparisons | Startup | Sampled RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| X3 | 71 | 59 | 64 | 41 | 531 ms | 130,588 KiB |
| Original X4 | 68 | 57 | 62 | 39 | 1,599 ms | 136,460 KiB |

Coverage includes Home → Library → Reader → Settings navigation; page turns and return-to-reader; all five synthetic formats; font-size change; Dark Mode; independent top/bottom status bars; Bookish; and X3 tilt events. The current screenshot comparisons assert within-run screen changes; they are not approved cross-run golden baselines or pixel-perfect quality acceptance. Host RSS is not C3 heap evidence.

Latest source/harness simulator evidence is run `47086844035` at simulator harness commit `89d9ecb` and product code `17bc01b`; the artifact report was re-read and the downloaded screenshot hash lists verified. The simulator-document update at commit `7e4a0c4` triggered follow-up run `47089338987` on identical source and harness; that run also passed and uploaded artifact `15710573818` (1,278,997 bytes; GitHub SHA-256 `c3c9b39fe04259ceb528ed2f941f5a1dca6760499377e5e61b6adeae297661a0`). This is a documentation-triggered repeat, not new source evidence. The 47066853137 metrics above are historical. See the current report and acceptance boundaries in `docs/cloud/FOLIO_NOOIR_1.6.8_CLOUD_SIMULATOR_MIGRATION.md`.

Remaining simulator acceptance:

- Inspect and curate stable reviewed screenshot baselines with region/tolerance comparisons; retain assertions for blank-screen, focus, navigation, and setting state.
- Extend repeatable reader startup/page-turn/exit timing, cold/warm cache comparison, larger fixture batches, scan cancellation, peak RSS sampling, and cache-size reports.
- Keep generated virtual SD fixtures isolated; archive only generated content and finite-retention evidence.
- Investigate interactive mobile access through an authenticated Cloud desktop or reviewable preview. The Xvfb SDL2 run has no interactive browser control as configured. Espressif's browser C3 emulator exposes serial/GPIO but not Nooir's e-ink UI, and QEMU does not emulate the display/peripherals. Any custom bridge or Web Emulator change needs separate design approval; do not modify MihonNooir or the Web Emulator project.

## Actual firmware QEMU migration

The cloud workflow stages bootloader, partition table, and firmware into the exact 16 MiB input using PlatformIO `flash_args`; it hashes components, downloads pinned Espressif QEMU with HTTPS verification, validates the archive SHA-256, then runs actual ESP32-C3 firmware and requires `Hardware detect: X4`.

Latest firmware QEMU validation is run `47084609396` at source `17bc01b2855987d81bf96f304e2faef5424afd50`, which passed host 871/871, production C3 compile, and boot to the X4 discovery marker. Input and boot report artifacts are listed above. This confirms boot through discovery only; it does not emulate the Nooir display/UI, GP SPI, Bluetooth, Wi-Fi, physical board, or full device interaction. Keep QEMU input/log artifacts separate from production firmware BIN/ELF candidates. Earlier runs `47075546583`, `47061502034`, and `47067404039` remain historical evidence for their named source commits.

## Artifact archive migration

The central private repository `toshio2011/nooir-artifact-archive` (repository ID `1481560591`) has a shared S3/C3 structure, LFS policy, and index. Archive checkpoint `e26ba7ef15bf9f219e1ebe8162c2752de9610692` adds the C3 archive workflow and aligns `ARCHIVE_POLICY.md` to `folio-nooir/<workstream>/checkpoints/YYYY-MM-DD-<source-short-sha>/`. Its index still awaits the C3 row and first bundle. The preceding S3 checkpoint records fresh checkout, actual LFS retrieval, and checksum validation for its 183,887,976-byte bundle. Keep one canonical payload location per SHA-256 and metadata under each checkpoint's `profiles/` directory.

The newer status-bar candidate from run `47084609396` is retained in Actions as artifact `15708444852`; its C3 firmware BIN/ELF hashes and final memory report are recorded above. It has not yet been written to the private LFS archive. Keep the Actions artifacts until archive secret provisioning, fresh checkout, LFS retrieval, and complete checksum validation succeed.

The original C3 candidate from run `46844624822` has been recovered and verified through the no-rebuild recovery workflow `47067404103`. The original firmware artifact was `15587382938` (45,991,886 bytes, GitHub SHA-256 `ec7c472bd81a2c6b32468fc098acd9a3c0f981623dd2eec717d96acc37dd60e1`, expires 2027-03-02). Recovery artifacts include metadata `15698854439` plus six ELF chunks `15701475123`, `15698669560`, `15700625075`, `15698894451`, `15699119389`, and `15701480152`. Their ZIP digests, payload byte counts, BIN/ELF manifest hashes, and reconstructed ELF hash were verified. The corrected final memory report and final build log are included. This confirms recovery from retained Actions artifacts, but the candidate is not yet durable in the private archive.

The archive's `.github/workflows/archive-folio-nooir-c3-candidate.yml` downloads retained source artifacts, validates the image hashes, preserves the original manifest, corrects its memory report from final log rows, uploads one Git LFS bundle, then verifies it from a fresh checkout. It requires archive Actions secret `FOLIO_NOOIR_ARTIFACT_READ_TOKEN`, a fine-grained token scoped to `toshio2011/folio-nooir` with Contents:Read and Actions:Read. Add that value directly in the private archive under **Settings → Secrets and variables → Actions → New repository secret**; do not send it in chat. Then run the archive workflow manually. Keep all source Actions artifacts until the fresh-checkout LFS retrieval and complete `sha256sum -c` gate succeeds.

Use the shared layout for all Nooir projects:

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

Use Git LFS for BIN/ELF pairs, merged firmware images, QEMU inputs, simulator fixture archives, and screenshot bundles. Keep manifests, index metadata, source revisions, and pins as regular Git files. Before upload, compare the SHA-256 against the index and reuse any identical payload. Do not archive credentials, private reference material, personal books, signing keys, or personal simulator content.

Recovery acceptance requires a fresh clone, `git lfs install`, `git lfs pull`, `git lfs ls-files --long`, and `sha256sum -c` against the archived manifest. A Git LFS pointer alone is not recovery evidence. See `docs/archive/NOOIR_ARTIFACT_ARCHIVE_POLICY.md`.

## Environment setup and secure network

Exact reusable environment settings and manual publication steps are in `docs/cloud/FOLIO_NOOIR_1.6.8_REUSABLE_ENVIRONMENT_SPEC_2026-12-03.md`. Requested name: `Folio-Nooir-C3`; repository `toshio2011/folio-nooir`, ID `1323697471`; continuation branch; Original X4/X3 ESP32-C3; Python `3.12.10`; pioarduino PlatformIO Core `6.1.19`; profile `gh_release_nooir168_dev_x4`; Espressif32 `55.03.37`. Setup and activation are:

```bash
bash scripts/cloud/setup_folio_nooir_cloud.sh
source scripts/cloud/activate_folio_nooir_cloud.sh
```

The scripts verify the FreeInk SDK gitlink `958720659ea289ae325e83db20049d0ea844800d` and Nooir patch SHA-256 `e30fbecc7b58f8ab250375839d06741abb3d4a4cc10fc39f2690918c11cb6fa5`. Pinned platform, library and ESP-IDF dependencies are listed above and in `docs/cloud/FOLIO_NOOIR_1.6.8_CLOUD_BUILD.md`.

The current task runtime status reports an enforced **unrestricted** network policy, no secret bindings or variables, and an SSH portal. It is not the requested named reusable environment. The current task shell's inherited proxy returned HTTP `000`; that does not verify the requested host allowlist. GitHub Actions builds successfully fetched pinned dependencies using normal TLS validation, but that does not prove access from a future `Folio-Nooir-C3` environment. Do not loosen TLS verification.

Manual completion is required in the Cloud environment editor: create/edit `Folio-Nooir-C3`; attach the repository at mount `folio-nooir` and ref `refs/heads/codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02`; add the Linux packages, `package_managers` preset, and exact trusted hostname allowlist listed in the environment spec; leave secret/environment bindings empty; set the setup/activation instructions; review and publish. Start a fresh task from it, run both scripts, verify the SDK/patch, and check HTTPS to GitHub and PlatformIO Registry with certificate and hostname validation enabled. If a needed domain fails, add only that specific trusted hostname through review. No reusable environment has been published or independently network-verified yet.

## Known limitations and acceptance criteria

- The recovered `45a9f2cb`, later `66319727`, and current `cb3a9d3` source milestones have cloud build evidence, but no physical-device validation. Evidence applies only to its named source commit and workflow.
- The original candidate was recovered from retained Actions artifacts; durable private archive recovery is pending the archive workflow and fresh-clone LFS verification.
- Simulator assertions and screenshot diffs cover host SDL2 application behavior. They do not establish firmware behavior, e-ink appearance, physical refresh correctness, or device memory use. Cross-run golden baselines and tolerant region comparisons remain open.
- C3 QEMU validates firmware boot through X4 hardware discovery, not e-ink display/peripherals, BLE, Wi-Fi, or reader UI.
- Nooir cloud environment is specified, but the named reusable environment still needs editor publication and fresh-task verification. The selected task runtime is not that environment and has unrestricted outbound policy.
- The original candidate uses 92.6% of the app partition; about 7.4% remains. Memory and bounded resource budgets remain tight.
- Sync, Nearby, and plugins must be opt-in, bounded, identity/version checked, conflict-visible, atomic where persistent, and independent of BLE hardware lifecycle.

## Continuation addendum — 2026-12-03, after published checkpoint `d4588f0`

### Current source and verification boundary

- Published branch head is still `d4588f0aa6c1be23fbb9eef573eb89232ed59a31` on `codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02`. The C3 worktree is intentionally dirty and contains in-progress OTA policy/updater, archival-tool, QEMU-runner and documentation changes. Preserve those edits; no new source result is published or Actions-validated.
- Existing evidence remains: Actions `47084609396` passed 871/871 host regression, Original X4 C3 production compile, and QEMU boot to X4 hardware discovery at `17bc01b2855987d81bf96f304e2faef5424afd50`. Actions `47086844035` passed both native SDL2 X3/X4 profiles and the five-format smoke using harness commit `89d9ecb51a6153ac459c35161467117b1646dd27`. These runs precede the current uncommitted edits; SDL2 host evidence is not C3 firmware evidence.
- Local checks for the dirty tree are limited to standalone C++ policy/parser smoke programs, Python `py_compile`, the archival contract suite (4/4), and reading retained Actions artifacts. The QEMU input artifact `15710055275` passed its source-commit/merged-image checksum validation; the boot-report artifact `15708059430` passed ZIP/report checks; simulator artifact `15710196317` passed ZIP integrity plus both profiles' screenshot manifests (116 file hashes). The C3 host workflow now runs the archival contract suite before CTest, but that workflow edit has not been pushed or Actions-validated. No full CTest, production firmware compile, or Actions result is claimed for current changes.

### OTA and QEMU follow-up

`docs/integration/FOLIO_NOOIR_DEVICE_AWARE_OTA_CONTRACT_2026-12-03.md` records the shared X3/Original X4, X4 Pro, X4 Classic and Picco asset names, C3-only legacy `firmware.bin` boundary, digest/size/model/version checks, and the signed-manifest requirements. C3 source work handles target-specific selection, canonical GitHub release identity, SHA-256 and exact streamed size before boot selection. Cryptographic manifest verification is not production-enabled: signer algorithm, public trust key, rotation/revocation policy and cross-device test vectors still need release/S3/Picco owner review. No S3 or Picco source was changed.

Review of the retained QEMU report showed that the old `flash_sha256=e3d223...` was computed after QEMU had been given the writable image, while the input artifact's pre-boot image hash was `204f749...`. The C3 QEMU runner now copies the input to a unique temporary image and reports distinct pre-boot and post-boot hashes. A fake-QEMU host smoke confirmed the original 16 MiB input stayed unchanged and the output report captured both hashes. This harness edit still needs Actions validation.

### Reusable artifact archive preparation

`docs/cloud/templates/archive-folio-nooir-c3-candidate.workflow.yml` is a copy-ready, owner-review workflow template for the private archive; it is not enabled or published. It accepts full source/tooling commits plus run and artifact IDs, sizes and GitHub ZIP digests; checks workflow/run/branch/commit identity, validates exact source and tooling checkouts separately, verifies the SDK/patch and artifact contents, stages firmware/host/QEMU/SDL2 evidence, writes an outer LFS bundle with inner hashes, and checks a fresh-clone retrieval. It fetches/rebases the archive main branch and retries non-fast-forward races without force-pushing; a same-file conflict stops for owner reconciliation. `scripts/cloud/archive_folio_c3_candidate.py` consumes those parameters and refuses checkpoint overwrite. The simulator run remains separately identified from the firmware/QEMU run.

The exact retained inputs are:

| Evidence | Run / source | Artifact | Bytes | GitHub ZIP SHA-256 |
| --- | --- | ---: | ---: | --- |
| C3 firmware + host + QEMU | `47084609396` / `17bc01b2855987d81bf96f304e2faef5424afd50` | firmware `15708444852` | 45,938,868 | `5f77581e170c852f613ce46f44405c2a42a4d3767403d3f64e6d0ae5eccd0060` |
| Host regression log | same run | `15707328631` | 29,200 | `ffbc172b5312a1f0e18e85cf08bb49ea0343caaf4cdb123b0f0d94a8a78433e5` |
| QEMU merged inputs | same run | `15710055275` | 8,318,387 | `14b446d85eefc5128754715defd785204aea5f0667770f7a60b0e05787c32809` |
| QEMU boot report | same run | `15708059430` | 3,418 | `599114f938fdf5623466ff02150d7fd84b06f0fc3ce43ce3eb8e5ed48b4d8520` |
| Native SDL2 X3/X4 simulator | `47086844035` / `89d9ecb51a6153ac459c35161467117b1646dd27` | `15710196317` | 1,286,510 | `a2ea474d8a4224b7105e7c845b863ddd5729e23b276c61e2f7fbb2ec9337314b` |

The selected task runs source configuration `cecfgver_6b11e493f6a08193b3c6109a6f278c37`; environment status reports the newer published configuration `cecfgver_34586318853081938cd4d11f4ff255a8` but the running instance has no secret bindings, runtime variables or outbound identity. `NOOIR_ARCHIVE_WRITE_TOKEN` is therefore not available to the running task. A read-only `git ls-remote` probe against `toshio2011/nooir-artifact-archive` failed before authentication because the configured proxy refused the TCP connection. Git write and Git LFS write access remain unverified; no archive mutation or upload occurred. Start a task from the newer published configuration to verify the configured write secret. The separate `FOLIO_NOOIR_ARTIFACT_READ_TOKEN` is required as a private archive repository Actions secret with source repo Contents:Read and Actions:Read; the available GitHub connector does not expose secret values or secret-presence administration checks. The parameterized workflow uses its `github.token` with archive-repository Contents:Write for archive commits.

### Cloud environment requirements and remaining roadmap

The latest package comparison and proxy diagnosis are appended to `docs/cloud/FOLIO_NOOIR_1.6.8_REUSABLE_ENVIRONMENT_SPEC_2026-12-03.md`. Required pins remain Python 3.12.10, pioarduino PlatformIO Core 6.1.19, FreeInk SDK `958720659ea289ae325e83db20049d0ea844800d`, and patch SHA-256 `e30fbecc7b58f8ab250375839d06741abb3d4a4cc10fc39f2690918c11cb6fa5`. This task has Python 3.12.14, no PlatformIO, and is missing CMake, Ninja, pkg-config, SDL2 development files, Xvfb and xdotool. The proxy connection is unavailable; no installation was attempted.

The complete outstanding roadmap remains in the CrossInk checklist and Original-X4 roadmap. In particular: trusted language/resource catalogs, complete sync/Nearby, Plugin Hub/runtime, broader Dark Mode consistency, cross-format highlights and journal/heatmap integration, richer status-bar editing, large-library performance/memory measurements, TTF/OTF C3 feasibility, and physical acceptance remain open. The 871/871 regression is evidence for its exact prior source commit, not a completion marker for these items.

## Source control and publication boundaries

- Build and validation workflows are `.github/workflows/folio-nooir-1.6.8-cloud.yml` and `.github/workflows/folio-nooir-1.6.8-cloud-simulator.yml`.
- Cloud setup and simulator/QEMU harnesses live under `scripts/cloud/`.
- Build instructions and environment specification live under `docs/cloud/`.
- Do not stage or publish the existing `HANDOFF.md`, older roadmap/handoff copies, local-only candidate manifests, private images, personal books/SD fixtures, local logs, credentials, or local environment data unless separately reconciled and reviewed. This sanitized document summarizes the technical knowledge needed to continue; repository-relative technical docs remain the source of detail.
- Keep the original development branch unchanged. Use the continuation branch and reviewed checkpoints. No physical flash, stable merge, public release, S3/Mihon/Web Emulator change, or local file deletion is included.
