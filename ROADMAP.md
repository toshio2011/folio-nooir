## Latest continuation — external resources and embedded publisher fonts, 2026-12-04

S3 checkpoint `fbcba9c2bb3ada2f7f7952bbb92b39337ef81d38` integrates the C3 external language/hyphenation formats, `AssetCatalog`, `LanguageCache`, adaptive SD/PSRAM backend and per-book publisher-font store. Actions `47354386390` passed host CTest, both app-only firmware builds, and Classic SDL2. Matched app-flash savings versus `92cc0d294a27fbbdb572409d85e7b7cf8915ee53` were independently measured at 548,524 B Pro and 548,564 B Classic; app use is 86.7% for both, partition layouts unchanged. Pro firmware QEMU confirms embedded TTF rendering, per-book CFF resource lookup, cold restart and staged-file cleanup. The OpenDyslexic CFF fixture's visual output is over-spaced and clipped; do not count it as visual acceptance. A separate system CFF diagnostic rendered normally but is not a licensed acceptance fixture. Details: `docs/validation/S3_EXTERNAL_RESOURCES_PUBLISHER_FONTS_2026-12-04.md` and `docs/validation/S3_PUBLISHER_CFF_VISUAL_FOLLOWUP_2026-12-04.md`. Main evidence is archived at `folio-nooir/s3/checkpoints/2026-12-04-fbcba9c2/bundle.zip` (303,256,912 bytes; SHA-256/LFS OID `8e6a98a97baf7f5f882237275b229de6dcf6cd769df07272b95a7e296d6580b3`); fresh-clone recovery, ZIP integrity and all 229 inner hashes passed at archive recovery commit `57ddd5c3e9a97585022b39e314803d880cad907f`.

C3 read-only head `11fdb42dcb8ddabee9febeeec7370bbb60d0fe30` remains the owner of CSS discovery/catalog/preferences. It adds session sync but no publisher-family chooser UI, so S3 uses seeded `ReaderPersonalizationStore` records only to validate production per-book lookup. Coordinate the shared chooser/action and weight/style preference before claiming UI selection; do not add a parallel S3 menu or preference model. Picco staging cleanup visibility is forwarded at commit `9aa9ae2` on its existing development branch.

Next: integrate the C3 chooser when published; investigate the OpenDyslexic CFF spacing/clipping failure; add a licensed CFF fixture and guest corrupt-face/missing-glyph/mixed-script cases; validate SD/PSRAM/USB handoff and resource cache lifecycle; continue BLE, Wi-Fi, RTC, tilt, sleep/wake and display refresh checks. Preserve built-in English and offline resource behavior, unchanged partitions, exact artifacts and write safeguards. No flashing, stable merge or public release.

---

# Folio Nooir S3 roadmap — current state

## Latest continuation — publisher-font SD staging and per-device resource baseline, 2026-12-04

**Cross-workstream refresh:** C3 published CSS `@font-face` discovery and the bounded EPUB ZIP resource provider at `408572556d5828678e6df1275b5fdf5ab07176d1`; Actions `47306568342` passed C3 host regression, production firmware build and QEMU boot. S3 now imports that provider and has a bounded SD staging bridge; S3 Pro/Classic firmware builds and a current-source Pro TTF/CFF QEMU regression passed; publisher-embedded EPUB selection/rendering in firmware QEMU remains gated: the test SD settings seed did not reach the firmware settings provider, as recorded in [`docs/investigations/S3_PUBLISHER_FONT_QEMU_SETTINGS_SEED_2026-12-04.md`](docs/investigations/S3_PUBLISHER_FONT_QEMU_SETTINGS_SEED_2026-12-04.md). C3's language/CPHY pack and cache contracts are also available; their common formats remain C3-owned, and S3 adoption requires target-specific backend tests with the existing partitions. S3 bridge host suite passed 783/783; current Pro firmware build passed at 6,231,726/6,553,600 app bytes (95.1%), dedicated IRAM 16,384/16,384 and DIRAM 184,466/341,760. Classic firmware also passed at 6,228,467/6,553,600 app bytes (95.0%), dedicated IRAM 16,384/16,384 and DIRAM 183,831/341,760 (53.79%). Current Pro QEMU external TTF/CFF regression passed with 3 stale-cache rebuilds and cold restart, but had no heap samples and no publisher-embedded font fixture.

On Pro firmware source `bf3f8f6d38c9118e0240c57d8668693606cbda15`, QEMU exercised repeated external TTF/CFF family switching within one guest and cold-restart selection/reading-position restoration. Six family-setting writes validated temp state and durable promotion; seven stale-section invalidations and cache rebuilds were observed. The fixed 64-slot cache peaked at 55 entries with no eviction during this switching run; separate cache-saturation evidence remains the eviction proof. Fresh full CTest passed 752/752 on the current test source. Full scope and measurements: [`docs/validation/S3_NATIVE_FONT_FAMILY_ENDURANCE_2026-12-04.md`](docs/validation/S3_NATIVE_FONT_FAMILY_ENDURANCE_2026-12-04.md).

The S3 streamed-font source adapter has now been forward-ported to Picco's existing draft PR #4 branch and compiled in the Picco experimental firmware profile. BIN/ELF/map evidence and fresh LFS retrieval are documented in [`docs/validation/S3_PICCO_NATIVE_FONT_ADAPTER_2026-12-04.md`](docs/validation/S3_PICCO_NATIVE_FONT_ADAPTER_2026-12-04.md). C3 has now published its CSS `@font-face` discovery and ZIP-backed staged provider at `408572556d5828678e6df1275b5fdf5ab07176d1`; Actions `47306568342` passed; S3 publisher-font discovery/provider source is wired through the new SD staging adapter and host-tested. C3's shared UI-language/CPHY formats are published; S3 still embeds 319,000 B of translation data and ten hyphenation tries totaling 350,397 B in both images. The current exact application totals are Pro 6,231,726 B and Classic 6,228,467 B; these are per-target pre-optimization baselines, not claimed savings. Adopt the shared formats through S3-specific storage/PSRAM adapters and repeat each build to measure actual per-target savings. Other gates remain native fallback across wider scripts and physical PSRAM/peripheral lifecycle checks. Pro/Classic app use is now measured separately at 95.1%/95.0% with unchanged partitions; dedicated 16 KiB IRAM remains full while DIRAM is recorded separately. The exact source and results are in [`docs/validation/S3_PUBLISHER_FONT_STAGING_BRIDGE_2026-12-04.md`](docs/validation/S3_PUBLISHER_FONT_STAGING_BRIDGE_2026-12-04.md); its 97,739,766-byte evidence bundle is archived at `folio-nooir/s3/checkpoints/2026-12-04-publisher-font-f8678f7d/bundle.zip`, SHA-256 `7466c5da95e1f09eeab9f465229d358192a50d4109a6cb957fa7ba7479f86131`, fresh-clone recovery verified at archive `d0522c2`. Continue Pro/Classic hardware adapters and QEMU/SDL2/host evidence independently, and keep no-flash/no-release safeguards.

The current S3 SDK mock suites also passed BLE, Nearby Wi-Fi/ESP-NOW, SDMMC, USB MSC, RTC/PMIC, tilt/sleep-wake, frontlight and battery/power paths; the host evidence and Picco GPIO test-stub caveat are archived in [`docs/validation/S3_HARDWARE_LIFECYCLE_HOST_2026-12-04.md`](docs/validation/S3_HARDWARE_LIFECYCLE_HOST_2026-12-04.md). These mocked results do not close real-radio, storage throughput, USB ownership, PSRAM, charging or display/power acceptance. Keep those physical gates deferred and continue Cloud-compatible validation.

## S3 continuation — scalable native UI fonts and current-source family lifecycle, 2026-12-04

At S3 source checkpoint `91aa1dab7c387cf0b006d1b9fe3d9f7d15a8eea8` and regression-runner commit `77827f73a895701dfddf7eb08d6229541c696859` (successor to `ac24b935b59d10d3021664a72aa904bc36be6531`), native TTF/static OTF-CFF families can supply the 8/10/12 pt UI roles on Pro/Classic builds without `.cpfont` UI packs. UI roles skip their own bitmap glyph-cache arena; Reader caching remains bounded and unchanged. Classic SDL2 verified an installed OpenDyslexic CFF family was loaded for the UI and changed the home render; an Arabic-localized UI run emitted no missing-glyph diagnostics; and a malformed OTF was rejected, its persisted selection cleared, and the screenshot matched built-in fallback. Isolated host tests passed 733/733. A fresh isolated Pro firmware-QEMU run now selects CFF 16 pt in the guest, switches CFF→TTF→CFF, validates atomic settings promotion and section-cache rebuild, then restores family, size and reading position on cold restart. Its private LFS evidence payload is `folio-nooir/s3/validation/2026-12-04-pro-native-font-fresh-xdg/evidence.zip`, 93,022 bytes, SHA-256 `25ee6d5761a6f5b339c1111464247c8fc956985d558ffbf136ea909dbf748ff1`; fresh-clone recovery and all 12 embedded hashes passed. Exact firmware pair hashes and evidence scope are recorded in [`S3_NATIVE_UI_FONT_AND_CURRENT_SOURCE_FONT_LIFECYCLE_2026-12-04.md`](docs/validation/S3_NATIVE_UI_FONT_AND_CURRENT_SOURCE_FONT_LIFECYCLE_2026-12-04.md). Generic fallback for arbitrary Unicode is not yet proven.

The private archive stores the BIN/ELF pairs, normalized linker maps, build and regression logs, screenshots, fixtures and SHA-256 manifest at `folio-nooir/s3/checkpoints/2026-12-04-native-ui-font-91aa1dab/bundle.zip`. LFS SHA-256 `01536f5a981dca3e3262212f73875971a3ec69d7df0d70f0c9a13d45da10263e`; fresh-clone retrieval passed with all 52 embedded checksums. See [`docs/S3_ARTIFACT_ARCHIVE.md`](docs/S3_ARTIFACT_ARCHIVE.md).

Read-only coordination refresh: C3 cloud continuation is now `2557dfb5ad7678ff69584199736eb62aa6f188a4`; Picco is `8da4f6d2e8db62b67025835ce17e19ad2bc91c76`. The C3 matrix keeps common Reader settings/catalog ownership in C3 and says not to create another shared font catalog; its EPUB CSS research still leaves `@font-face` unsupported. Picco still lists publisher font rendering as pending and directs reuse of validated S3/C3 adapters. No common publisher catalog/per-book native-font contract is published yet, so S3 can proceed with native UI and streamed rendering interfaces but must wait for that shared record before wiring publisher-face semantics. No source was copied between branches.

This advances scalable UI selection but does not complete native fallback-chain validation or publisher fonts. EPUB CSS `@font-face`, a stable publisher-font catalog and per-book selection remain C3-owned contract work; S3 owns the eventual streamed-face, renderer, PSRAM and lifecycle adapter. The separate publisher integration investigation records this seam. Pro/Classic app-slot headroom remains 344,526/354,701 B; no partition change or feature removal was made. Continue deterministic mixed-script/malformed-font coverage, publisher font rendering, long-session multi-family cache use, and sleep/USB/SD resource lifecycle. Physical validation remains deferred; no flashing, stable merge, release or safeguard changes.

## S3 continuation — Classic SDL2 settings/CFF and host tests, 2026-12-04

Actions `47234768088` passed Classic SDL2 EPUB/TXT/XTC/XTCH/CBZ lifecycle, Reader 14→16 pt reflow and simulator-restart settings/position restore, static OpenDyslexic OTF/CFF rendering comparison, and CTest 732/732. Its evidence bundle was LFS archived and verified from a fresh depth-one clone: 686,761 bytes, SHA-256 `9c277dc63d3a3299a8923ed614d9a85542a2eabfde0f484bbb177c27cf0256e4`, 54 inner hashes. See [`docs/validation/S3_CLASSIC_SDL2_ACTIONS_47234768088_2026-12-04.md`](docs/validation/S3_CLASSIC_SDL2_ACTIONS_47234768088_2026-12-04.md). Evidence is host simulator/test only. Continue native UI fallback and publisher-font seams with the C3 owner, extend character/font families and lifecycle tests, and pursue Classic firmware display/input emulation without production workarounds.

## S3 continuation — current-source build and font-persistence checkpoint, 2026-12-04

**Source:** branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, firmware commit `3faf4da184ea234276bcb5a8136676b8e16daa16`, with base SDK `958720659ea289ae325e83db20049d0ea844800d` and S3 SDK `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.

The pinned Espressif32 dependency bootstrap is resolved. Its real `penv_setup.py` path uses a bare v6.1.19 archive URL; the earlier `platformio @ URL` metadata failure was an alias-only diagnostic. Isolated Python 3.12.14 resolution succeeded for 47 dependencies, and both Pro/Classic targets compiled with TLS verification and system CA trust unchanged. See `docs/S3_CLOUD_BUILD.md` and `docs/validation/S3_CURRENT_SOURCE_FONT_PERSISTENCE_2026-12-04.md` for artifact hashes, flash/RAM use, linker maps and regression provenance.

Current Pro firmware QEMU passes settings migration and atomic primary promotion, backup recovery, truncated-temp rejection, malformed-primary recovery, 14→16 pt UI reflow, OpenDyslexic CFF → DejaVuSans TTF → OpenDyslexic CFF family switching, validated writes, family/size cold-restart persistence and spine/page 1/1 restore. The TTF and CFF body-page pixels differ; the saved/restored page body hashes match. Font changes invalidated and rebuilt stale section-cache parameters successfully. The `2756113f` settings failure remains historical and does not count against this current-source result.

The Classic QEMU investigation confirmed eink-qemu 0.9.2 has no X4 Classic machine. A generic `x4pro` model can confirm early Classic boot only; it has no faithful Classic screen or button input. Continue Classic SDL2, SDK host tests and mocked-device behavior. Do not change production behavior for emulator compatibility.

The earlier Pro 33-entry evidence bundle and current build/validation bundle are private-LFS milestones with fresh-clone recovery records in `docs/S3_ARTIFACT_ARCHIVE.md`. Preserve the separate source and firmware provenance. Continue embedded EPUB fonts, native UI fallback, malformed/missing glyph behavior, per-book font contracts, long-session cache/memory work, peripheral lifecycle and S3-specific updater requirements. Shared application ownership remains C3/1.6.8; coordinate reusable hardware/font resource interfaces with Picco. No physical flash, stable merge, public release or safeguard changes.

The current parser intentionally ignores CSS `@font-face`, and the S3 Reader font owner accepts one external face path per registry family. Scalable native UI loading is implemented and host-tested on Classic as recorded above; publisher font catalog/provider wiring, cache-version rules and bounded extraction/lifecycle remain open under the C3 shared contract. The C3 continuation at `3e23c6555094ef0e1a04a03f997e06576064a265` still publishes no stable embedded-font catalog or per-book native-face contract; C3 retains the CSS and preference model, while S3 can proceed with the renderer-side streamed-face adapter once that contract is defined.

- **Pro CFF firmware QEMU:** the preserved `2756113f` candidate completed 33 Reader entries/teardowns and 34 page turns in one process, switching two EPUBs and applying 16→18 pt reflow. Exit heap stayed within 197,736–198,304 B with the same 147,444 B largest block; minimum free heap varied 284 B across exit samples. The separate cache stress filled all 64 slots and rendered through 2,326 evictions on a supported 94-codepoint Latin-1 EPUB. The long session retains known old-candidate settings-save and stale-section-cache diagnostics; its font preference is not counted as durable. Reports: `docs/validation/S3_NATIVE_FONT_LONG_SESSION_33_ENTRY_2026-12-03.md`, `docs/validation/S3_NATIVE_FONT_LONG_SESSION_17_ENTRY_2026-12-03.md` and `docs/validation/S3_PRO_QEMU_NATIVE_FONT_CACHE_STRESS_2026-12-03.md`.
- **Classic firmware QEMU:** eink-qemu 0.9.2 has no Classic machine. Running Classic firmware under generic x4pro identifies the board and reaches RecentBooks, but the screen is uniform and there are no refreshes or Classic buttons. Treat as boot compatibility only; no production behavior was changed.
- **Historical TTF/CFF selection:** the older `2756113f` candidate's invalid-temp result remains valid historical evidence only. Current-source testing is recorded in the 2026-12-03 update below; it must not be replaced by or conflated with the old result.
- **Archive:** private LFS evidence preserves the Pro 17-entry/Classic probe payload and the separate Pro cache-saturation bundle. The Classic CFF evidence (`55a80a3b` / Actions `47157678226`) remains separate and unchanged. Exact payload hashes and fresh-clone retrieval records are in `docs/S3_ARTIFACT_ARCHIVE.md`.
- **Next:** continue publisher-embedded EPUB font discovery, native UI fallback, malformed/missing-glyph behavior, multiple-family/cache saturation runs, and font ownership across sleep/USB/SD. Keep Classic SDL2 coverage and hardware coexistence separate from firmware-QEMU results. C3 owns shared settings; S3 supplies hardware adapters. No physical write, stable merge or public firmware release.

## Folio Nooir S3 — active continuation, 2026-12-03

**Status: ACTIVE.** S3 continues on `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`; the exact user-designated firmware baseline remains `2756113f2ebd9e8c05cf33e817655f1883fa338f`. This handoff tracks later reviewed runner/docs commits separately from that firmware source. SDK pins and exact build evidence are in `PORT_HANDOFF.md`. The private centralized Git LFS archive contains exact/CFF pairs and validation evidence. Recent multi-book CFF/QEMU fresh-clone retrieval is verified at archive index commit `994de4754530a29b9c00edeebc81b374d6f0bd40`; see `docs/S3_ARTIFACT_ARCHIVE.md` for recovery procedures.

**Current continuation update (2026-12-03):** Pro writable QEMU SD, disposable XDG state, settings migration/temp validation/promotion, backup-only recovery, interrupted-state rejection and cold-restart settings durability are **complete**. Pro firmware QEMU also validates all five formats through page turn, exit, guest cold restart and reading-position restoration. The UI flow uses timed GT911 contact frames to open `EpubReaderMenu`, selects 16 pt, confirms EPUB reflow, and restores both the reflowed page and font preference after cold restart. The first miss was a test-script coordinate; QEMU CLI `swipe:` remains unreliable, while device-level GT911 gesture delivery works. Do not modify production gesture behavior. Reusable runner: `scripts/run_s3_pro_qemu_reader_settings.py`; evidence: `docs/investigations/S3_PRO_QEMU_READER_SETTINGS_UI.md`, archived and fresh-recovered from final private archive head `3e5439ccfc632abc33d84a1c318cb3f4c4788945`. C3 was refreshed read-only at `d4588f0aa6c1be23fbb9eef573eb89232ed59a31`; its recent 871/871 host run, Original X4 compile/QEMU boot and SDL2 five-format evidence are recorded in its handoff, with Metalio remaining C3-owned. Picco was refreshed read-only at `d42b6ebc6a92d1dae8c15c2dbbac358d38d00526`; its published findings now include five-format QEMU Reader/settings and power/rotation evidence. Reuse compatible S3 adapters after owner coordination; do not implement the Picco port here.

**Cross-workstream refresh (2026-12-04):** C3 continuation remains at `d4588f0aa6c1be23fbb9eef573eb89232ed59a31`. Picco's published branch is now `db66287840aeceec955742d924ec4025e97b09af`; its parity record retains five-format firmware-QEMU Reader/reopen evidence, cold-QEMU settings/EPUB position persistence and 15-session switch stress, with GPIO/frontlight and charging behavior explicitly physical-only. No Picco code or Metalio investigation was copied into S3. The current Pro font/persistence evidence and current-source builds are recorded above.


**Previous S3 continuation (2026-12-03):** In addition to the 7-entry Pro firmware-QEMU multi-book session, Actions `47157678226` now passes Classic SDL2 static OTF/CFF Reader discovery, text rendering, page turn and exit/reopen, alongside the five-format and Reader settings/restart suites; CTest passed 732/732. The private evidence payload is fresh-clone verified with all 52 hashes: `folio-nooir/s3/validation/2026-12-03-classic-sdl2-cff/evidence.zip` (SHA-256 `504978214a266f598615e6ce200a5e472c8163b1762a8ec65d51a5e65478ff56`). Full reports are in `docs/S3_ARTIFACT_ARCHIVE.md` and `docs/validation/S3_CLASSIC_SDL2_CFF_2026-12-03.md`. This is host simulator coverage, not firmware QEMU or physical validation. Next: embedded EPUB fonts, native UI fallback, malformed/missing-glyph handling, cache saturation/eviction, sleep/USB font ownership and peripheral coexistence. Shared settings/menu models remain C3-owned; S3 contributes hardware adapters. No physical validation or firmware update was attempted.

- [x] Pro QEMU writable SD image operations; XDG state redirected to disposable workspace paths.
- [x] Legacy settings migration with temp-file semantic validation and primary promotion.
- [x] Backup-only recovery from `settings.json.bak`.
- [x] Cold-restart persistence and byte-identical settings verification.
- [x] Pro firmware-QEMU reader lifecycles and page-position restoration for EPUB, TXT, XTC, XTCH and CBZ.
- [x] Guest rejection of truncated temporary settings, preservation of valid primary, and malformed-primary fallback to valid backup.
- [x] Pro UI font-size change through Reader Menu → Text Settings; reflowed reading position and 16 pt preference survive cold restart.
- [x] Classic SDL2 UI font-size change, preference persistence, and simulator restart parity.

1. **Shared persistence integration:** integrated the exact C3-owned correction `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5` as S3 commit `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`. Persistence serializes the unfiltered shared model catalog while device UIs/web views apply capability filtering. Pro QEMU migration/promotion, backup-only recovery, cold restart, all five format position restorations, and UI 14→16 pt preference and reflow persistence are complete. Guest recovery covers truncated temp rejection and malformed-primary/valid-backup fallback. Do not duplicate shared serializer or persistence code. Continue with native typography and memory/performance validation; Classic SDL2 UI/restart coverage is complete at the host-simulator level.
2. **Typography:** keep `.cpfont` and built-in fallbacks; advance TTF/static OTF-CFF, publisher EPUB fonts, UI fallback, scalable sizes, bounded glyph caching, Dark Mode/Text Darkness and cold/warm/memory measurements. Classic static OTF/CFF is now host-tested in SDL2; its firmware-QEMU and physical behavior remain open.
3. **Flash and runtime memory:** the CFF Classic image has 355,485 bytes of app-slot headroom. Preserve partition layouts and existing features. Use link maps and call-context review before any optimization; measure internal heap/largest block, PSRAM and page-turn costs before taking additional footprint.
4. **Simulation:** `.github/workflows/s3-cloud-validation.yml` runs Classic Reader lifecycle under Xvfb and CTest. Actions `47059049283` passed 732/732 CTest checks and Classic host SDL2 button/menu smoke plus EPUB/TXT/XTC/XTCH/CBZ page turns and exit/reopen. Pro firmware QEMU validates settings recovery, five-format position restore and UI 14→16 pt reflow/font-setting/position persistence after restart. Add Classic settings/restart, native-font lifecycle, repeated-session and physical hardware evidence. Label host SDL2, ESP32 firmware QEMU and physical device results separately.
5. **Hardware adapters:** continue reusable Pro/Classic S3 touch/gestures/sliders/context actions/live preview/lighting, Classic physical buttons/tilt, BLE/USB/Wi-Fi/Nearby/SDMMC coexistence, PSRAM use, power and device-specific recovery. Coordinate interfaces with the Picco owner once that branch provides reviewable integration requests. Shared settings, menus, persistence, sync and plugins remain C3-owned.
6. **Cloud and archives:** the active network policy is unrestricted/enforced and TLS verification remains enabled; no restricted-egress trial established a complete safe allowlist. Read-only review of draft revision 22 found pinned secure S3 Pro/Classic setup and QEMU downloads, but no isolated Picco checkout/profile. `docs/S3_CLOUD_ENVIRONMENT_SPEC.md` records a reusable five-device-family setup with explicit Pro/Classic/Picco outputs, XDG isolation, verified downloads and archive requirements. The shared draft and published configuration were not modified; owner review/publication is required before any shared-config change. Every new archive bundle must pass the staged Git LFS pointer verifier and fresh-checkout recovery.

No physical flashing, stable merge, public firmware release or firmware-write safeguard changes are part of this roadmap.

---

## Folio Nooir S3 — Codex Cloud continuation, 2026-12-02

**Status: ACTIVE; Cloud handoff prepared.** The exact remote Nooir branch and S3 SDK gitlink are recorded in PORT_HANDOFF.md and docs/S3_CLOUD_BUILD.md. No local builds were resumed.

1. Start Cloud from the exact published checkpoint commit; initialize both SDK submodules and verify the base SDK and S3 SDK gitlink hashes before building.
2. In Linux, install pioarduino 6.2.0.post1 and semantic-version 2.10.0 into an isolated Python 3.12 environment. Build the Pro and Classic BLE experimental profiles separately. Keep both firmware-write safeguard flags. Preserve every prior local candidate.
3. Record new BIN/ELF hashes, build logs, app/IRAM/DIRAM/internal heap/PSRAM metrics and build source identity. A new Classic pair is still needed; its last local attempt failed from local disk exhaustion before firmware output.
4. Do not repeat Pro QEMU Reader tests without a source change. Candidate-06 already passed first/next-page TTF rendering and Reader exit. Reconcile its settings-fixture and missing-TOC serial messages before using those paths as clean persistence evidence.
5. Continue static OTF validation, EPUB publisher fonts, UI fallback and shared settings integration. Keep Pro touch components compatible with the common 1.6.8 ReaderSettingsDrawerModel; do not build a parallel settings system. Classic remains button-only.
6. Continue bounded PSRAM and BLE/USB/Wi-Fi/SDMMC/sleep coexistence work. Keep physical hardware, recovery, deep sleep/wake, frontlight/touch/buttons, Classic firmware execution and performance on actual hardware explicitly open.
# CrossPoint Reader Roadmap

## Folio Nooir S3 continuation — 2026-12-02

**Status: ACTIVE.** Candidate-03 adds the FreeInk native-font loader to the existing S3 SD font and Reader lifecycle, and adds a reserve-checked internal retry when a bounded PSRAM glyph workspace allocation loses a race. The BLE-enabled Pro and Classic builds succeeded under pinned PlatformIO Core 6.2.0.post1; focused policy/raster tests passed 9/9. Candidate-03 BIN/ELF pairs are app-only and not runtime-validated. See `PORT_HANDOFF.md` and `PORT_SOURCE_DELTA.json` for hashes, build logs, memory use, and source hashes.

1. Exercise TTF/static OTF loading with a known redistributable font on a disposable virtual SD. Verify family discovery, invalid-font rejection, cpfont/built-in fallback, Reader close/reopen, and owner release. Measure cold/warm rendering and internal/PSRAM free, largest, minimum, and stack metrics; none are yet known at runtime.
2. Inspect linker map attribution for the 100% IRAM report and preserve the 6.25 MiB app-slot margin. Review target-specific static memory before adding new features.
3. Coordinate Pro drawer input/rendering adapters with the shared 1.6.8 `ReaderSettingsDrawerModel` after its owner stabilizes the API. Do not duplicate the settings model, action IDs, persistence, or common Reader menu. Classic remains touchless.
4. Continue BLE/USB MSC/Wi-Fi/SDMMC/read/sleep lifecycle work with focused tests. Do not repeat the completed QEMU/SDL2 checkpoints; candidate-03 has not been run in either simulator.
5. Keep firmware-write safeguards and app-only labels. Hardware bring-up requires exact-model backup and independently validated recovery followed by separate approval.

---

## Combined X4 stabilization pass — 2026-10-09

- Stats return now releases the retained RecentBooks local book/string copy at
  the explicit child boundary and restores it once from the in-memory
  persistent store before the parent shelf render. This targets the topology
  pin without rebuilding RecentBooks during ordinary browsing.
- Settings BLE uses an explicit lifecycle state/epoch. A render queue is no
  longer treated as continuous Settings pressure, so a connected notification
  cannot cause the idle connect/stop loop. Re-admission consumes the pending
  transition; new stops require new activity/resource events.
- Web/Transfer owns the heap exclusively for its session, suppresses BLE, and
  releases rebuildable runtime caches once on entry. Web settings streaming is
  fixed-buffer/two-pass and guarded by a Web-only memory floor.

No timers, delays, polling retries, per-frame cleanup, cached-page cleanup, or
normal RecentBooks rebuild loop was added. The unchanged BLE floors,
BLE-OFF behavior, image behavior, Section semantics, XTC, and sleep boundary
remain protected. Physical X4 validation is still required.

## X4 COM audit repair gate — 2026-10-09

The current implementation has three bounded, event-driven repairs:

- Reader may release the already-proven global SD-font Reader caches once,
  only after failed normal BLE-return cleanup and only when cold/incomplete
  section or heavy image/scratch work armed the tier. Cached page turns do not
  trigger it.
- Stable Settings may release only the built-in compressed-font page/hot
  buffers once after a BluetoothSettings return. The observed `99.6/34.8 KB`
  case must still be checked physically against the unchanged floors.
- ReadingStats releases its snapshot before child destruction, then the safe
  shared built-in font scratch, and logs the child-destroyed and parent-resume
  boundaries. The retained RecentBooks local copy is now restored once after
  Stats child destruction; no normal shelf rebuild is introduced.

The X4 log does not show monotonic heap erosion caused by repeated NimBLE
stop/start on image misses, so that behavior remains unchanged. Wi-Fi's
low-memory Settings case remains deferred because no stale child owner was
proven. Validation requires one offline `gh_release` build, artifact checks,
and physical tests for next-chapter image reading, stable Settings, Stats to
RecentBooks, cached turns, Reader exit, Wi-Fi, and BLE-OFF.

The final offline `gh_release` build completed successfully at 61,396 bytes
static RAM and 5,804,659 bytes linked flash. Physical X4 validation remains
the release gate.

## Focused BLE stabilization pass — 2026-10-09

The next physical validation gate is now narrowly defined:

- Settings returns from BluetoothSettings through a render-complete, event-driven
  BLE admission path; no timer, polling, or duplicate start is allowed.
- An empty `EpubReaderActivity::cachedBookmarks` vector may release its reserved
  16-entry capacity once at BLE-return quiescence, with a single admission recheck.
- RecentBooks transition diagnostics must show whether the outgoing rebuildable
  book vector release improves heap topology before Reader construction. No normal
  shelf cache purge is permitted.

The fragmented Reader case stays pending when the largest block remains below
36,852. The 98,304 free floor, 36,852 largest-block floor, 40-row scratch,
image/PXC behavior, Section semantics, Web settings, Reader-exit cleanup, and XTC
activity-specific policy are protected. Release validation still requires the
focused source checks, one `gh_release` build, artifact hashes/sizes, and physical
acceptance on clean EPUB, fragmented RecentBooks-to-Reader, ten-plus cached turns,
images, Reader exit, and BLE OFF.

## Uncached section post-persist release — 2026-10-08

After uncached section persistence, release builder-only state before BLE
return admission; cached page behavior must remain unchanged. Section-local
parser/Expat state, build scratch, page LUT, build strings, and temporary HTML
ownership end with the committed section build. The newly explicit release
boundary also drops empty shared CSS hash-bucket capacity only after the
section build context has been destroyed. Current page/Section state, live CSS
rules, images, font caches, reusable scratch, BLE floors, and one-shot return
behavior remain protected. Physical acceptance still requires a measurable
post-persist gain and a clean cached-page regression check.

## BLE return polish — 2026-10-08

Protect the restored canonical 1.6.3 ImageBlock/PXC pipeline while completing
the narrow BLE lifecycle fix. A connected, enabled BLE session may be stopped
for heavy Reader work and must return automatically once the Reader is
quiescent and the unchanged 98,304 / 36,852 admission floors pass.

The new return cleanup is one-shot and event-driven per BLE-return event. It
follows the existing normal idle disposable-font cleanup and runs only after
failed admission. Its safe, audited candidates are UI-fallback font glyph
arenas and empty CSS parser bucket capacity. Current page/section ownership,
EPUB/source state, image replay/cache semantics, and 40-row renderer scratch
are preserved. There is no per-page reclaim, timer, polling, delay hack, or
repeated retry; a failed return remains pending quietly until BLE lifecycle
state creates a fresh return event. Logs report free-heap and largest-block
gains separately. The scratch is intentionally retained because lazy
recreation would make connected cached turns allocate again.

BLE-OFF remains the normal Nooir path with no return state or BLE thresholds.
Reader exit recovery, duplicate-connect joining, one-shot BluetoothSettings
deferral, Sleep, and Web remain separate validations.

## Regression restoration pass — 2026-10-08

Restore the known-good EPUB image behavior before any further BLE optimization:
Roosevelt images worked before BLE coexistence changes, so ImageBlock/PXC
strictness is not an accepted compatibility fix. The canonical historical PXC
flow is restored, while committed figure/full-page/CSS work remains responsible
only for destination geometry, page ownership, and caption layout. BLE connect
ownership and BluetoothSettings admission are kept at the lifecycle boundary;
the repeated render-deferral log is now one-shot/event-driven. The latest
on-demand glyph path is reverted to the prior normal prewarm behavior. Reader
exit recovery, 40-row scratch, BLE-OFF inertness, unchanged floors, and Web
settings streaming remain protected. Physical Roosevelt and BLE validation are
still release gates.

## Stabilization correction — 2026-10-08

The latest physical candidate proved the BLE-connected cached-render reclaim
experiment was a regression: repeated `reader_cached_reclaim` records freed
zero bytes and still caused deferred BLE stops/reconnect churn. That experiment
is reverted while the accepted cached-page behavior, 40-row scratch,
Reader-exit recovery, sleep cleanup, event-driven admission, and 98,304 / 36,852
floors remain frozen.

Current release blockers are the on-device BLE toggle needing Home navigation,
Roosevelt placeholders with no PXC diagnostics reaching the physical failure,
and the Web Transfer/browser Settings hard reset. The correction pass adds
quiescent BluetoothSettings admission, in-flight connect deduplication,
top-level EPUB image placeholder reasons, bounded Web thumbnail negative
caching, and route-level Web heap/client diagnostics. No release claim is made
until the exact new binary is physically tested.

This roadmap describes how CrossPoint is moving through the tighter scope defined in [SCOPE.md](SCOPE.md). It is
intentionally phased: Phase 0 closed out the commitments already in flight before locking down to the stricter
"fill gaps the stock firmware leaves" delineator.

Phases are sequential. We do not start the next phase until the prior one is wrapped or explicitly carried over.

---

## Phase 0 - Close Out Legacy Scope Items — **COMPLETE**

**Goal:** Land the work that was already in motion under the prior, broader scope so contributors are not left
hanging, and so we enter the stricter phases with a clean slate.

**Landed in Phase 0:**

* **RTL support PRs.** The in-flight right-to-left work was reviewed, iterated, and merged.
* **Dictionary PR.** The offline dictionary lookup work was reviewed and merged.
* **Bookmarks** feature. First-class navigation markers in EPUBs.
* ~~**Transparent sleep screens.**~~ Shelved; not picked back up under the stricter phases.

Phase 0 is closed. The tighter scope in [SCOPE.md](SCOPE.md) is now fully enforced. "But it was on the old roadmap"
is not a valid argument for accepting a PR.

---

## Phase 1 - Consolidation, Footprint, and Multi-Device Support — **IN PROGRESS**

**Goal:** Reduce memory and flash usage, clean up the codebase, and land the SDK / HAL generalization work so
CrossPoint runs cleanly on ESP32-based e-reader hardware beyond Xteink (X3 / X4), including ESP32-S3 class devices.

**Focus areas:**

* DRAM and heap fragmentation reduction across the reader core.
* Flash footprint reduction (dead code, redundant strings, oversized tables).
* Refactors that tighten the HAL / SDK boundary.
* Pluggable per-device SDK layers (display, input, storage, battery) and per-device build configuration without
  forking the reader core.
* Documentation for adding a new ESP32 e-reader target.
* E-ink driver refinement (ghosting, partial update behavior).

**Closed during this phase:** new themes built into firmware, new external network connectors (sync engines, cloud
storage, remote file access).

---

## Phase 2 - Languages, Fonts, and Themes

**Goal:** With the codebase smaller and portable, make reading great in every language: multi-language support,
better font support with custom fonts, UI translations, and themes loaded from the SD card instead of consuming
flash.

**Focus areas:**

* Multi-language reading support (underserved languages, complex script support where realistic on ESP32 hardware).
* Better font support and custom fonts.
* UI languages and localization.
* Moving themes off-firmware to SD-loaded assets (see SCOPE.md Section 6).
* **Moving hyphenation files off-firmware.** Hyphenation rules vary per language and the files are large (German
  alone is ~200KB). Today these eat flash budget that should be available for the reader core. The plan is to build
  a downloader analogous to the existing font downloader and store the dictionaries on SD / SPIFFS, loading on
  demand. This unlocks better hyphenation for long-word languages (German, Finnish, Norwegian, etc.) without paying
  the flash cost up front.

This phase depends on Phase 1 cleanup landing first; otherwise we generalize a moving target.

---

## Out of Roadmap

The following are explicitly *not* on the roadmap. They may live in other CrossPoint forks; they will not be picked
up here:

* Interactive apps (games, calculators, notepads).
* Writing / authoring tools.
* Active connectivity features (RSS, news, browsers).
* PDF rendering as a first-class format.

See [SCOPE.md](SCOPE.md) for the full rationale.

---

## How This Roadmap Changes

* Phase boundaries are decided by maintainers, not by individual PRs.
* If a phase needs to be extended or an item carried over, that is documented here with a short note.
* Proposals for new phases or reordering should go through a Discussion first.

---

## Folio Nooir 1.6.4 release-candidate checkpoint — 2026-10-07

The current `reconstruct/folio-nooir-1.6.4` checkpoint carries the integrated
P0 Web UI / Transfer ownership and memory fixes, the corrected Reader BLE
lifecycle, bounded P1 EPUB work, and only the two approved P2 carryovers. The
full engineering record, preservation boundaries, build measurements, and
physical-evidence status are in
[`PROJECT_CONTEXT.md`](PROJECT_CONTEXT.md#164-release-candidate-checkpoint--2026-10-07).

The release candidate is version 1.6.4 with a successful build: `firmware.bin`
is 5,803,184 bytes, the app slot is 5,789,035 / 6,553,600 bytes (88.3%), and
static RAM is 60,996 / 327,680 bytes (18.6%). Web UI physical validation has
passed; final BLE physical validation for this exact binary remains the release
gate.

Near-term order:

1. Validate cached page retention, heavy-section temporary BLE drop/recovery,
   post-Transfer BLE return, and largest-block behavior on the exact RC.
2. If no blocker appears, release 1.6.4 quickly without expanding scope.
3. Keep the remaining safe CrossInk/parser carryovers, regression/torture
   suite, BLE controller UX/support, deterministic builds, CBZ improvements,
   formal X3 validation, and later X4 Pro/Classic work for 1.6.5 or later.

### Stabilization continuation — 2026-10-08

The final 1.6.4 candidate remains gated by physical validation. The safe
checkpoint is `d9af683b6f9758c479fefe43aaecc0460c0b5803`; the local reconstructed
checkout is authoritative for edits and builds. The cached-page BLE retention
fix is physically confirmed and must remain: normal cached page turns do not
tear down a connected BLE host.

Remaining release work is deliberately narrow: replace the per-render 8 KB
grayscale scratch allocation with reader-session renderer scratch reserved
during BLE-off heavy setup; release it before Reader section/EPUB teardown;
preserve wanted/pending BLE re-admission and the unchanged 98,304 / 36,852
admission floors; verify BLE OFF behaves as BLE-less firmware; and finish the
WebServer reset investigation without removing Web UI functionality. The
matching panic ELF currently symbolicates only to idle/wait framework code, so
the WebServer reset cause is not declared proven from the partial register set.

No 1.6.4 release should be tagged or pushed until the exact final binary passes
the physical cached-page, heavy-section, pending-admission, BLE-OFF, Transfer,
Settings, Reading Stats, thumbnail, and upload checks.

### Second stabilization candidate — 2026-10-08

Physical RC evidence showed that the reusable 8 KiB Reader scratch removed the
old grayscale OOM and improved largest-block recovery to about 57 KiB, but its
session-long lifetime left idle Reader at about 97,756 bytes free, below the
98,304-byte BLE floor. The candidate now uses 40-row strips (derived from the
existing `displayWidthBytes * rows` loop) for roughly 4 KiB retained scratch;
the floors remain 98,304 / 36,852 and cached-page BLE retention remains in
scope.

The duplicate post-connected `connect_start` is under audit. Source currently
requires the host auto-reconnect path to observe a live disconnected,
non-connecting, non-scanning state, so no connection lifecycle rewrite is
approved without a log proving a redundant request. Sleep overlay PNG behavior
is unchanged; new diagnostics expose the fixed decoder object size and
+capability-specific heap limits because failures occurred near 108 KiB total
+free / 57 KiB generic largest.

### Third stabilization candidate — 2026-10-08

Physical evidence now separates the successful 40-row scratch change from a
remaining ownership bug. BLE can reconnect in Reader initially, but repeated
BLE-connected page turns damage heap shape. After BLE stop, Reader idle, and
full Reader exit, the largest block can remain exactly about 30,708 bytes
through section, EPUB, disposable-font, and activity teardown; RecentBooks
then remains around 90–94 KiB free / 30,708 largest instead of the clean
approximately 103 KiB / 65.5 KiB baseline. The 59,456-byte sleep-PNG failure
is consequently a fragmentation symptom.

The source-level fix releases Reader-built SdCardFont advance, kern/ligature,
and mini caches at the Reader boundary, after normal activity-owned teardown,
and also releases shared ImageBlock/render scratch. Font registrations and
coverage remain rebuildable. This is the leading pinning owner, but exact
physical attribution to the 30,708-byte block remains pending targeted logs.
NimBLE end/deinit already performs client deletion and controller teardown, so
BLE is not rewritten or its floors changed. The candidate remains gated on
physical Reader-exit recovery and the full release checklist.

### Fourth stabilization candidate — 2026-10-08

Implement and physically validate a bounded BLE-connected Reader render policy.
The trigger is local to enabled/running BLE plus cached/light page rendering;
healthy headroom leaves all caches untouched. Marginal headroom reclaims only
the residual pixel replay slot, old page-local footnote/highlight vectors, and
rebuildable SD-font glyph arenas before rechecking. Persistent Section/layout,
EPUB, CSS, current-page, stable-page, and essential font state are preserved.
If the recheck remains unsafe, defer to the existing event-driven BLE stop and
retry. BLE-OFF behavior and the 98,304 / 36,852 cold floors remain unchanged.

Treat Roosevelt image placeholders as an invalid/stale PXC recovery issue until
hardware proves otherwise. Keep the historical PXC v1 layout compatible, reject
bad geometry or non-exact payload length, remove invalid files, recover the
source EPUB item, decode immediately, promote a validated temporary cache, and
avoid retry storms. The focused PXC policy tests cover valid geometry, header
geometry, one-pixel tolerance, short payload, and trailing payload; the target
still needs physical `img_9_13` / `img_9_14` confirmation.

### Targeted stabilization continuation — 2026-10-08

The latest physical evidence makes transient cached-render pressure the Reader
priority: BLE-connected cached rendering reached minimum free heap 1,128 bytes
and later 704 bytes, while quiescent idle recovered to about 29 KiB free /
26 KiB largest. The candidate also confirms direct BLE connection inside
BluetoothSettings, but duplicate `connect_start` remains. Roosevelt reaches
the generic ImageBlock decision for `OEBPS/image_rsrc587.jpg`, cache present,
464x287 geometry; replay/draw is still unproven. `/api/settings` begins near
34.7 KiB free / 22.5 KiB largest and resets before completion.

This pass narrows Reader pressure by skipping only BLE-connected cached-page
font scan/prewarm; BLE-OFF remains the original path. It fixes connection
ownership before async notification, adds exact PXC replay/draw diagnostics and
exact geometry validation, and changes settings GET to bounded direct streaming
with heap/stack/client stage logs. Preserve Reader-exit recovery, 40-row
scratch, BLE floors 98,304 / 36,852, BLE-OFF inertness, the 24-entry/five-minute
thumbnail cache, and all proven P0/P1/P2 fixes. One offline `gh_release` build
is required after checks; hardware validation is still the release gate.

### Focused memory follow-up — 2026-10-09

Reader paragraph advance-workspace sizing/failure memoization and Web-exclusive
server/Wi-Fi teardown diagnostics are in the 1.6.4 stabilization candidate.
`GET /api/settings` uses direct descriptor serialization and a Web-only
20 KiB / 8 KiB admission floor. No steady-state font purge or BLE-navigation
redesign is included. One offline `gh_release` build is required; physical
Reader topology, Web Settings repetition, and Web-exit heap recovery remain
acceptance gates.

The Web-exclusive activity now also suppresses ActivityManager's recurring SD
UI-font loader until Web teardown and replacement UI entry complete. Settings
POST applies dynamic sleep/font selections directly rather than rebuilding
font descriptor vectors on each save.

Final offline `gh_release` build succeeded on 2026-10-09: RAM 61,396 / 327,680
bytes (18.7%), flash 5,814,185 / 6,553,600 bytes (88.7%). This is compile/link
validation only; the physical acceptance gates above remain open.

### Latest physical follow-up — 2026-10-09

Prioritize a usable Stats/Calendar return: reconstruct RecentBooks' released
in-memory shelf copy once, force a real resumed frame, and admit BLE only after
that frame is on screen. The previous freeze was a nested render-lock restore
plus stale snapshot framebuffer reuse.

Bound Web Settings transport by synchronous 256-byte socket writes and stop on
a short write; retain the Web-specific memory guard. Web teardown now closes
the active HTTP client and verifies STA/AP netif destruction before the shelf
is reconstructed. The ESP-NETIF/TCP-IP core remains process-lifetime and the
physical post-Web heap deficit is still an acceptance risk; do not force an
unsupported global deinit.

Retain SDCF mini arenas through normal cached rendering, use explicit retry
generations for failed font allocations, and remove per-scope shrink/rebuild
churn. Detach the Reader-only coverage owner at Reader exit while preserving
separate shelf UI fallback sizes. Keep the five-page section lookahead; use
`SCT build_wait` to distinguish intentional reader-window pauses from heap
deferrals. Final `gh_release` build and physical checks remain mandatory; no
release-readiness claim follows from compilation alone.

### Clock and hard heap-boundary continuation — 2026-10-12

The user selected one-shot clock sync on every station Wi-Fi session. NTP and
valid Weather timestamps update the same UTC epoch; Weather's location offset
is presentation/date metadata, not a second clock. The old visible clock
opt-out is retired while its stored setting and compatibility API key remain.
NTP is deduplicated per Wi-Fi session, has no periodic service after the
bounded attempt, and never turns Wi-Fi on by itself.

Sleep entry now releases rebuildable renderer/SD-font/ImageBlock cache owners
and the reusable Reader grayscale strip before custom PNG allocation. Reader
exit also releases the selected Reader-size coverage owner and session caches.
The shared Reader strip is 40 rows (about 4 KiB on X4) at both reservation
and use. Source inspection supports these ownership boundaries; physical
largest-block recovery is still unverified.

Cold BLE floors remain 98,304 / 36,852. BLE-OFF is kept inert, including
defensive Web/sleep stop calls when no host exists. The local ELF SHA
`43e31f8d…` does not match panic prefix `b27d8dfff`, and no matching ELF is
available, so exact Web panic symbolication/root cause is unresolved. One
offline `gh_release` build and the full physical acceptance list remain gates;
this is not release-ready based on source/build checks alone.

The successful 2026-10-12 `gh_release` build used RAM 61,428 / 327,680
(18.7%) and app-slot space 5,820,533 / 6,553,600 (88.8%). BIN SHA256
`2A4C06489D1F8CC3782DC2F2FA3A706DB6EC0F56426D8DCD13271FF436370E78`;
ELF SHA256 `259744C6D47D412E95BB208EEDC5DADFA7E599984944A739010BED1D63728F2C`;
MAP SHA256 `A7D8FB12E81FB516213EC1DCB1C4067A760337333873BFDD8173A0B724C95F1A`.
This supersedes the preceding build-pending note only; physical X4 acceptance
is still required, and the Web reset root cause is not proven.

### Resumed P0 source work — 2026-10-12 (one new build pending)

Safe checkpoint is still `d9af683b6f9758c479fefe43aaecc0460c0b5803`; the
existing dirty candidate must be preserved. Cached-page BLE coexistence is a
physical success and the unconditional page/input teardown stays removed.

Source changes in this continuation:

- Settings navigation includes direct BLE NavNext/NavPrevious edges and the
  PageForward/PageBack aliases. `selectedSettingIndex == 0` is the tab-bar
  focus sentinel; positive indices focus rows. Held tab-changing callbacks now
  run only with tab focus, because ButtonNavigator suppresses the matching
  release after a continuous move. Confirm/Back and popup routing remain on
  their existing paths; X4 must verify BLE row movement and popup behavior.
- Reader BLE return performs a single Level-2 release of the reusable 8,000 B
  grayscale strip only after Level 1 misses admission at quiescence, then
  immediately rechecks unchanged 98,304 / 36,852 floors. The strip is rebuilt
  through the existing BLE-stop preflight before grayscale work.
- Admission diagnostics distinguish queued/in-flight render work from a
  static “render” label. Reader exit still releases section, EPUB, scratch,
  image render cache, session font state, and the Reader-only font owner.
- Sleep also releases the separately owned interface-font glyph/layout cache
  before custom PNG decode, retaining font coverage and UI functionality.
- 8 pt font coverage now logs allocation/free pointers only at load/unload
  boundaries. The 34,804 largest-block cause remains unproven pending physical
  pointer/heap correlation; the 2,064 B total is not treated as proof.
- Settings JSON remains bounded and keeps the complete no-query API, but now
  has a per-response transport headroom budget. The browser fetches sequential
  pages and retries smaller pages on preflight 503. Network write diagnostics
  report accepted (not ACKed) bytes and before/after heap; queue depth is not
  exposed.

The `259744c6d` Web panic prefix exactly matches the old local candidate ELF.
The bundled Windows `addr2line` executable cannot launch (`Illegal System DLL
Relocation`), but pyelftools resolved exact DWARF rows: MEPC `0x40389af6` ->
`esp_cpu_wait_for_intr`, `cpu.c:64`; RA `0x40389ae6` -> the same function,
`cpu.c:57`; MTVAL `0x4038e3b0` -> `prvIdleTask`, `tasks.c:4576`; saved PC
`0x4038c1e0` -> `esp_restart_noos`, `system_internal.c:115`. The idle-task
path includes deleted-task cleanup and its idle hook calls the CPU wait
function. The panic reason/full backtrace is absent, so the exception class
and application/Web root cause remain unproven. Web route/Stats/Transfer,
BLE-OFF, largest-block, sleep PNG, and calendar acceptance remain physical
gates. Preserve the unified UTC clock path: one NTP attempt per already-active
Wi-Fi session regardless of the old auto-clock opt-out, never start Wi-Fi just
for time and never poll periodically. Run checks and one final `gh_release`
build only; do not flash, commit, or push.

#### Final `gh_release` build — 2026-10-12

The build succeeded (Python 3.12, UTF-8 mode): BIN 5,837,552 B,
SHA256 `32B4BDC1F41031F77FFAE5793B9A037FCC253A573A8D960289F3E81EA578DA92`;
ELF 81,633,764 B, SHA256
`254771284DC92529245C470ADBEB5111690504691B53A873A60A4AE70DD373B3`;
MAP 22,076,112 B, SHA256
`CCBA54009D157B4F11611963D9B7C4A25AB0BE0558121C2E30A17D2B7333B561`.
Static DRAM: 61,428/327,680 B; app slot: 5,823,409/6,553,600 B (88.9%).
The map/symbol table confirms linked NimBLE and BleKeyboardHost. Offline host
tests could not run (no CMake/CTest/compiler); Settings JS syntax and
`git diff --check` passed. No flash/commit/push. Physical X4 validation remains
required; this is not release-ready.


## 2026-12-01 continuation checkpoint — native font and touch

The pinned local PlatformIO Core 6.2.0.post1 wrapper is restored and verified; semantic_version is available in its Python environment. Use `<prior-local-archive>` and its pinned local package home. Do not use the separate <separate-legacy-platformio-installation> Core 6.1.19 identity for reproducible builds.

Native font work now bridges FreeInk RasterFont glyph rasterization, metrics, coverage, kerning and ligatures into EpdFont/GfxRenderer using caller-owned bounded scratch. Focused host tests passed 3/3; no ESP32-S3 build yet. Continue with font discovery/opening and reader/UI selection, then actual Pro/Classic firmware builds when integration is complete. Preserve cpfont and fallback.

Pro drawer interaction remains blocked on availability of the shared 1.6.8 ReaderSettingsDrawerModel. Keep S3 touch classification device-specific and do not create a duplicate menu model. See PORT_HANDOFF.md for source/test/artifact identities and exact limits.

## 2026-12-02 Cloud and cross-device continuation

**Status: ACTIVE.** The exact S3 checkpoint `2756113f2ebd9e8c05cf33e817655f1883fa338f` built both BLE experimental profiles under pinned Python/PlatformIO/SDK inputs. Pro QEMU validated TTF loading and malformed-font fallback. A separate CFF-enabled Pro probe passed static OTF rendering. CFF is now an intentional S3-only profile define; rebuild both targets and measure the final profile before accepting the integrated milestone.

The cross-device evidence matrix is in [`docs/S3_C3_FEATURE_PARITY.md`](docs/S3_C3_FEATURE_PARITY.md). Persistent firmware hashes/runtime evidence are in [`PORT_HANDOFF.md`](PORT_HANDOFF.md); settings migration diagnosis is in [`docs/investigations/S3_QEMU_SETTINGS_MIGRATION.md`](docs/investigations/S3_QEMU_SETTINGS_MIGRATION.md). C3/1.6.8 owns shared models, settings/persistence, reader actions, per-book overrides, presets and user-facing flows. S3 owns hardware-specific rendering/input/storage/memory/connectivity adapters. Keep branches independent.

1. Compile Pro and Classic with CFF enabled; compare flash, DIRAM/IRAM, internal heap and PSRAM against the preserved checkpoint and CFF probe.
2. Extend Pro QEMU coverage for production-shaped persistent settings, restart/reopen, TTF/OTF, malformed fallback, glyph cache and memory; determine whether the current migration write error is fixture-only or production.
3. Establish Classic SDL2 cloud coverage using physical-button semantics. Keep Pro QEMU and Classic SDL2 evidence distinct.
4. Integrate publisher-embedded fonts, UI fallback, Dark Mode, Text Darkness and touch/drawer adapters through the shared 1.6.8 contracts.
5. Preserve Classic button navigation and tilt-page-turn capability. Continue BLE/USB/Wi-Fi/SDMMC/PSRAM/power coexistence, write-guard and recovery checks.
6. Continue Nooir-preserving CrossInk/CrossPoint compatibility for sync/Nearby and plugin infrastructure in bounded opt-in slices.
7. Narrow network egress only after observing package/SDK/simulator hosts and passing a fresh restricted-policy build with TLS verification enabled.

No stable merge, public release or physical flashing is part of this checkpoint.

## 2026-12-04 — publisher font provider bridge and external resource follow-up

The C3 publisher-font provider is now validated by its owner at
`408572556d5828678e6df1275b5fdf5ab07176d1` (Actions `47306568342`: host
regression, production firmware compilation and QEMU boot). S3 has imported
the exact C3 catalog/discovery/ZIP stream contract and added a bounded SD
staging bridge into `S3NativeFontSource`. Focused CTest passes 31/31, including
an actual SDK TTF rendered through the streamed source, integrity abort,
identity invalidation and cold-restart orphan cleanup. The shared family ID
field persists in the S3 settings profile. C3 still owns the per-book store and
font-selection UI contract; S3 has not duplicated them. Pro and Classic builds,
firmware-QEMU embedded-font fixtures, and Picco forward-port remain pending in
this checkpoint. See [`docs/validation/S3_PUBLISHER_FONT_STAGING_BRIDGE_2026-12-04.md`](docs/validation/S3_PUBLISHER_FONT_STAGING_BRIDGE_2026-12-04.md).

C3's external language/CPHY resource optimization reports 322,838 bytes saved
and approximately 88% application flash. S3 continues to compile its current
translations and serialized Hypher tries. Do not project the C3 savings onto
Pro or Classic. Implement the same resource formats/cache architecture with
offline fallback, then compare separate exact-source Pro and Classic maps and
BIN sizes before accepting any savings. No partition change is planned.

## 2026-12-03 — durable artifacts and cross-device continuation

**Current S3 profile checkpoint:** `e0f24c22fdf4ce9199f43bb400f16065dac80909`, based on firmware baseline `2756113f2ebd9e8c05cf33e817655f1883fa338f`. The exact checkpoint and CFF pairs are durably stored in private Git LFS repository `toshio2011/nooir-artifact-archive`, path `folio-nooir/s3/checkpoints/2026-12-03-2756113f/bundle.zip`. Archive index commit `dc6364a2a6c18f4ec4c8b7bc3802880b83ed12dc`; LFS object and outer ZIP SHA-256 `329b7c9f9bdc3be66b9ec7538f907d810c3c9cbe40bc158831e42be759b93e55` (183,887,976 bytes). Fresh checkout retrieval, ZIP integrity, and 61 checkpoint plus 16 CFF embedded checksums passed on 2026-12-03. See [`docs/S3_ARTIFACT_ARCHIVE.md`](docs/S3_ARTIFACT_ARCHIVE.md) for recovery and future retention policy. No firmware was uploaded to the public source repository.

The C3 shared-application continuation was inspected read-only at `c4690e38f89ab4fd4ccdb9fba6bfa398901510c8`; its inherited successful 859/859 regression and C3 compilation are evidence from source `45a9f2cb44059e44e075a058a75ed2241d22b3bc`, and the C3 handoff reports later 866/866 host checks. This latest ref's handoff/roadmap does not publish the ongoing Metalio investigation results. Do not duplicate that work. Its shared Reader, settings, persistence, library and action systems remain C3-owned. The cross-device matrix is refreshed in `docs/S3_C3_FEATURE_PARITY.md`; C3 implementation or host coverage does not prove S3 firmware/emulator/physical behavior.

### Active independent S3 work

1. **Native typography:** exact-checkpoint Pro TTF and malformed-font fallback pass QEMU; the separate static CFF Pro candidate passes OTF render/page-turn/exit/reopen; Classic SDL2 static OTF/CFF discovery, text rendering, page-turn and exit/reopen now pass. Publisher EPUB fonts, UI fallback, end-to-end scalable controls, malformed/missing-glyph handling, full Dark Mode/Text Darkness, bounded-cache stress, PSRAM attribution, Classic firmware QEMU and physical rendering remain open. `.cpfont` and built-in fallback stay available.
2. **Flash/memory:** CFF Classic reports 94.6% app flash with 355,485 bytes remaining. CFF adds 64,352 bytes on Classic and 64,520 bytes on Pro while linker static RAM, DIRAM and dedicated IRAM are unchanged. Attribution resolved the 100% line: 15,356 bytes `.text` plus 1,028 vector bytes fill the dedicated 16 KiB IRAM region, while another 84,787 bytes `.text` is charged to the 341,760-byte DIRAM region. The largest dedicated-IRAM symbols are ESP-IDF flash/heap/sleep/backtrace/GPIO/IPC/clock routines; no code was moved. See `docs/validation/S3_MEMORY_ATTRIBUTION_2026-12-03.md`. Keep optimizing only with call-context review and same-target measurements; preserve partitions and existing functionality.
3. **Settings durability:** the production UI-filtered serializer defect was corrected by the C3-owned fix `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5`, integrated into S3 commit `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`. Pro QEMU legacy migration, temp verification, primary promotion, backup-only recovery and cold restart are **complete**. Malformed/interrupted guest-state recovery and five-format reading-position persistence are complete. Reader/font preference UI persistence remains open. S3 must not fork shared persistence.
4. **Simulators:** `.github/workflows/s3-cloud-validation.yml` provides CTest and Classic SDL2 runner coverage. Actions `47035220774` passed 732/732 checks and Classic SDL2 EPUB/TXT/XTC/XTCH/CBZ entry, page turn, exit and reopen. Pro QEMU settings durability and all five format page-position lifecycles pass; add Reader menu changes, visual checks and runtime memory/performance. Distinguish host simulation, ESP firmware QEMU and physical validation.
5. **Hardware:** continue Pro touch/gestures/sliders/lighting and Reader adapter work, Classic button/tilt capability, BLE/USB/Wi-Fi/Nearby/SDMMC coexistence, PSRAM and power. Retain firmware-write guards and never flash as part of cloud validation.
6. **Cloud configuration:** the active published policy is unrestricted/enforced with TLS verification enabled. This Cloud instance has no sudo/root, CMake or SDL2 development tools. Update the reusable draft to continue S3 firmware setup when optional system packages are unavailable and use Actions for CTest/SDL2; it requires user review/publication. Restrict egress only after a fresh restricted-policy build validates all required hosts.

The 2026-12-03 targeted regressions passed: FreeInk font/CFF 42/42 plus two 7/7 option suites, raster adapter 3/3, artifact contract 5/5, and firmware-write safeguard 1/1. A broader audit of all 61 Python contract files passed 50 and failed 11; failures include stale cross-branch source/API assumptions and path-dependent checks and remain individually untriaged. Full CTest and Classic SDL2 are unavailable in the current image; Actions run `47029144961` supplied 725/725 host tests and a Classic button/menu smoke. Durable evidence is in the private archive. The reusable setup draft was refreshed and remains inactive until reviewed and published.

No physical device was flashed. No stable merge or public firmware release was performed. Continue using Nooir as the unified X3/Original X4/X4 Pro/X4 Classic foundation, with shared 1.6.8 application ownership on C3 and S3-specific adapters on this branch.
# 2026-12-03 S3 milestone — Classic SDL2 CFF

- Accepted host milestone: Classic SDL2 loaded the OpenDyslexic static OTF/CFF family, rendered a body-text page with different pixels from built-in fonts, turned a page, and exited/reopened Reader twice. Actions run `47157678226` passed; CTest 732/732, Classic five-format lifecycle, and button Reader settings/restart validation also passed.
- This is host simulation only. Classic firmware QEMU, physical rendering, malformed/missing-glyph fallback, embedded EPUB fonts, UI fallback, long-session cache bounds, PSRAM/lifecycle measurements and sleep/USB ownership remain open.
- Sanitized logs, reports and screenshots are preserved in the private LFS archive: `folio-nooir/s3/validation/2026-12-03-classic-sdl2-cff/evidence.zip`, SHA-256 `504978214a266f598615e6ce200a5e472c8163b1762a8ec65d51a5e65478ff56`; fresh-clone retrieval and all 52 embedded hashes passed.
- The isolated CFF test profile does not alter the normal Classic profile or device functionality. Detailed provenance and evidence: `docs/validation/S3_CLASSIC_SDL2_CFF_2026-12-03.md`.
- Continue with embedded EPUB fonts, native UI fallback and font lifecycle tests; preserve C3 ownership of common reader settings and coordinate adapters with Picco. Keep flash/IRAM headroom and firmware-write guards in view.
## S3 continuation — owned streamed font-source seam, 2026-12-04

At source commit `1fbdf4dbfe81a16262f2b1fe439c680da43b1063`, `S3NativeFontFamily` accepts an owned, bounded random-access `S3NativeFontSource`; the current SD-backed font path now uses this interface without copying a full font into RAM. The exact Pro/Classic BIN/ELF pairs compiled with the pinned toolchain; the rebuilt Pro image passed a fresh-XDG CFF→TTF→CFF QEMU run and cold-restart position/settings validation. The new generic source overload is compiled but has not yet been exercised through a publisher EPUB provider. The integration does not implement CSS parsing or per-book catalog/preferences. C3 owns those common models; its latest read-only continuation `3e23c6555094ef0e1a04a03f997e06576064a265` still publishes no stable embedded-font contract. Exact build hashes, headroom, test limits and archive reference are in [`S3_STREAMED_FONT_SOURCE_ADAPTER_2026-12-04.md`](docs/validation/S3_STREAMED_FONT_SOURCE_ADAPTER_2026-12-04.md).
