# Folio Nooir Project Context

## Five-workstream coordination review — 2026-12-06, 10:38 MYT

This supersedes older status snapshots, not historical test evidence. GitHub branch heads, PR state, selected Actions conclusions and published reports were checked read-only. Running task state, actual binary/LFS retrieval and physical devices were not independently tested.

- **A / Master:** unified integration head `e65f82e450bb37fa45f23ce67966d46de041074d`. Bounded Reader settings PR #9 merged into experimental integration, not stable. Dedicated Actions 47594652913 (source c3a72cd; same product tree as PR head per PR), 47594658241 (dc058301) independently observed successful. Four firmware profiles compile, covering five devices; X3/X4 SDL2 and C3 QEMU boot passed. Earlier 1005/1005 host evidence belongs to 90f28064, not this merge. PR #6 remains older draft, avoid duplicate intake. Global legacy settings migration, common runtime measurements, F-1 CSS weight/style face resolver and cross-script fallback, per-device physical/recovery acceptance remain open. Generic GCC15 LanguageCache array-bounds, broad formatting/cppcheck and guarded artifact issues are distinct from dedicated gates. See [PR #9](https://github.com/toshio2011/folio-nooir/pull/9), integration QUEUE/PROGRESS; reconcile stale rows before intake.
- **B / C3:** continuation head `13ec6a5103ba819690e6c80f69c19031da567e13`; separate validated C3 implementation 411c16681164cac1b65a1e2fb045aafb655c65fd per integration queue: Actions 47488488061 independently successful, reported 997/997 host, 5,881,007/6,553,600 B app flash, 69,532/327,680 B static RAM; SDL2 five-format reported passed. Metalio source-level review completed in published adoption matrix; no upstream code/assets copied; no new physical BLE controller compatibility claim. UI PR #7 open/non-draft at `91b5adb1dde9b4745c0116a82970b477feac882f`: exact Actions 47591154869 successful, four native simulator profiles and visual checks; Bookish 1/5/10/20-book Light/Dark matrix, reader drawer geometry/categories, selected states, Pro/Picco touch/long-press/frontlight shortcuts. Screenshot artifact 15962988482. PR body reports visual review; physical acceptance and master intake remain open. Generic CI red; do not infer universal simulator/physical coverage (Classic not in this PR's gallery).
- **C / S3:** branch head `84e7fa3d205f79eeb6800a1b1cebe6dc209a33c9`. Latest exact firmware source 3e1181254cd303731ecba682eb79f4f449a0ae5b, Actions 47595787321 independently successful; reported 837/837, paired builds and Classic SDL2. Held-touch lock neutral-frame fix and IMU failed-standby retry (6/6 fault tests) now implemented. Earlier Pro/Classic ~86.7% flash after external resource savings, no partition changes. Shared chooser and CFF corrected rendering, zero out-of-range draws, cold restart and stage cleanup passed (Classic chooser host-only, Pro seeded FamilyId guest). PR #5 documentation intake open; do not mistake it for merged source. F-1 shared face selection/fallback, actual hardware touch/tilt/power/display and USB/SD/radio acceptance open. Latest archive bundle 74,429,536 B indexed but fresh recovery pending due workspace capacity. See docs/S3_1.6.8_PROGRESS.md and archive index.
- **D / Picco:** branch/PR #4 head `ca80e784af93741186ada71d8ff000aeb18bc9e3`, draft. Firmware source 252247372df0533414053eed6e4b36321d090ae5, Actions 47564205080 independently successful; PR reports both independent 33-session TTF/CFF endurance runs passed (each 66 renders, 132 heap snapshots), publisher smoke and identity passed. Do not repeat accepted endurance absent relevant code changes. Resource adapter regression e30b55ff reported passes for install, injected sync failure retaining old pack, source removal, offline cold-process read and no live handles. Latest commit models exclusive MSC ownership; exact new-head CI confirmation not established. Archive CLI/LFS unavailable in current Picco runtime, physical handoff/recovery/write safeguards remain open. Shared static-analysis findings remain separate.
- **E / Website:** repo toshio2011/nooir-website branch codex/nooir-tools-parity head `9ff44acc8c713674a8454830e68355377d9bc270`. Published progress reports 135/135 Vitest and build; strict Android/Robolectric 19/19; X3 CBZ and X4 XTCH settings-driven landscape output 0 differing pixels, all five profile definitions shared with Hub. Optimized compression remains experimental, compression-only CBZ test preserves member bytes. WebKit 47598121992 reported 6/7 (CBZ page-context destruction; EPUB now passes), signed logs/traces inaccessible HTTP403, local WebKit CDN forbidden, environment publication/HTTP preview portal pending. No real phone acceptance, live companion calls, resource/firmware writes or public deployment. Secure identity/transport, signing, recovery contracts remain open; keep write controls gated.
- **Private archive:** observed head `4c063b384d7289d75773c798d92e50ac0ad5ae71`. New S3 archive records include 3e118125 exact-source bundle (fresh retrieval pending), be2357a0 held-touch correction (fresh recovery + 12 hashes reported), matching-build CFF 53aec5ce (169 hashes reported). Earlier C3, cross-device and Picco entries exist; do not repeat December 3 claim that no C3 entry exists. Coordinator inspected index only, not LFS payloads. Preserve history and staged-pointer/recovery requirements.
- **Local retirement:** no fresh local report inspected in this review; retain previously documented preservation/deletion gates and do not assume current free space or deletion authorization. Other projects have independent readiness tracking.
- Next: Master review/intake PR #7 and #5 and reconcile PR #4 with current integration baseline; complete F-1 contract and exact-source four-profile runtime regressions, resolve generic CI gates, continue independent hardware adapter/resource/website validation, then consolidated physical acceptance and release decision. No stable merge/release/flash authorized. Progress is substantial but not yet testing/release-ready as a unified candidate; no percentage estimate.

---

## Master coordination checkpoint — 2026-12-03 (Malaysia time)

This is the main coordinator's cross-workstream handover, not a new implementation roadmap. It supersedes older statements below about the active development location, current workstream ownership and device targets; historical engineering evidence remains intact. The coordination branch is documentation-only and must not be used as a firmware build/release baseline. Re-fetch each owning branch before resuming; a recorded commit is an observation, not a claim that a running task has stopped.

### Subsequent S3 five-format and persistence checkpoint — 2026-12-03

This supersedes earlier open S3 five-format and guest recovery gates below. Published S3 head independently verified at [ee628d4a](https://github.com/toshio2011/folio-nooir/commit/ee628d4a81d916453cbe3c8b65c5d2244b8ea0f4), documentation and archive record. See [PORT_HANDOFF.md](https://github.com/toshio2011/folio-nooir/blob/ee628d4a81d916453cbe3c8b65c5d2244b8ea0f4/PORT_HANDOFF.md).

- [Actions 47059049283](https://github.com/toshio2011/folio-nooir/actions/runs/47059049283) independently verified successful at `8b4d218603f4a09bdf76560d3a2af0b7f3aace0c`: CTest and Classic SDL2 jobs passed, including disposable XDG state setup, button/menu and five-format reader lifecycle. Published handoff records 732/732 CTest. Do not attribute a fresh firmware compile to this host-only CI run.
- Pro five-format guest validation uses eink-qemu 0.9.2, runner source `b3abc55c796ed64bd7efa778b4e445eb3aa4b869`, and actual matching Pro BIN/ELF from firmware source `30fd6f7b34f2aa8b58824ede5247d751c3b668dc` (BIN SHA-256 `19372ec04c272b4ccfebcb3c8326c454147bb57a48d247e5772ae9586d7cb5ea`). EPUB/TXT/XTC/XTCH/CBZ entry, page turn, exit, cold restart on same disposable FAT32 card, reopen from RecentBooks and page-2 restoration reported passing. Four formats full-screen match; CBZ stable reader-body crop match excluding changing prefetch banner/footer. Reusable runner scripts/run_s3_pro_qemu_reader_formats.py. Settings migration, validated temp promotion, truncated-temp rejection, malformed-primary fallback to valid backup, backup-only recovery and cold restart passed per handoff. Filesystem-state recovery does not prove arbitrary physical power-cut durability. No physical validation.
- Archive index independently confirms Actions checkpoint at archive commit `566dfc089bbbe25c99719d462f83b69db4d85e93`; CI evidence ZIP 429,458 bytes, SHA-256/LFS OID `22c323aa3707f5a931349c3301a77e5be2d06d2d6aa8b99e60466e9fac527354`, 33 inner hashes; separate Pro five-format evidence ZIP 451,236 bytes, SHA-256/LFS OID `1246b86ca1d06c7877a1c500d3929735eae89c441e8095c1d23bb980fa2f37ad`, 119 inner hashes, indexed at archive commit `318e1e85e88b50b33b4ac1d7dd0b7e5b59f51b2b`. Agent reports fresh-clone LFS retrieval, outer checksums, ZIP integrity and embedded checksums passed. Coordinator has not independently downloaded payloads. Prior settings evidence remains separately preserved.
- Reader menu font-size change via Pro touch remains open: top-edge swipe did not reach EpubReaderMenu; diagnose input coordinates/orientation, event delivery and actual gesture contract, avoid production gesture changes without demonstrated defect. Then validate UI-driven font setting persistence, reflow and reading anchor through cold restart.
- Next S3 priorities: publisher-embedded EPUB fonts, native UI fallback, scalable sizes, CFF runtime (including Classic host coverage), bounded PSRAM glyph cache/lifecycle and malformed fonts; flash/IRAM/internal heap/PSRAM and coexistence measurements; Pro touch/frontlight, Classic buttons/tilt, SDMMC/USB/radio/refresh/power integration. Existing paired firmware at 30fd6f7b uses Pro 94.7% and Classic 94.6% app slots, both report 100% dedicated IRAM; distinguish linker regions and runtime headroom, do not change partition sizes or remove features merely for capacity. Reuse common S3 contracts for Picco, C3 owns shared app/settings and Metalio investigation.
- Cloud setup draft pinned to tested 8b4d2186 with TLS-verified QEMU downloads and regression commands, pending owner review/publication; no shared Cloud configuration change authorized. No flash, stable merge, public firmware release or weakening of write safeguards. Proposed S3 continuation not yet confirmed delivered.

### Subsequent S3 Pro Reader settings UI checkpoint — 2026-12-03

Supersedes the earlier open Pro touch/Reader font preference gate; physical validation remains open. Published S3 branch head independently observed at `94b6720e9d63852365335f59cfd172c0ca52a28f`. See [investigation](https://github.com/toshio2011/folio-nooir/blob/94b6720e9d63852365335f59cfd172c0ca52a28f/docs/investigations/S3_PRO_QEMU_READER_SETTINGS_UI.md), handoff, roadmap, parity matrix and Cloud environment specification.

- Reusable scripts/run_s3_pro_qemu_reader_settings.py exercised exact Pro BIN/ELF from firmware source `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`, test checkout `ee628d4a81d916453cbe3c8b65c5d2244b8ea0f4`. Timed GT911 contact frames opened EpubReaderMenu; CLI swipe limitation and initial stale screenshot timing were identified, not a reproduced firmware gesture defect. No production gesture change. Reader Options/Text Settings changed 14 to 16 pt, reflowed EPUB, retained reading position; cold restart on same virtual SD restored matching page and setting screen hashes, persisted fontSize: 2, portrait and touch controls enabled. Validated temp promotion/save logs recorded. This is QEMU guest evidence, not physical touch acceptance.
- Fixture-specific QEMU samples: first open 5151 ms, cached turn 2111 ms, font-size reflow 2107 ms, restart render 2097 ms; steady-state free internal heap 182,708 B, largest block 139,252 B, minimum 166,532 B; reflow largest block 131,060–139,252 B; teardown free internal heap 192,480 to 198,476 B. Not distributions or physical measurements. PSRAM free/largest block, repeated-session fragmentation and radio/storage coexistence remain unmeasured. Existing 30fd paired firmware app headroom Pro 346,262 B / Classic 356,465 B; dedicated 16 KiB IRAM region full, not entire IRAM/DIRAM region. Prior attribution primarily ESP-IDF routines; no partition enlargement or function moves.
- Private archive head `3e5439ccfc632abc33d84a1c318cb3f4c4788945` independently observed; published Pro Reader settings evidence README/index entry exists. Handoff reports staged pointer verification, fresh-clone LFS retrieval of 277,079-byte payload, outer SHA-256, ZIP integrity and all 39 inner hashes passed; concurrent Picco upload reconciled without force. Coordinator has not downloaded payload. Archive index still says LFS/fresh-clone verification pending: reconcile stale index status against reported recovery evidence without rewriting history.
- Cloud draft revision 22 read-only review covers Pro/Classic but lacks separate Picco checkout/profile; no verified restricted-egress allowlist. Current unrestricted enforced network policy and TLS verification unchanged. Common specification needs owner review, isolated device checkouts/build profiles/outputs, pinned dependencies and download hashes, disposable XDG state. No shared environment changes or publication authorized.
- Next S3 gates: Classic button-driven font/settings change and persisted restart (SDL2 host evidence), publisher-embedded fonts, UI fallback and scalable sizes, TTF/CFF lifecycle, malformed glyph/font recovery, per-book preferences and bounded PSRAM cache, repeated memory/performance and hardware/coexistence tests. Coordinate shared application with C3 and reusable S3 interfaces with Picco. No new physical flash, stable merge or release.
- Cross-workstream observations: S3 handoff reports C3 head baa32163 Actions 47064814843 failed SDL2 navigation/format assertion; later coordinator read-only check sees C3 `1195050a488e93a4df1d3d6ce959146d01b858b2`, push runs 47067404039/47067404103 in progress. Picco handoff cites 309f7874 Actions 47064865830 passed firmware/host, full guest five-format and changed-setting cold restart still open; later coordinator sees Picco `1ab8958624ad66411a522a39316b9253f0f76c0a`, run 47066245910 in progress. Private archive index includes Picco CBZ touch-fix checkpoint 0fd524b0; detailed acceptance deferred to Picco owner's milestone report. Do not duplicate C3 troubleshooting or Metalio investigation, or infer newer success from historical runs.

### Four-workstream morning review — 2026-12-05

C3 head f24e51d139480205dbf4baf8cc59aba653de8d4b: exact Actions47409039322 host/firmware/QEMU and47409039227 SDL2 completed success; host982 registered, zero failures per log. Production app5860215/6553600 B (89.4%, free693385 B), static RAM69524/327680 (21.2%), BIN5874368 B; separate QEMU build app5868555 not production. Since198e4f7 published bounded CrossPoint progress feed ff9e0509, per-reader identity424ddb88, opt-in reset-aware stats a897cff1, reading sessions11fdb42d, bounded Nearby book transfer92275edf, independent stats action6e91b15d with BLE restore67a77be5, consent-based Nearby position e4a6a832, bounded stats snapshots4082f9c1 and sharing activity81b522c3, ACK delivery/retry5365c116/f24e51d1. Source activities/policies/tests present; no real peer-to-peer interoperability or physical radio claim. Published checklist still stale (connectivity marked pending); request current completion matrix with implementation/host/guest/physical gates, remaining clippings/full file/folder sync, Plugin Hub, release UX, library/journal/BLE/runtime measurements and shared publisher chooser. No claim all remaining work complete.

S3 head69c12d0c47de2bff33660dbd9d1d297af0044033 Actions47364673545 host/Classic SDL2/Pro+Classic firmware all passed. Exact external-resource sourcefbcba9c2 run47354386390 report: Pro app5683202/6553600 B86.7% vs6231726 saving548524; Classic5679903 B86.7% vs6228467 saving548564; static RAM101484/101324, dedicated IRAM16KiB fully allocated, partitions unchanged. Shared language/CPHY/SD-PSRAM architecture integrated. S3 per-book ReaderPersonalizationStore now authoritative, Pro embedded TTF normal layout, CFF load/per-book restore/staging cleanup passed but OpenDyslexic severe spacing/clipping1336 GFX Outside range messages; separate Nimbus CFF diagnostic normal but not formal licensed acceptance fixture. No guest heap samples, no shared UI chooser yet. Classic host evidence separate. Follow-up visual and matched builds archival reported in docs/validation/S3_EXTERNAL_RESOURCES_PUBLISHER_FONTS_2026-12-04.md and S3_PUBLISHER_CFF_VISUAL_FOLLOWUP_2026-12-04.md; independent LFS retrieval not performed. Need common C3 chooser and broader visual, lifecycle, convergence testing.

Picco draft PR4 headcd679975ad7e438d5277e5f600151d9c2b61aaec. Exact matrix47370531227 failed: Pro/Classic firmware and Picco SDL2 passed; Picco production compile app5728910/15138816 B37.8%, basic QEMU15 entries/exits and30 distinct button/touch pairs passed; publisher-font staging guest returned1 and both independent native TTF/CFF endurance guests returned1; failure stage now guest, not previous directory-creation error. Pro and Classic SDL2 in Picco branch both zero EPUB Reader entries/exits, not same as passing standalone S3 branch. Generic47370531288 build and811 host tests passed; cppcheck/format still fail. PR formatting startup failures separate. Need exact guest artifact traces and current runtime/storage/credential status from Picco owner if not published; no native endurance/embedded acceptance. Stock recovery/physical gates remain.

Website head947385eafe86124a5bda4f6cd31f1cdbcf044f7f: mobile-first workflow and PWA app shell, reported49 Vitest, production/base-path builds,18 Chromium,1 PWA offline shell test with no private book caching, WebKit not run HTTP403 CDN. No Actions runs surfaced for branch; repository docs are agent-reported tests not independently executed. Inner-panel recovery callback integrated worker; recovery-thumbnail raster/coordinate and broader layouts/settings parity pending, panel controls gated. Android synthetic parity retained, desktop adapter distinct. Resource contract now references validated198e4f7a, dual firmware snapshot vs website signed manual envelope path policy; candidate bytes/official signed catalog still pending, no online install or public deployment evidenced. Owner environment publish and real iOS/Android validation open. Preserve mobile layout screenshots. No full release, no cross-device convergence or physical acceptance established. GitHub is sufficient for published state; ask agents only for unpublished blockers/evidence/local changes, not full transcript repetition.

### C3 catalog parser correction validated — 2026-12-04

Verified published continuation head 198e4f7a31742481584e4f0c8cdf2850325e514a: only AssetCatalog parser/header, contract and tests/fixture changed. Actions47336591529 exact head completed success host/production C3 firmware/QEMU boot; 931/931 and app5765219/6553600 B (88.0%, free788381 B), static RAM69212/327680 (21.1%) reported, identical prior measured usage. Exact SDL2 run47336584555 success. Static RAM not runtime heap. Website issue1 can now reference exact corrected Finnish/Portuguese catalog contract and parser. Candidate inventory verification reported; payloads unsigned/unpublished, no new compatibility or network install claim. Local HEAD7f4d3f4 and dirty dependency/SDK preserved per report, not independently inspected. Published checklist at198e4f7 is inherited from7a81bdf8; new completion matrix/update reported locally not verified published. No Sync/Nearby source included in parser-only publication. Close repeated parser work; C3 main focus Sync/Nearby and remaining roadmap while E coordinates resource hashes, signing and delivery; do not block independent work. Keep no release/flash/partition changes, preserve exact source and artifacts.

### Website Android raster parity and mobile-first workflow — 2026-12-04

Verified website branch head92a2f632bbb64a418df4c7868f03dd6ae47fcf36 and coordination report. Hub pinned b5edb302 reference, Robolectric4.14.1 native graphics API35 actual AndroidPageSource/shared Kotlin harness. Reported Android/browser synthetic grayscale raster0/384000 different pixels, alpha+dither page bytes match, panel grid order/seven frames/encoded page bytes match, whole-book difference limited to four timestamp bytes. Desktop Java2D remains99102/384000 different pixels max shade85; earlier100069 discrepancy was desktop not Android. Kotlin/JS geometry integrated into worker. Android recoverInnerPanels callback, scaled analysis thumbnails, wider layouts/settings/profiles, EPUB/PDF/CBZ and smart compression parity pending; controls stay gated. Reported48 Vitest/build/17 Chromium/4 geometry/3 Robolectric pass; coordinator verified documents not independent execution. Website issue1 reply distinguishes firmware AssetCatalog v1 from signed manual distribution envelope with revision/hash immutable paths; proposed canonical JSON+detached Ed25519 still needs joint acceptance. Exact x3/x4 1.6.8-dev only, unsigned candidate payloads unavailable for independent verification. C3 corrected Finnish/Portuguese allowlist commit and manifests/hashes requested; no production entries/install or release. 

User requested phone-friendly flow. Extend existing responsive foundation into mobile-first converter experience, retain authoritative Hub flow/settings and desktop layout: single-column input/device/output/settings/preview/queue flow, large touch targets, full-screen preview with page navigation/zoom, responsive settings sheets, safe-area/keyboard handling, accessible focus and labels, persistent queue/settings metadata and explicit mobile memory/worker cancellation handling. Test Android Chromium and iOS Safari/WebKit at realistic narrow portrait/landscape sizes, file picker/download/share fallbacks and browser background limitations; don't claim real-device acceptance from emulation. Optional installable PWA as progressive enhancement after core workflow parity, cache app shell only by default and protect local books/privacy; avoid forcing native app installation. No unsupported Web Serial flashing on mobile, no bypass of existing safety gates or public deployment. Design details are coordinator recommendations, not finalized visual specification. 

### S3 bounded publisher-font staging bridge and resource baselines — 2026-12-04

Verified S3 published documentation head 92cc0d294a27fbbdb572409d85e7b7cf8915ee53, validation report docs/validation/S3_PUBLISHER_FONT_STAGING_BRIDGE_2026-12-04.md and settings seed investigation. Exact code/build f8678f7d11a3262c12d4c1759a11f1328cf3fd19 consumes validated C3 provider40857255. S3PublisherFontStaging uses private SD temp/atomic promotion, max8MiB resource/4KiB chunk, length/sfnt/CRC checks, owning random-access source cleanup after renderer release, bounded boot orphan cleanup. S3PublisherFontSession selects saved400/normal family, fallback selected Nooir/SD face for missing CJK, detach on exit/reload size, identity face+publication generation+size+CRC. Shared epubPublisherFontFamilyId field currently profile-wide; C3 ReaderPersonalizationStore and chooser not yet integrated. Do not ship profile-wide substitute for per-book preference or introduce competing model. Reported host783/783, focused31/31, schema4/4, mock provider staged SDK TTF rendered actual native glyph and cleanup tested; Pro/Classic compile passed. Pro exact-source external SD TTF/CFF switching, two atomic saves, three cache invalidations, cold CFF16pt and position restore passed; no heap samples, no embedded EPUB font rendered. Embedded probe entered Reader but preloaded settings missing from provider, no PUBFONT Loaded; harness/SD routing unresolved. Integrate common chooser/store and supported test fixture, real embedded TTF/CFF/weight/style and fallback, per-book isolation, restart and staged cleanup, storage ownership and heap/PSRAM tests. Latest docs-head Actions47334716766 independently confirmed host/Classic SDL2 success. Earlier handoff sections stale; latest validation report supersedes.

Exact Pro app6231726/6553600 B (95.1%, free321874 B), Classic6228467 (95.0%, free325133 B). Both embed319000 B translation data and350397 B hyphenation tries (not removable total); dedicated IRAM16384/16384, DIRAM Pro184466/341760 Classic183831/341760. Pro BIN SHA256 8ed5226e8e7a03521426ae67c9dfb18283ad9ecac902de1fe331aecb62792145; Classic 3dc81b0c453655a198028e0dec9c6ab80d8a11f3ce5a75208199948d6ba47cef. Prioritize C3 external language/hyphenation adoption using unchanged-layout S3 storage/PSRAM backend, independently measure matched Pro and Classic app/IRAM/runtime budget and resource rollback/migration, retain English fallback; do not extrapolate C3 measured savings as S3 results. Picco to consume shared bridge and per-book integration, not duplicate. Private archive README verified bundle97739766 B SHA256 7466c5da95e1f09eeab9f465229d358192a50d4109a6cb957fa7ba7479f86131, reported fresh retrieval at842dd36211e293e49f1ec2503b47660c25c3e61f all26 inner hashes; coordinator inspected record not binary payload. Local-only pinned pioarduino alias bootstrap workaround reported, TLS retained, no tracked config changes; reproduce securely without broadening toolchain. No physical flash, partition changes, stable merge or release.

### C3 resource distribution candidate and catalog reconciliation — 2026-12-04

C3 agent reports reproducible local unsigned candidate nooir-resource-distribution-7a81bdf8-v2 generated from clean published source7a81bdf8a8daf028d954d07183c7755c85ecf6ac tree97085ee8ebad672fd6f439566eddacbfd9a870a7 with exporter hash recorded in inventory. Contains 30 UI YAML, nine CPHY v1 packs, 40-entry website draft including offline bundle, offline ZIP459102 B explicitly incomplete pending compatible licensed font packs, MIT and Typst Hypher notices, checksum list covers 47 other files. Candidate bytes/inventory not independently inspected or uploaded; reported reproducibility checks passed. Compatibility x3/x4 and 1.6.8-dev only; no S3/Picco compatibility claim. C3 local AssetCatalog correction aligns firmware parser's language set (Finnish instead of Portuguese; legacy Finnish route retained) with generated pack set; reported focused17/17 and diff check passed, not committed/published or production compiled yet. Preserve preexisting dependencies.lock deletion and SDK modification; no force push, no mixing unrelated changes. Verified C3 remote still7a81bdf8; 88.0% flash/931 host evidence belongs to earlier40857255, not new parser change.

Verified website issue1 open https://github.com/toshio2011/nooir-website/issues/1 with sanitized C3 proposal: website distribution envelope distinct from firmware AssetCatalog v1 wire schema; exact device IDs x3/x4 and firmware1.6.8-dev, language/hyphenation/offline-bundle categories, opaque bytes, immutable versioned URLs with content SHA256 in filenames, offline ZIP manual/browser only; native firmware streams bounded individual YAML/CPHY with source/keyset-aware validation, existing SD paths, staged rollback. C3/E must agree signed canonical metadata, trust anchors/rotation/revocation, compatibility and origin/redirect policy before production catalog entries/direct install. Do not represent SHA256 alone as publisher authentication. No need to enable Folio Nooir Issues; use website issue1 for coordination. Continue independent Sync/Nearby and remaining C3 roadmap while E reviews; E continue converter parity. Preserve candidate in approved storage with exact hashes; do not publicly upload unsigned packs or deploy without review. S3 adapters may consume common contract after independent validation. No firmware writes, partition change, stable merge or release.

### Website direct Kotlin/JS geometry reuse and raster parity gap — 2026-12-04

Verified website codex/nooir-tools-parity head 280dd96fe07b2c9d2bcf52b1a6e29092b7a5d892 and coordination/resource docs. Pinned Hub b5edb30235bdf7bb431b03434e708ee856158dbb remains authoritative. Website compiles actual Hub Kotlin panel/layout core to Kotlin/JS (scripts/build-hub-panel-engine.sh, HubPanelEngineExports.kt, generated hubPanelEngine.mjs). Four JVM/browser geometry tests and Chromium comparison reported matching synthetic panel coordinates, ordering, safe cuts, Auto Fit, Context Peek, overview and readability/crop plans. Geometry module only, not integrated end-to-end worker parity. Inspector shade scaling corrected; synthetic decoded bytes match preview. A separate 613x1017 source ->480x800 X4/XTCH raster comparison differs from Hub desktop Java2D preview in 100069/384000 pixels (26.0596%), max shade difference170. This is a failed parity gate; Android Bitmap/Canvas reference still unverified. Preserve geometry core, investigate image decode, crop/transform, resampling, alpha/color handling, rounding, grayscale/dither and actual exported pixels separately; prioritize Android reference and exact profile/settings, do not normalize differences away or enable incomplete options. Screenshots hub-panel-coordinate-parity.png and hub-raster-page-difference.png published, not independently visually inspected. Reported test:hub-parity4, test:all46 Vitest/build/15 Chromium pass; render measurement reproduces gap, not pass. Full isolated non-sparse Hub tests/run.sh reported successful at pinned commit; earlier missing desktop/cli/NooirDesktopCli.kt was sparse checkout omission, supersedes stale-reference diagnosis, no Hub code change required. Source scan reported clean, not independent audit.

Website resource catalog remains empty; Issues/Discussions disabled. C3 validated resource format contract already published at 7a81bdf8 docs/integration/FOLIO_NOOIR_RESOURCE_PACK_CONTRACT_2026-12-04.md. Coordinate via active C3/E chats or existing development PR/comments, no need to enable Issues. C3 to review website docs/RESOURCE_CATALOG_CONTRACT.md and reconcile actual AssetCatalog schema/compatibility/source/keyset/immutable URLs/authentication, deliver clean-source reproducible 30 YAML + nine CPHY packages and incomplete offline bundle for reviewed static distribution, preserve pending font coverage and unsigned status; no public deployment or direct Wi-Fi install until approved trust/transport gates. Environment draft pinned280dd96f requires owner review/publish, SSH-only no preview. Flashing locked, no writes, emulator deferred. Continue browser parity and catalog work independently. Only coordination notes changed.

### Picco full-overlay recovery and exact-head QEMU results — 2026-12-04

Agent reports fresh runtime inherits 7.9 GB overlay with zero available bytes, 18% inodes used, /workspace/scratch about 5.7 GB; local clean e80daf66 behind published 17ff0bb7, no local fetch or cleanup, Python3.12.14/SDK present but PlatformIO/SDL2/QEMU absent, archive secret binding absent. Do not repeat same-runtime restart or delete workspace/scratch wholesale. Inventory largest generated outputs read-only and classify by exact source/hash/recoverability; protect unique logs, firmware/ELF/maps, evidence, unpushed source, recovery data and personal files. Request scoped owner approval for any deletion of positively verified reproducible or independently archived duplicates; if commands remain blocked, request genuinely empty/larger workspace from environment owner. Prefer remote Actions for builds, preserve artifacts before expiry and reuse existing scoped archive credential via authorized binding, no new token. No cleanup or configuration change by coordinator.

Verified exact head17ff0bb7 draft PR4 Actions matrix47306792973 completed failure overall but Pro/Classic firmware, Pro/Picco SDL2 passed. Picco firmware job reached successful 298-step QEMU five-format 15-entry/exit lifecycle, 30 distinct button/touch capture pairs; corrected boot no longer blocked by original HalFile assertion in this run. Then failed native-font endurance harness at font-directory mkdir return3, before 33-session trials; do not infer renderer failure or endurance pass. Classic simulator compiled but EPUB expected two entries/exits got zero; diagnose exact input/ready state with logs, not speculative production changes. Generic47306793006 build and unit-tests passed, cppcheck/format failed. C3 provider40857255 run47306568342 confirmed success (see previous note), S3 owner a66084d7 still owns reusable bounded staging bridge. Coordinate Picco with S3; don't duplicate. Distinct earlier streamed-font compile8db9dade reported by agent, no new physical or current endurance claim. No firmware writes, OTA/SD updates, partition changes, merge or release.

### C3 resource savings measured and S3 publisher-provider handoff accepted — 2026-12-04

Verified S3 head a66084d72bbe0905a8fbf2faa783911c5143905e, prior documentation update d8174b16 per agent. Actions 47308234227 at b949c9d3cbb126357ce544e94b64cd46f6cf74bc passed S3 host and Classic static OTF/CFF. Latest run 47309543254 at a66084d7 passed both host and Classic SDL2, including explicit native UI font/fallback coverage step; Arabic and malformed-font recovery coverage reported by agent. No S3 firmware behavior change or new archive payload claimed. Earlier 33-entry Pro endurance evidence remains as recorded, not a new result.

C3 published docs head 7a81bdf8a8daf028d954d07183c7755c85ecf6ac. Exact integrated code 408572556d5828678e6df1275b5fdf5ab07176d1 Actions 47306568342 verified success: 931 registered host tests with no failures, production firmware and actual QEMU boot; production BIN 5779376 B SHA256 9ba772317d151843dcbc913a71fc664e9a03927e7350008b81ffc6ac4a0bca70, app 5765219/6553600 B (88.0%), free788381 B, static RAM69212/327680 (21.1%). Separate QEMU profile size5773583 not production. Resource-only comparison documented in docs/integration/FOLIO_NOOIR_RESOURCE_PACK_CONTRACT_2026-12-04.md: baseline 0637298e run47284016657 app6087959 B/BIN6102112, resource source779318a9 built with test/workflow-only harness92df462338117ad9549e41ec881e5f245e393266 run47307791365 app5765121 B/BIN5779280, net322838 B (315.27 KiB), free788479 B, same production profile/toolchain. Do not double count language generator estimates; measured combined resource change does not isolate individual contributions. Target runtime/physical latency and migration remain open, official signed catalogs/online installation gated. C3 provider validation now accepted at exact 40857255 for S3 consumption; S3 owns reusable bounded SD staging to random-access native font source and lifetime/cache invalidation, coordinate Picco forward-port. Validate stage begin/write/commit/abort, resource CRC/signature/size, publication/face/generation keys, missing/corrupt resource fallback, storage ownership, multi-face/family and cold persistence; no C3 FreeType or duplicate parser. Continue measured S3 flash/IRAM optimization by adopting same resource contracts; S3 savings not yet measured. No physical flash, partition changes, stable merge or public release.

### Picco publisher-font staging boundary and environment recovery — 2026-12-04

Verified draft PR4 latest head 17ff0bb7f198f787c8ce68d5e0e070d3e2121927; current exact-head matrix 47306792973 and generic CI 47306793006 both queued. Older c2bd21f8 runs 47305003519/47305003761 still queued. PR comment 7407345202 documents proposed shared bounded SD staging bridge between C3 sequential StagedResourceSink and S3 random-access S3NativeFontSource::readAt, native adapter forward-port 678d643885b7cf008c896f145037746cb3e99c77. S3 owner confirmation of source/cache lifetime remains pending; C3 owns discovery and preferences, S3 owns reusable staging/render adapter, Picco consumes it. Validate staged commit/abort, CRC/signature/size, publication identity + face + generation, safe bounded storage, SD ownership and invalidation without full-font heap copy. C3 615b2d95 reported 928/928 host; Linux simulator 47305376384 independently confirmed success; cloud validation 47305376473 in progress. Classic run 47303722172 at c6a99212bee5b6d797869da52f23326fe0dc6518 independently confirmed success, reported five formats/settings/restart/static CFF. Startup input 3s vs successful 5s is a plausible explanation only; missing original failure log prevents proving dropped event. No production fix on that hypothesis. Picco agent reports local command startup blocked by ENOSPC creating temporary marker and no bound archive secret/runtime vars; no new durable archive. Preserve workspace/evidence, recover in fresh authorized Cloud runtime pinned exact published checkpoint, verify storage/toolchain and existing scoped archive access, retain failed-run artifacts before expiration. No destructive cleanup of unverified files or new credentials, no configuration changes by coordinator. Avoid redundant queued jobs; do not equate queued tests with passes. No flash, OTA/SD firmware writes, partition changes, stable merge or release.

### Picco shared resource integration and pending regression — 2026-12-04

Verified draft PR4 head c2bd21f87cafe50d89378ffee694c8c4dbce0b6e. C3 resource architecture consumed from 0637298e; generic run 47299296816 at f8c634ad59b50ea6b96e66d946214f07cd0e2d26 build and unit-tests passed (780/780 per PR), strict cppcheck/clang-format failed inherited findings, Picco low severity const fix c343897a. First Picco QEMU boot failed before Reader due to closing unopened HalFile during erased SD-cache fallback; guarded close 35f8c8c and strict host mock bf0796c pending validation. Distinct identities app BIN 1f1b55458a339980aded145e08861c348ce05f12a8e2567fc121c0540c895317, ELF 9ebf1bba1d4ff73eddbe50c7134bad5b3541869855792665728d00d797aa3ebb, assembled flash 9910c6240dabf4ba45b56a291340570e602f8088fb039ee74de39777bbd274ff. Independent 33-entry DejaVuSans TTF and 33-entry OpenDyslexic CFF endurance runners prepared, not passed. Matrix 47301095343 reported three firmware builds and Pro SDL2 passed, Classic zero Reader entries unexplained; failure-only log diagnostic added, no unsupported production fix. Current runs 47305003519 and 47305003761 exact PR head queued at inspection. Agent reports Cloud secret binding absent; preserve temporary Actions evidence, recover existing scoped archive access through owner environment review/rebind, no new credential or broadened permissions, no secret values in logs. Prior durable archive unaffected; newest evidence not archived. Coordinator cannot inspect Cloud vault or execute local LFS recovery.

C3 resource contract at 779318a9 generated 30 YAML and nine CPHY packs, English-only production config confirmed; source-data savings 323454 non-English trie bytes, no linked net savings established. C3 last verified full successful run 47284016657 at 0637298e: 908/908 host, firmware/QEMU, BIN6102112 bytes, final production app6087959/6553600 (92.9%), RAM69372/327680; separate other profile app6096323 not production. Resource checkpoint 47297773302 host failure HyphenationGeneratedPackValidationTest with skipped cases and skipped firmware, SDL2 47297773297 passed. New C3 published head 615b2d954017ef736cf90bb4235a8169c9629fd9 includes docs/integration/FOLIO_NOOIR_PUBLISHER_FONT_DISCOVERY_INTERFACE_2026-12-04.md: bounded publication-local family/face catalog, CSS @font-face resolution, 64 sheets max128KiB each, 1KiB block, 12 families/24 faces/2KiB paths, 8MiB resource and 4KiB chunks, ZIP size/CRC/signature checks, staged begin/write/commit/abort provider, generation invalidation. S3 owns stream/cache/render adapter, C3 bitmap capability false. Coordinate exact source and test status before claiming integration; variable weight metadata does not certify variable font rendering. Forward-port only validated contracts; continue independent work. No physical writes, stable merge, release or partition changes.

### Workstream E published converter parity foundation — 2026-12-04

Verified public website branch codex/nooir-tools-parity at 507a1661754605bfa151e7e8083277281cca5ecc; preserved initial e3544d9e92283a8eb09475665744a06bcbf8a18d per coordination report. Pinned Hub reference b5edb30235bdf7bb431b03434e708ee856158dbb independently resolves. Reported 42 Vitest, production build, 13 Chromium pass; exact Hub-derived grayscale/page bytes and deterministic one-page XTC/XTCH files from one synthetic 8x8 input, two pixel-identical synthetic browser comparisons. This is core parity only, not complete image decoding/resampling or conversion parity. Browser worker paths prototypes, EPUB image-only rejects silent text loss, PDF.js raster only, ZIP repack not Hub smart compression, anonymous HTTPS CORS web extraction limited. Panel detection/planner/Auto Fit/Context Peek/overview/enlargement controls remain disabled until shared exact coordinate/order/render goldens. Preserve actual Hub defaults vs selected Manga preset, all supported settings and formats; no algorithm simplification. Hub tests/run.sh at pinned ref independently inspected and references desktop/cli/NooirDesktopCli.kt, reported absent; 14 separately compiled Hub detector/planner tests reported passed. Coordinate stale runner with Hub owner, use existing core sources/read-only pinned reference or isolated test harness, do not edit active Hub branches or disrupt Android/Windows release candidate. Add representative synthetic panels, raster resampling, metadata/chapter, EPUB/CBZ structure, large/invalid-file/worker-memory/cancellation evidence. Website agent reported prepublish 36-file scan no credential patterns or private filenames, synthetic blank PDF and image fixtures; not independent security audit. Screenshots exist under docs/screenshots (desktop/dark/mobile/core comparison), not visually inspected by coordinator. Environment draft requires owner publish; SSH only/no preview URL, no deployment. Manual BIN links and GitHub size/digest integrity are distinct from authenticated signed manifest; flashing locked, no writes. Same-origin Pages delivery planned, not live. Empty public/resources/catalog.v1.json and docs/RESOURCE_CATALOG_CONTRACT.md proposal awaiting C3 format/compatibility/authenticity review; align with C3 AssetCatalog rather than independently finalize envelope. For native ESP HTTPS clients CORS is not browser enforcement; test actual client transport/TLS and browser origins where applicable. Continue offline catalog scaffolding and manual downloads independently. Emulator deferred. Only master notes changed; no deployment or implementation edits by coordinator.

### S3 current-source native-font endurance and publisher seam — 2026-12-04

Verified published S3 head 37630a9053e37419a49e5d0040dc28ac0568673e, PORT_HANDOFF.md and docs/validation/S3_PRO_QEMU_LONG_SESSION_CURRENT_SOURCE_2026-12-04.md. Exact firmware checkout bf3f8f6d38c9118e0240c57d8668693606cbda15 (code baseline 4f40fb01), Pro BIN 0f4b1d170f0bfda6467e0468b9e4cccfe6f567948a590dfd77c7ebb0f08906ec, ELF 9acd1c3cc3822a889b894c4003ab2a3946a0da11b1d7b9482b7be3e70348fea0. Rebuilt Pro/Classic, host 752/752, Pro five-format and external TTF/CFF switch/reflow/cache rebuild/cold restore reported passed. App headroom 339682 B Pro, 342961 B Classic, unchanged partition; no measured safe feature-preserving reduction established yet. Current-source pair archive 98858390 bytes SHA256 ce6efc31a60417ddfc98a65a033476e003720169047389a18f9f976f0275f160, reported fresh retrieval 315 inner hashes. QEMU 0.9.2 x4pro long session used identical runner content later committed 12d6ddd69a189fad5f3504020d621a465218f5a1; 33 Reader enters/destroys, 34 page turns, one size reflow, two EPUBs one CFF family, no cold restart or crash. Exit internal free heap 197696–198276 B (580 B spread), largest block 147444 B constant, minimum internal heap 168288–168656 B; PSRAM snapshots 7253312–7669516 B, guest minimum 7189228 B; 64 KiB cache 53/64 slots peak no eviction. 68 render samples 1434/2345/5439 ms min/median/max include emulator display, not device performance. Long-session archive README verified: 3353718 B SHA256 562813f53f80ad9e828e2b9e81d3890bf7ad8f3fa94320ae969f421b69c91f01, payload commit 969ff97f9f22e3fcbafd508933892213b20615cd, index 10bc91dc439c8b0316d6fa26b72adebbae5e3a2c, reported fresh retrieval and 383 inner hashes; coordinator inspected records, not payload bytes. Earlier saturation evidence separate.

C3 head 0637298e3327a220d53c096f90d20993dfe4d904: shared bounded publisher catalog/per-book ID exists, CSS parser still lacks @font-face mapping and face-to-publication resource handles. Ask C3 to prioritize bounded CSS/OPF-relative resource discovery, weight/style resolution, stable IDs, validated read-only provider seam with malformed/oversize/missing-resource and lifecycle tests. No C3 native rasterizer or duplicated S3 parser. S3 owns stream/render/cache adapters; continue multi-family stress, fallback, cache eviction, resource-backend compilation and measured flash/IRAM optimization while seam pending, plus BLE/USB/SD/Wi-Fi/RTC/sleep work. C3 shared AssetCatalog, CPHY v1, LanguageCache, adaptive AssetCacheStorage reviewed but not S3-compiled. Coordinate resource externalization and device-appropriate cache capacities. No partition changes, flash, stable merge or release.

### Shared resource distribution and flash headroom priority — 2026-12-04

Owner agreed to official Nooir website as public resource distribution/catalog host, with manual/offline packs and eventual on-device verified Wi-Fi installation. C3 owns resource formats/generation, migration, trusted catalog schema/validation and cache behavior; E owns static delivery/download UX, no duplicate pack implementation. Existing source paths /.crossink/languages/*.yaml and /.crossink/hyphenation/hyph-XX.cphyph retained for compatibility; settings /.crosspoint/settings.json. C3 existing data partition cache (3.375 MiB SPIFFS region) separate from app slots; S3 compatible flash or SD-backed /.crosspoint/asset-cache.bin with PSRAM depending on profile. Do not change partitions, overwrite protected stock regions, or assume identical backend capacities. Verify actual C3 production English-only generator setting (defaults en); historical all-locale vs English estimate 257136 bytes is not additional proven savings. At source e6310e83, ten embedded trie arrays remain: English 26943 B; nine others total 323454 B (315.9 KiB, German 206259 B). Last documented exact C3 build b4b50b6b app 6095427/6553600, free458173 B; illustrative subtracting non-English raw arrays gives 5771973 B (88.1%) and 781627 B free, NOT measured net savings. Prioritize matched builds and migration-safe externalization, retain built-in English interface/hyphenation and available offline language support, verify licensing/accuracy/cache capacity/heap/latency/missing pack fallback; no unqualified CrossInk catalog reuse (keyset/source mismatch). Public versioned packs and offline ZIP, device compatibility/schema, authenticated metadata/hashes, atomic downloads, safe rollback and manual installation. No credentials/private archive exposed; no remote enablement until gates pass. C3 and S3 optimize flash/IRAM/runtime headroom without dropping required features; C3 native fonts remain feasibility-gated. Observed C3 head 9166ecbbf75b610809d93eddb6ee406f5889d85a; latest roadmap says 93a9c136 shared UI Dark Mode implemented with independent Reader/sleep palette, focused smoke passed, full validation not yet established by that report (47283177435/47283177497). Do not restart completed work; reconcile current branches before implementing. E repository still empty at check, source preservation priority. Owner has not sent recent continuation prompts; provide consolidated C3, S3, Picco and E instructions. No change to archive workflow, no physical flash, public release or deployment, standalone emulator deferred.

### S3/Picco shared touch convergence accepted — 2026-12-04

S3 exact built source 4f40fb0193ed28bf2a5072ae0431168207ad90ad; published documentation head bf3f8f6d38c9118e0240c57d8668693606cbda15 independently verified with docs/validation/S3_SHARED_TOUCH_POLICY_2026-12-04.md. Common ReaderTouchGesturePolicy header byte-identical to C3 32e04ef7, SHA256 220cb9953a065087b7953586cfb0115cf748abf2cfc42bc47e6f245ff298f0b1. S3 transition gate rejects contacts spanning lock state change; no competing settings model. Reported host 752/752, exact Pro/Classic firmware compile, Pro QEMU five-format lifecycle, lock inertness, simulated physical page input and cold restart restore; Classic SDL2 five-format and 14→16pt settings/reflow/restart. Pro BIN d88b94ee3f06a1a36f949cfaf92a9f17258f4394e53a81ec1d1609c2e97498cd, Classic BIN 6db71dd08970b7090502f6054f44f7d7e56479623d3c196b9013edf32132e427. Both app flash 94.8%, static RAM 30.3/30.2%, DIRAM 53.97/53.78%, dedicated IRAM 100%. Measure linker sections, runtime heaps and feature costs before increasing footprint; no partition changes.

Picco published head 1cfe07b43b1aa79d53a596e86c4d6aca0ae8c755 is workflow follow-up, not exact compiled source. Validation record at that head confirms production ancestry 6b759caa, runner 06554112, record 82b203d5, later checkpoint 23697f9e. Five-format SDL2 verifies lock inertness, GPIO6 unlock, touch page turn and swipe-down shared frontlight panel, exit/reopen. SDK touch/power and switch host checks and firmware compile reported passed. Panel dispatch FAST_REFRESH only; no physical waveform/ghosting claim. Picco app flash 5,942,742/15,138,816 (39.3%, different partition capacity), static RAM 93,216/327,680 (28.4%), DIRAM 160,298/341,760 (46.9%), dedicated IRAM 16,384/16,384 (100%). Preserve existing GPIO6 and tilt adapters. Archive README independently read at folio-nooir/s3/checkpoints/2026-12-04-touch-policy-4f40fb01: 149,587,299 bytes SHA256/OID 486a6ae9f68c2736b868ab27dd5f59a61f4209633de838c69ab6c072bf8e50de, reported fresh clone 2afe7bdd11de61ad0586ae2332c0e3265a8c2962, ZIP/outer/all 323 inner hashes passed; coordinator verified record not binary retrieval. TLS and firmware-write guards retained; no stable merge/flash/release.

Next S3 consume C3 publisher-font contract at f2c9e1d3 and coordinate actual EPUB CSS/resource provider, bounded streaming/cache and fallback; C3 owns catalog/parser/settings, S3 hardware renderer. Forward-port reviewed adapters to Picco; continue independent SDMMC/USB/BLE/Wi-Fi/sleep/RTC/tilt/power and performance validation, reconcile current parity matrix rather than restart existing features. Shared app convergence still incomplete; no new physical claims. C3 latest observed published head e6310e831c84c4900a2e460246ea8bf319563b39; prior report 905/905 cached host and BookStateStore 11/11 at filter work, workflows 47281819295/47281819480 at b0654fae2ec990f5a7d10684ab29e37caa594702 both still in progress at observation, not accepted yet. Keep existing private archive workflow unchanged pending reviewed replacement; no further permissions. Standalone Web Emulator deferred.

### Workstream E first website checkpoint — 2026-12-04

Owner supplied website agent report: Nooir-Website environment setup/start draft saved, restricted access api.github.com and cdn.playwright.dev, not published/applied. Local branch work commit e3544d9, responsive site, image and CBZ/ZIP conversion, XTC/XTCH inspection, compression-only jobs, public CORS-enabled webpage-to-EPUB, read-only device diagnostics and real flashing adapter locked pending authenticated release contract and verified device-specific install plans. Reported setup.sh and npm run test:all pass (27 unit tests, production build, six Chromium tests). Coordinator independently confirmed public toshio2011/nooir-website still empty; no remote commit or independent source/test inspection. Preserve exact source first; audit public tree for private data, secrets, third-party licenses and fixtures, publish to dedicated development branch or draft PR when repository setup permits, no public deployment/physical flash. Review/publish environment draft via owner UI; verify actual npm/dependency and browser provisioning, approved host allowlist with TLS, lockfile reproducibility. EPUB/PDF import, actual Hub manga panel detection/preview parity, manual firmware downloads remain missing. Existing image/CBZ/compression/inspection implementation needs source-level parity audit and synthetic golden fixtures against pinned Hub algorithms/settings/device profiles before calling equivalent; no independent converter redesign. Browser release-asset redirects reported blocking checksum-fetch; evaluate version-pinned same-origin public assets generated by reviewed build workflow, enforce authenticated metadata/length/digest, never expose private archive or signing material, retain ordinary manual download links separately. Private preview unavailable (SSH-only exposure); preserve screenshots and browser evidence, review deployment plan without activating public flash or Pages. No emulator work on critical path. Continue local conversions and browser tests independently of OTA gates; next coordination report should include remote source, exact tested revision, parity matrix, artifact provenance and remaining limitations.

### C3 library memory, publisher-font contract and status-bar preview — 2026-12-04

Published branch head independently verified b4b50b6b88ff3912038fca937a126c5110842bd9. Low-memory sort checkpoint d1047c51256c9e4b67af6f1dbbf8e7dbbe4c64d1 releases scratch buffers and uses deterministic allocation-free title ordering fallback instead of allocating author/series keys on every comparison. Reported 897/897, flash 92.9%, static RAM 21.2%; Actions 47270320461 firmware/QEMU/host and 47270320230 SDL2 both independently verified success. Publisher-font model initially 3fe69390 (include-path failure repaired by f2c9e1d3bb26d76095378566aaeac8b46c5b1603); fixed-capacity 12 family model, weight/style metadata, ambiguous ID rejection, publication-local per-book preference and render capability seam; no native C3 renderer, CSS extraction/native adapter still open. Reported 903/903, flash 93.0%, static RAM 21.1%; Actions 47273596872 independently verified success. Status-bar preview b4b50b6b adds bounded top/bottom sample highlighting configured slot, capability-aware clock, persisted slot order; report 903/903, SDL2 47274367668 and full host/C3 firmware/QEMU 47274367648 independently verified completed success. Latest exact memory manifest not yet independently available. Later owner-reported documentation commit 7387a747 not visible remotely at check; no claim published. Library state lookup/filter optimization in progress, not yet published. Continue native-font integration review with S3/Picco, all remaining roadmap without blocking on coordination.

Workstream E repository independently confirmed exists, owner toshio2011, public, empty at check: https://github.com/toshio2011/nooir-website. Only public, non-secret release/installer contract and documentation may be coordinated there (fixed filenames, public schema, compatibility and verification requirements); no private credentials, signing material, archive internals or restricted security details. Actual signing/key decisions remain pending authorized owner review. Agent's prior external issue posting rejected; do not retry as a workaround. User can explicitly authorize narrowly scoped sanitized handoff, or keep discussion in existing firmware integration docs while E is initialized.

Archive agent reports automatic review blocked replacement of private archive main workflow with parameterized template. Existing manual workflow remains intact. Compared metadata: existing workflow uses scoped source read secret and archive repository contents-write GitHub token, proposed template is manual dispatch and parameterized, includes non-force rebase/retry/fresh retrieval; not a complete security review. No replacement or permission expansion authorized by coordinator; obtain explicit owner approval after reviewed exact diff, validate/sanitize inputs and ensure least privilege/trusted immutable refs and no secret logging/untrusted execution. Respect automatic review, no workaround. Latest source/workflow evidence remains intact; latest 903-test candidate archive retrieval not yet confirmed. Existing 896-test archive is durable.

### C3 shared touch policy and current validation — 2026-12-04

Published C3 head 55dc458ce1605556217b88ee350be0760906f23d independently verified. Exact common touch implementation source 32e04ef75ecd7f4a1b01de27ba06718f58af4ff2; later simulator-only follow-up d8eb63a94901744beed724528a03a4614c73de34 (X3 tilt shim), roadmap documentation 55dc458c. Actions 47261669197 at 32e04ef7 verified successful host regression, production C3 build, separate QEMU-visible profile/boot smoke; 896/896 full CTest and focused policy 5/5 reported in roadmap. Actions 47263778700 at d8eb63a9 verified successful X3/X4 SDL2 five-format workflow. Do not imply C3 boot or button-only SDL2 proves S3 touch/panel behavior, or that both runs tested identical source. Published C3 source recovery/continuation no longer blocked. PR #4 comment 7401475765 independently observed; agent reports fresh private archive clone, outer SHA, ZIP and 15 inner hashes passed. Archive path check: folio-nooir/c3/checkpoints/2026-12-04-32e04ef7. Coordinator did not retrieve actual binary bytes. Reconcile archive index if stale; retain exact evidence.

Shared Reader-wide touch lock, configurable body swipe shortcuts, legacy edge menu/Home precedence, logical orientation, modal/drawer priority, same-direction coalescing and opposing-direction cancellation, physical-button precedence. Shared frontlight panel uses S3 HalFrontlight capability gate, debounced persistence during slider movement and fast partial refresh. EPUB/XTC/XTCH existing Reader menu, TXT settings drawer, CBZ view-mode menu; X3/OG X4/Classic button-only preserved. Physical buttons and Picco function switch outside touch gate for unlock. S3 owner reconcile its earlier overlapping working-tree policy against C3 authoritative common actions/settings rather than duplicate; forward-port with hardware adapters, Pro/Classic compilation/host and Pro QEMU. Picco owner integrate GPIO6/tilt/frontlight, five-format routing, lock/unlock, panel refresh; run exact candidate and archive. Physical tests consolidated later.

Roadmap confirms shared OTA selection/streaming integrity/manifest and archival tooling present, production signature verification still disabled pending agreed algorithm/key/rotation contract. Fixed names and full release-note UX remain requirements, not all accepted by this report. Continue remaining roadmap (publisher fonts/shared preferences, status-bar editor, dark UI, Home/Library polish, journal, Sync/Nearby, trusted resources/Plugin Hub, BLE, performance) with C3 headroom measurements; no new formats, no stable merge, flash or public release. Owner explicitly deferred standalone Web Emulator work; preserve draft/evidence, website Coming Soon, no emulator work on critical path.

### Workstream E scope refinement: existing MihonNooir Tools on the web — 2026-12-04

Owner wants the website tools to derive from the existing proven MihonNooir/Nooir Hub converter rather than design another independent converter. Read-only reference: toshio2011/mihon-nooir main README.md and docs/NOOIR_TOOLS_QUICK_START.md document published v1.0.22. Preserve the existing Universal Book Converter workflow: input type -> supported outputs -> device/firmware profile -> conversion settings -> preview -> queue -> save/inspect. Existing local EPUB to XTC/XTCH, CBZ/ZIP/images, manga Page/Row by Row/Panel by Panel, Auto Fit, oversized split enlargement, four rendering styles, Context Peek, cover/metadata, EPUB2/3, portable XTC/XTCH and actual finished-file inspection; PDF text+illustration or original page image modes; compression-only workflow and safe output naming; public web links/multiple links/web novels chapter analysis/selection/reorder where accessible. Confirm exact released and in-development source/contract with Hub owner before porting, do not infer every feature from documentation alone. No Mihon library/extensions/backend rewrite. Start local-file converters and actual output preview in parallel with website/installer as scoped independent work; phase heavier EPUB/PDF and compression after basic parity. Web URL extraction/novels and LAN transfer remain browser CORS/local-network/mixed-content feasibility gates; manual save/download and existing device web manager fallback, no unrestricted proxy or access-control bypass. Shared format specifications, device profiles, settings semantics, synthetic fixtures and golden output/readback tests; reuse compatible pure code via browser-target build/WASM where practical, otherwise faithful port with license notices and equivalence tests, do not assume Android/JVM code runs unchanged. Use workers, bounded streaming/file storage and cancellation; validate mobile limits, keep personal files local by default. GitHub Pages static delivery remains target. Coordinate source review read-only, no changes to active Hub branches/signing/release. Website owner should audit reusable code and report a parity matrix and implementation plan, not create a new unrelated toolkit. No new public deployment or firmware-write approval.

### Workstream E approved: official Nooir website and tools — 2026-12-04

Owner approved starting a separate official Nooir website and tools workstream now, without interrupting C3/S3/Picco, local preservation, Nooir Hub or Web Emulator. One public entry point with Home, Install Folio Nooir, Try Folio Nooir, Nooir Hub Android/Windows downloads, Supported Devices, What's New and Help/Guides. Proposed independent repository/site, GitHub Pages-compatible static build, modern lightweight responsive Nooir branding. Initial priority functional browser installer with verified device/release catalog, manual downloads, release notes, read-only diagnostics and installation/recovery guides. Reference CrossPoint tools/xteink-flasher, CrossInk installer and Espressif esptool-js; review actual licenses/attribution before adapting. No need for separate native flashing engines in Hub initially; link to official installer. Coordinate authenticated release metadata/fixed BIN names with C3; distinguish downloadable OTA app images from approved first-install plans, never assume an app BIN or chip ID alone authorizes flash offsets. Signed/verified release manifest, exact device/board/layout identity, protected partitions, checksum/readback, interruption and recovery checks, explicit user consent and fail-closed unknown/locked hardware. Browser Web Serial support, CORS-safe pinned assets, no private archive exposure or secrets in client. First build engine with mock transport, fixtures, negative-path tests and browser E2E; public install buttons only for separately approved and physically validated combinations. Existing stable C3 1.6.7 can be evaluated as initial candidate, not pre-approved for installation. S3/Picco experimental flash paths remain disabled. No firmware writes, live public flashing deployment, stable merge or release authorized by roadmap approval.

Web Emulator remains independent draft PR #3 at observed 47892b4b1025de4f6bf8e1f1e5dc682ff5c34db3. PR records build-only run 41797236085: WASM/browser/contracts/firmware hash pass; unchanged official v1.6.6 X3/X4 fails before second-stage bootloader with redistributable ROM initialization gap. Stock flat C3 ROM redistribution rights unresolved; packaging/audit skipped, Pages deployment disabled. Regular CI 41797236067 recursive checkout missing historical SDK gitlink. Pro/Classic disabled, Picco not integrated. Site should show honest Coming Soon/availability states and link only validated builds or guides. No emulator dependency on website critical path; don't copy unlicensed ROM or claim cloud QEMU implies browser boot. Nooir Hub links current verified releases, future renamed releases only when published; no app source migration or invasive integration. Reuse website catalog for future companion links, not merge repositories.

Keep 1.6.8-dev internal version and final public version undecided. Dedicated Codex task to implement E in an isolated repository/branch, build private preview and tests, report exact source, security/compatibility gates and artifact provenance. Coordinator updates PROJECT_CONTEXT.md only; repository creation/implementation/deployment to be performed by dedicated owner under explicit authorization. No need for additional PATs by default.

### S3 shared Reader touch-policy groundwork — 2026-12-04

S3 agent reports working-tree implementation based on f83a4c35; independently verified published branch still f83a4c355fbd232d8f24328f4477b63985d7c1ed and PR #4 coordination comment https://github.com/toshio2011/folio-nooir/pull/4#issuecomment-7400200021. New source not yet published or independently inspected. Reported 754/754 host tests including eight focused touch-policy cases; do not attribute them to published f83a4c35. Whole-Reader touch lock gates tap/drag/swipe/Reader modal input; physical buttons and dedicated Pro Home key retained. Renderer-logical orientation-aware swipe classifier consumes one decoded swipe per frame, preserves legacy top-edge down/menu and bottom-edge up/Home priority, classifies other up as Reader options and other down as frontlight only if capable. EPUB/XTC/XTCH use existing Reader menu; TXT typography settings; CBZ view-mode popup. Button-only profiles unchanged. User-facing persisted per-gesture settings and actual frontlight quick-panel action/model still pending C3 agreement; Picco switch wiring remains Picco-owned. C3 published head independently observed b381a4085beb35ece6cc997f72075285c4ea673f, not evidence of those contracts.

Pro build stopped before compilation at pinned PlatformIO Python environment dependency bootstrap TLS issuer validation. Preserve secure TLS, diagnose exact dependency/certificate chain and compare prior successful pinned setup; use authorized CA configuration or exact-source pinned CI if necessary, no blanket TLS bypass or shared environment modifications. Preserve reviewed working-tree changes as commit and publish or verified recoverable bundle/patch promptly, avoid repeating C3 lost-checkpoint incident. Validate Pro/Classic compile, all-format gesture/lock/modal/recovery behavior in SDL2 and Pro QEMU, held/stale input on lock/unlock and overlapping gesture priority, physical button fallbacks and no duplicate turns, performance and headroom; then forward-port reviewed common policy to Picco. C3 owns persisted preferences and common UI action/model; S3 owns input/lighting adapters; Picco owns switch mapping. Proposed default compatibility policy remains existing Nooir gestures, configurable CrossInk-like mode after shared review. Continue unrelated work while bootstrap blocked. No firmware/physical acceptance, stable merge, flash or release authorized.

### Picco tilt/switch checkpoint and shared touch UX gaps — 2026-12-04

Draft PR #4 independently observed at head e9b860fc185faba1b26a027a5fd03eaac9a58199. Persisted tilt Off/Normal/Inverted, GPIO6 switch Off/Frontlight(default)/Dark Mode/Touch Reader Controls/Tilt Page Turn, initial state baseline, reader-scoped gyro lifetime and same-direction touch/button/tilt coalescing implemented per report. Deterministic host mocks cover four orientations, stabilization, cooldown, one-shot, neutral rearm, sleep/wake. QEMU IMU only answers identity reads, no gyro injection; no physical direction/debounce/false-trigger/standby acceptance. QEMU also lacks switch GPIO and frontlight channels. Dedicated runs 47251865953 (ff40e4075e8ed726594629b7277004e114e9d972) and 47252894123 (c2f0031ee74f4f775f6631a48fde8561836c9991) independently confirmed both firmware and SDL2 jobs successful. Generic run 47251865956 at ff40e407 confirmed build/unit-tests success, cppcheck/clang-format/Test Status failure; not all-green CI. Inherited 705 cppcheck findings per PR (1 high documented PNGdec palette false positive, 3 actionable shared mediums, 701 low), format ~330 files/1823 hunks. Shared owner review without blanket suppression or unrelated reformat. Newer docs-triggered runs not independently checked.

PARITY.md and PR comment 7399028273 report shared UI gaps: current Touch Reader Controls toggle blocks page zones/top-edge menu, not all Reader touch. CrossInk has complete Reader touch lock and swipe-down anywhere frontlight / swipe-up anywhere Reader menu. C3 shared owner to coordinate common input policy/actions with S3 and Picco, not duplicate. Suggested configurable gesture policy preserving existing defaults, capability gating frontlight, gesture precedence with existing back/Home/menus/overlays, physical unlock path even when Reader touch locked, cancel pending touch edges, no duplicated turns, rotation and all-format tests, preserve physical controls. Proposed behavior awaiting implementation; not yet full parity. Picco owns GPIO6/IMU adapters; share tilt with Classic, keep Pro no-IMU capability gate, RTC controls per supported profile.

PR additionally reports earlier 25-session scripted QEMU attempt on old 0da51026 BIN completed 20 full sessions then XTC exit wait at step341 (22 entries/21 exits, 285 refreshes/287 screen updates, no guest crash), NOT a pass and predates tilt checkpoint. Archived partial bundle 320727 B SHA256 ee75c5595e666d4acacc01b84403cde719c68741f8d199a6834af3a98b1c6595 with agent-reported fresh clone/71 hashes. Preserve prior 15-session pass; reproduce/diagnose XTC exit wait rather than labeling harmless or lowering expectations. Archive exact new candidate BIN/ELF/maps/logs/test evidence with fresh retrieval; current tilt candidate archive not independently verified. No physical writes, stable merge or release authorized.

### S3 streamed native font resource adapter — 2026-12-04

Published S3 head independently verified `f83a4c355fbd232d8f24328f4477b63985d7c1ed`; exact firmware source `1fbdf4dbfe81a16262f2b1fe439c680da43b1063`. Report: docs/validation/S3_STREAMED_FONT_SOURCE_ADAPTER_2026-12-04.md. Owned read-only random-access S3NativeFontSource retained through FreeType teardown; SD HalFile adapter shares contract, streamed data, 24 MiB limit, source identity/size/bounded endpoint samples for section-cache identity. Both pinned Pro/Classic clean builds passed per report; Pro BIN 95fef52d329cfbc026879977c38554c6a8fbb8b6aa87a19e949768717b452a67, ELF 9770638a1c13e8be01e0cc12bd9b7b2a0935b67c966b8e2a2afc8b9f48a64477; Classic BIN 33fbf5c14a3b5d76cd026a55d0f5e00463f6d3bead5b70a4c41a1eaa88a61f10, ELF aa8b4379bbc0404bb55ace734c8c4c5b17da87227abbddf729a1850265e00459. App usage Pro 6209506/6553600 (344094 B free), Classic 6199351 (354249 B free); static RAM 99164/99004 of 327680. Increment over prior UI checkpoint +432/+452 app bytes; dedicated 16 KiB IRAM full. Pro exact firmware QEMU 0.9.2 SD-backed CFF→TTF→CFF, 16 pt, settings temp verification/promotion, three stale cache entries rebuilt, cold restart position and matching page-body SHA 7d601cc6d561e21ea3d997f752ec3efe5e322fd6c012423e2c6485ab3cd2e787; no abort/Guru Meditation. Injected-resource overload compiled only, not yet exercised by EPUB. 733/733 CTest belongs to prior UI-font source 91aa1dab7c387cf0b006d1b9fe3d9f7d15a8eea8, not current adapter. Full regression, provider lifetime/error paths, current-source long-session and Classic runtime, physical acceptance remain open.

Private archive index/README observed at folio-nooir/s3/checkpoints/2026-12-04-streamed-font-source-1fbdf4db; 96069141 B SHA256/LFS OID 9107469a4b326f1947ba38cf592e305cdf11272aee6b4a7c9a5fe91f3a2cd0fa. Agent reports fresh depth-one clone ZIP and 25 embedded hashes passed; coordinator verified repository metadata/report, not binary bytes or execution. C3 read-only review 3e23c655 found no stable shared @font-face/per-book contract; independently observed C3 head now 29934a81c01a9ce83ed7aaa2581f8ee84ece0d1e, not proof of new font contract. C3 owns catalog/CSS/preferences; S3 owns resource/renderer adapters, coordinate Picco reuse. Proceed with injected-source focused tests and current full regression, malformed/short reads, cache invalidation including same-size changed content, source lifetime, bounded memory/latency, input/clock/tilt/frontlight lifecycle and integration; do not wait idly for shared provider. Performance/stability outrank new formats; owner deferred MOBI (no implementation requirement). Retain 1.6.8-dev internally; 1.7.0 or 2.0.0 discussed, release version not decided. No flashing, stable merge, public release or partition/safeguard changes.

### Picco tilt page-turn and shared input parity requirement — 2026-12-04

Owner confirms tilt page turning works on their physical BOOX Picco running CrossInk (reference firmware, not Nooir validation). Independently checked pinned CrossInk Picco hardware documentation at d53849e1c620b7d600d9fe02b544fdf1534d4f51: explicitly lists tilt and configurable function switch for Touchscreen or Tilt Page Turn, toggling the assigned function on movement in either direction. Nooir Picco FOUNDATION.md documents eink-qemu 0.9.3 IMU model; current physical acceptance checklist has no explicit tilt gate. Add tilt page turning and function-switch parity to Picco workstream, coordinate shared semantic actions/settings with C3 and reusable IMU lifecycle/gesture logic with S3 (Classic tilt work). Verify actual upstream mappings, hardware capability, axis/orientation handling, direction, debounce/hysteresis, accidental/repeated triggers, touch/button coexistence, setting persistence, switch startup/wake suppression and sleep/USB/SD resource lifecycle. Use deterministic mocked IMU traces and dedicated Picco QEMU where supported, then consolidated physical acceptance. No claim of existing Nooir tilt support solely from sensor presence or CrossInk behavior. Preserve button-only accessibility and touch navigation on capable devices; compare upstream input UX screen-by-screen, no wholesale replacement. No flash or release authorized.

### C3 exact source recovery and approved OTA UX — 2026-12-04

New C3 recovery task reports both recovery file checksums matched, original Git bundle verified and exact checkpoint `17e31968434b6135e1406d38ce4a31e037518a7d` restored by fast-forward on `codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02` from expected parent `d4588f0aa6c1be23fbb9eef573eb89232ed59a31`. Worktree clean. No tests or push performed. This supersedes missing-bundle recovery blocker; original task and recovery files should remain preserved until publication and durable recovery are confirmed. Coordinator independently observed published C3 head `d4588f0aa6c1be23fbb9eef573eb89232ed59a31`; local recovery is agent-reported, not independent execution. Next verify current environment, bounded proxy/connectivity and Git/LFS authentication, provision missing host packages in authorized isolated environment or use pinned CI, publish reviewed checkpoint, run exact-source regressions and archive verified evidence. Continue independent feature implementation if network remains blocked; no redundant reconstruction. Preserve token secrecy and TLS.

Owner approved fixed OTA names and shared release-notes experience (following proposal below): current/new version, device model, download size, bounded pre-install highlights and paginated release notes, relevant device-specific changes/warnings, separate download/verify/install progress, meaningful errors and safe recovery, one-time What's New after confirmed upgrade, offline Settings > System > Release Notes. Generate from common release documentation; maintain C3 memory and theme/button/touch compatibility. C3 owns shared UI/metadata; S3/Picco reuse. No flash, stable merge, public release or weakening experimental safeguards authorized.

### Fixed OTA asset names and release-notes UX follow-up — 2026-12-04

Owner agreed to fixed firmware asset naming instead of mandatory version-bearing filenames. Proposed canonical names for each versioned GitHub release: legacy C3 `firmware.bin` (X3/OG X4), `firmware-x4pro.bin`, `firmware-x4c.bin`, `firmware-picco.bin`. Version in release tag/authenticated manifest, not required in asset filename. Optional versioned aliases only if useful; avoid duplicate assets by default. This supersedes earlier mandatory versioned-name proposal, pending implementation contract reconciliation across C3/S3/Picco and recovery of unpublished C3 checkpoint. Preserve exact device identity, no generic C3 fallback for S3, signed metadata and integrity/recovery/rollback gates. Do not break older installed versions if existing names are already consumed.

Compared published Nooir continuation and CrossInk main src/activities/settings/OtaUpdateActivity.cpp: both confirmation screens display current/new version and explicit install/cancel; CrossInk additionally has more specific hash/wrong-device/SD-full errors, existing Wi-Fi reuse, SD font release and touch-safe UI. CrossInk v2.0.0 release notes and upstream commit a3ea073282 document a one-time post-update What's New screen plus Settings > System > Release Notes. Proposed Nooir addition for owner review: concise device-compatible highlights before install from bounded validated metadata; offline built-in release highlights for installed version, one-time What's New after successful upgrade/boot health gate, persistent dismiss/version tracking, reopen via Settings > System > Release Notes. Keep C3 memory bounded, plain text/wrapping/pagination, shared button/touch navigation, safe fallback if optional notes missing, no automatic install or untrusted markup execution; don't duplicate full changelog or couple optional notes failure to otherwise safe update. C3 owns common UX/schema, S3/Picco consume; no implementation or release authorized by this note. Source references https://github.com/uxjulia/CrossInk/releases/tag/v2.0.0 and https://github.com/uxjulia/CrossInk/commit/a3ea073282b9fda9e01e2a1a1793c0dbedc4579a .

### C3 latest environment and unpublished checkpoint recovery gate — 2026-12-04

New C3 task reports latest published environment/source configuration, correct Python 3.12.10, PlatformIO Core 6.1.19, Espressif32 55.3.37, matching SDK/patch pins. Archive write credential reported ready/present as process variable without reading value; runtime secrets list empty and differs from prior spec. Do not expose credential or infer authenticated write success. Host packages CMake, Ninja, pkg-config, SDL2 dev, Xvfb, xdotool still absent; GitHub proxy TCP 8080 unreachable. Network failure precedes authentication. No TLS weakening or shared configuration changes authorized.

Recovery required: previous task created unpublished checkpoint 17e31968 on parent d4588f0a. Expected Git bundle SHA-256 2cc21d17ead23572de45a9f37a1c3c515486249f83173184287dd5e6e1861fae or format-patch SHA-256 4c80c928b057aeb2fcd362c977bb755c3457482506af29d87bd6c679f55811f. New task clean at parent, neither recovery file present. Coordinator independently checked continuation branch still d4588f0aa6c1be23fbb9eef573eb89232ed59a31, GitHub commit lookup 17e31968 returned no commit, archive index and available conversation/Library search did not locate exact recovery files. Recover from original C3 task via its downloadable artifacts or supported authorized transfer; verify exact file SHA-256, bundle integrity/parent and recovered commit/tree, preserve untracked recovery materials; prefer original bundle to preserve exact commit identity. Do not recreate patch from summary, reset old workspace, or claim restored until verified. Original task retention essential until new checkpoint is independently recoverable. Correct current environment spec only after review; no credential rotation requested. Continue non-conflicting independent work and CI preparation while recovery/network gates pending. No physical flashing, stable merge or release.

### S3 current-source build, font persistence and archive recovery — 2026-12-04

Coordinator independently verified S3 branch head [ac24b935](https://github.com/toshio2011/folio-nooir/commit/ac24b935b59d10d3021664a72aa904bc36be6531), PORT_HANDOFF.md and [Classic Actions 47234768088](https://github.com/toshio2011/folio-nooir/actions/runs/47234768088) success at e5eb282075ea709cd9f95b69f85618b9373b076b. Supersedes prior S3 build/package and 33-entry archival blockers.

- Both firmware profiles compiled from 3faf4da184ea234276bcb5a8136676b8e16daa16 with pinned base/S3 SDK 958720659ea289ae325e83db20049d0ea844800d / 4d01f71ec5f322987cad4a309684ae2f6f6dc047, Python 3.12.14 and pioarduino 6.2.0.post1; explicit platformio @ URL diagnostic caused package metadata alias mismatch, actual pinned Espressif32 bare URL bootstrap resolved 47 dependencies. No shared configuration or pin change; secure TLS. Pro BIN/ELF SHA-256 305f63a8731654f6c605e2c9a933877b321a0373c91fbffd5107f4e5275ca4eb / 99d7485be1562227df7d17eac6d18b7890be9e578f4f43c94e33c94d09afb691; Classic 0262f9801087653d1d63d4843c75bef26e94cfcbe158394155c7957dcf02859f / 5b8fbd106c4773bfbc29d1cbfe329773982e00e50eea0be07be7baff470d9082. App-slot usage Pro 6,207,338/6,553,600 B (346,262 B remaining), Classic 6,197,135/6,553,600 B (356,465 B remaining); static RAM 99,164 and 99,004 B of 327,680 B respectively; dedicated IRAM 16,384/16,384, distinct from total IRAM/DIRAM. Monitor headroom; no partition changes.
- Current exact Pro BIN guest settings migration, temp validation/promotion, backup-only restore, malformed-primary and truncated-temp recovery, cold restart, UI 14→16 pt reflow and CFF→TTF→CFF switching passed per published handoff. Both font writes validated and promoted; cold restart restored OpenDyslexic, 16 pt, spine/page 1/1, matching body-page hash (transient footer excluded). Two stale cache parameter sets invalidated/rebuilt. Historical 2756113f save failure not current-source acceptance. See docs/validation/S3_CURRENT_SOURCE_FONT_PERSISTENCE_2026-12-04.md.
- Classic SDL2 Actions 47234768088 passed reported CTest 732/732, five-format lifecycle, settings/reflow/restart and isolated CFF rendering. CBZ page-2 restoration via logs; transient banner differed. Host only, no supported Classic QEMU panel/input model. Archive 686,761 B SHA-256/OID 9c277dc63d3a3299a8923ed614d9a85542a2eabfde0f484bbb177c27cf0256e4, archive 64eaba3, agent-reported fresh retrieval/outer/ZIP/54 hashes. Current-source firmware and Pro validation bundle 102,557,893 B SHA-256/OID 86616f0522f40bf3ce57daf13540624a3e5470ef3de6e900360bc72540755c67, fresh retrieval at 1c2d6dbaccaafc7c60435cfea88e6f396494c8c4 and 280 inner hashes per archive index. Prior 33-entry 417,627 B bundle 07e6a981... independently recorded as retrieved with 52 checksums, index duplicate pending row no longer observed. Coordinator checked published records, not actual LFS bytes.
- Managed HTTPS Git/LFS writes succeeded per S3 agent; named NOOIR_ARCHIVE_WRITE_TOKEN runtime binding not independently established, no token exposure. C3 workflow distinction: S3 inspected a workflow using built-in github.token, but coordinator checked private archive main .github/workflows/archive-folio-nooir-c3-candidate.yml and it still explicitly requires secrets.FOLIO_NOOIR_ARTIFACT_READ_TOKEN for cross-repository checkout/download; built-in token used for archive checkout/push/recovery. Do not revoke configured reader token based on S3's different workflow. Archive latest observed head 1a051d38d55c762736d868ba244c698311904188. C3 older 45a9f2cb candidate now genuinely has published archive README, 40,959,553 B SHA-256/OID 62d2ab0d4aca2c5fe097ab57eb321a13720921ddc61974e3aaf5ecdcc4b43db0, recorded fresh recovery payload 244c0e061c77d3c60bb90c3edbd2b6b4cc33ff4e on Dec 4; host 859/859/compile, no QEMU evidence for this older candidate. Stale C3 awaiting-first-bundle index row remains; latest C3 17bc01b2 and simulator 89d9ecb5 still need archival verification. No inference of C3 current-task credentials.
- Next: publisher EPUB @font-face currently ignored by shared parser, registry one external native path/family. Coordinate C3-owned shared CSS/parser/catalog/per-book model and S3 streamed font/cache interface before implementation, then Picco reuse. Continue native UI fallback, missing glyph/malformed fonts, multi-family lifecycle across sleep/USB/SD, current-source long-session regression and bounded caches; don't duplicate prior stress work unnecessarily. Review shared OTA contract, hardware mocks and S3/Picco integration. Keep Cloud-first testing and deferred consolidated physical acceptance; no physical flash, stable merge, release, or firmware guard weakening.

### C3 unpublished OTA/archive implementation and environment handover — 2026-12-04

Coordinator independently confirmed published C3 continuation head still `d4588f0aa6c1be23fbb9eef573eb89232ed59a31`. New edits are agent-reported workspace-local, dirty worktree preserved, not independently inspected or published: shared five-target release contract, device-aware OTA asset selection/integrity, QEMU input immutability/pre-post boot hashes, parameterized archive workflow template with concurrent-change handling and QEMU/SDL2 evidence validation, roadmap/sanitized handoff. Local reported checks archive contracts 4/4, standalone OTA policy/parser smoke, Python compilation, YAML and diff check, retained QEMU input/boot ZIPs and 116 SDL2 screenshot hashes verified. No new full CTest, firmware build, Actions or exact-head acceptance; previous 871/871 and compile/QEMU evidence remains source-specific. Signed-manifest verifier algorithm, trusted public key and rotation policy pending; not production-enabled. Sync/Nearby, plugins, broader Dark Mode, cross-format highlights/journal, status-bar editing, library measurements, TTF/OTF feasibility and physical acceptance remain open.

Owner reports creating scoped archive-reader Actions secret FOLIO_NOOIR_ARTIFACT_READ_TOKEN and archive-writer network secret NOOIR_ARCHIVE_WRITE_TOKEN for intended environments. C3 running task reports older environment version, no secret bindings/outbound identity and TCP proxy failure before authentication. Do not claim invalid credentials, current binding success or successful C3 access. Python 3.12.14, missing PlatformIO and required host dependencies (CMake, Ninja, pkg-config, SDL2, Xvfb, xdotool); SDK/patch pins match per agent; TLS enabled, no installations or shared config changes. Preserve all existing dirty edits, untracked files, exact provenance and evidence before starting fresh task with latest published reviewed environment; use an authorized source checkpoint or secure handoff if Git push unavailable. No reset, cleanup or destructive workspace transition. Confirm actual environment version/secret binding, proxy connectivity and authorized Git/LFS access without printing credential. Do not treat secret configuration as sufficient for proxy fix. C3 archive index remains awaiting first bundle; use parameterized exact-source workflow only after review and validation, no public firmware artifact exposure. Continue independent implementation and CI where possible.

Superseding S3 archive status: independently checked private archive main `5dcc602861ef33932158900f2422f9cea683ffd2`. Index now records previously pending 33-entry ZIP 417,627 B SHA-256/OID 07e6a9815b037a2ebc5b4c64bdd805dbe611f2020c23f6dff89451f50ff372fe at payload commit bec3d6d059c0b295d02327d0f4e50fdad2b90d7e; recorded fresh depth-one retrieval at dd1aee9fe85fe521412c058f15a06ad4a2fcd81e with outer digest, ZIP and 52 embedded hashes. Coordinator verified published index, not LFS payload. Duplicate stale pending index row remains; ask archive owner to reconcile forward without losing history. S3 pending-upload blocker superseded for this bundle; do not infer all agent credentials or C3 access work. No changes to S3/Picco or other projects by C3 agent. No physical flash, stable merge, public release or weakening of experimental write safeguards.

### S3 extended native-font stress and archive credential blocker — 2026-12-04

Coordinator independently verified S3 branch head [3faf4da1](https://github.com/toshio2011/folio-nooir/commit/3faf4da184ea234276bcb5a8136676b8e16daa16), handoff and private archive index. Agent reports 16-cycle single-guest workload on preserved 2756113f Pro CFF firmware: 33 Reader entries/exits, 34 turns, two EPUB paths, 16→18 pt reflow. Internal free heap at exit 197,736–198,304 B (568 B spread); largest block fixed 147,444 B across all 33 exits, session minimum 168,504 B. Captured PSRAM free 7,253,804–7,670,028 B, minimum 7,189,724 B. No progressive loss observed in this workload; not proof of arbitrary-duration or physical stability. Cache occupancy 22–53/64 slots without evictions. Exact firmware BIN SHA-256 7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08 and ELF 7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445. Settings temp validation still failed on older pre-correction firmware (missing fadingFix); do not count as persistence acceptance or infer current-source regression. One stale section-cache entry invalidated/rebuilt. TTF family switch rendered but preference not saved on old candidate. Rebuild corrected current source and retest family/save/backup/atomic promotion/cold restart.

- Separate native CFF cache stress filled bounded 65,536 B/64 slots and rendered through 2,326 LRU evictions on deterministic 94-codepoint Latin-1 fixture, seven renders/six turns. Heap 188,548 B active to 198,416 B after exit, largest block 142,952 to 143,236 B. Published archive index independently confirms 188,629-byte evidence ZIP SHA-256/OID cd8a03f0744e7acb6d13a56964fd04efab67383e3e59ba013018e61e77bd70e4, payload commit 0678a9ca48977d13f7d30a3ffec37385afc90461; agent reports fresh retrieval/outer/ZIP/21 inner hashes. Earlier 17-entry + Classic probe bundle separately preserved (8994129239c3507d5b80a9def3bd9d513b0559d55b958065b98427d9e2dcb1ec, 391,649 B, 94 embedded checksums), not evidence for 33-entry run.
- 33-entry sanitized ZIP 417,627 B, SHA-256/OID 07e6a9815b037a2ebc5b4c64bdd805dbe611f2020c23f6dff89451f50ff372fe, staged pointer and 52 inner hashes verified locally per agent; pending local archive commit bec3d6d059c0b295d02327d0f4e50fdad2b90d7e remains workspace-local, archive write credentials unavailable to S3 agent. Coordinator independently checked archive main 90f88339679602a9d4e8f34cb2a087ce6a2471e9; cache stress recovery indexed, no 33-entry payload entry. Coordinator has not retrieved payload nor restored agent credentials; owner must authorize scoped archive write access in actual Cloud session or use approved secure transfer to existing authorized archival workflow. Preserve workspace/pending LFS payload; refresh remote and reconcile normally, stage-pointer verification, push and fresh selective recovery before retirement. Never expose tokens, force-push or substitute public attachments/ordinary Git blobs.
- Classic generic x4pro machine probe identified X4 Classic but uniform framebuffer, zero refreshes, no Classic button input. MCU/app boot-only evidence; no dedicated x4classic QEMU model. Classic Reader CFF remains SDL2 host-tested, not guest acceptance. Investigate isolated emulator support if useful; no production adaptations solely for emulator.
- Current-source CFF build blocked by pinned Espressif32 internal bootstrap: PlatformIO 6.1.19 package URL metadata identifies as pioarduino-core; TLS-verified GitHub/codeload reachable. Pins maintained, esptool restored to 5.1.2 per handoff. Diagnose metadata/package resolver in task-local environment or pinned GitHub Actions; do not globally change pins, disable TLS or alter shared Cloud config without review. Continue publisher fonts, UI fallback, malformed/missing glyph, multi-family cache/lifecycle, USB/SD/sleep ownership, mocked peripherals, shared C3 OTA contract and Picco integration while blockers pending. Consolidated physical checklist published; physical testing deferred. No flash, stable merge or public release.

### Picco identity, repeated-session and generic CI follow-up — 2026-12-04

Coordinator independently verified [draft PR #4](https://github.com/toshio2011/folio-nooir/pull/4) remains open/draft at `81bd60835b57e8b26f3db9c6ff0e6ae003f5cee3`; [Actions 47213428195](https://github.com/toshio2011/folio-nooir/actions/runs/47213428195) at exact head passed dedicated firmware and simulator jobs. Agent reports five-format lifecycle and 8/8 focused artifact tests, parsed YAML. Generic CI fix commit 14dedcbdb2916516435092900c6cfeaca7d19da0 introduces opt-in per-profile destinations, preserves legacy/exact-file output and overwrite guard, adds pinned PlatformIO Core 6.1.19 and default dependency setup for host CMake. No fresh generic CI build result observed; independently checked exact-head dedicated run directly (commit workflow lookup returned empty, not evidence of generic success). Prior generic cppcheck 1 high/3 medium/701 low and clang-format failures remain strict; coordinate shared-owner fixes, distinguish pre-existing from introduced findings, do not broadly suppress or reformat unrelated code.

- Updated PR documents corrected device identity source 0b3571f61f4665f13ce646b29d95baad1d262721, QEMU-tested 5,939,104-byte BIN SHA-256 0da5102608fa9ef0c9d41085af5d6165dbeddc92812687589511c7323fafb834, matching ELF SHA-256 23dbfe3f992a397ccf4411c27a5fe03a4d71f5037b639a7199c768f362f4568d, manifest base d42b6ebc plus exact bundled identity patch. Picco detection log, five-format guest button/touch changed captures, EPUB position cold reset, settings cold boot, rotation and three modeled sleep/wake cycles reported passed. Repeated guest stress 15 Reader sessions, 291 steps, 237 panel refreshes, 47 heap snapshots, no crash/abort reported. Distinguish this tested image from Actions rebuilds. SDK host mocks for switch, frontlight, touch init, battery/charger, USB MSC, SD handoff/recovery, RTC/PMIC fallback passed per PR; identity gtests 2/2, host CMake configured with task-local tools; full host CTest build constrained by workspace storage. No physical validation inferred.
- Private archive head independently observed 96c50ddc8a4f74c89acdfaf8b777c63fc793555f. Index confirms 303,514-byte bundle of run 47210573631 at source 14dedcbd, SHA-256/LFS OID 2a9e71dbb7ba984c56ec0ee49d21d8e357386afd8668ff1d23bc2953e3c8683d, fresh depth-one retrieval at ebc790f with outer/ZIP/5 inner hashes per agent. Earlier Actions image SHA-256 ba3dd333a24cb30b89d4dfc7c8154350207a7f14d6547feb8bfb6ddeed48a8d1 distinct from QEMU-tested image; archive logs/hashes, not Actions BIN/ELF. PR also records QEMU final-identity bundle 44,591,301 B SHA-256/OID c68c9daa099735248e50f3e31c705d267f83db07b76ede52b08db3606a909a61, fresh recovery 194 inner hashes. Coordinator inspected published metadata/PR, not LFS payload. Final dedicated rerun 47213428195 separate from archived 47210573631.
- Continue Cloud-first independent work: validate generic workflow via supported trigger/owner coordination without artificial commits or bypasses, triage static analysis, test output isolation across device profiles, pursue longer stress/peripheral mocks and shared C3/S3 integration. Review earlier provenance/size discrepancies in older bundles if still unresolved. Shared update contract owned by C3; Picco OTA/recovery requirements and consolidated physical checklist published per PR. Stock restoration/app-only install and physical validation remain deferred, BLE disabled pending S3 resource/coexistence acceptance. Preserve experimental firmware-write safeguards, no physical flash, OTA/SD update, stable merge, public release or shared Cloud changes. Avoid duplicate research and unrelated source churn.

### C3 continuation environment and preservation blockers — 2026-12-04

Coordinator independently verified C3 branch head `d4588f0aa6c1be23fbb9eef573eb89232ed59a31`; agent reports clean checkout and matching SDK/patch pins. [Actions 47084609396](https://github.com/toshio2011/folio-nooir/actions/runs/47084609396) passed Host regression (871/871 reported), Original X4 C3 firmware compilation, QEMU X4 discovery boot marker on source `17bc01b2855987d81bf96f304e2faef5424afd50`; [47086844035](https://github.com/toshio2011/folio-nooir/actions/runs/47086844035) passed X3/X4 SDL2 on `89d9ecb51a6153ac459c35161467117b1646dd27`. Agent reports subsequent documentation only (simulator checksum packaging fix at latter source). No exact-head run claimed; not physical acceptance. Shared settings correction present per agent; no S3 changes.

- Selected Cloud environment agent reports Python 3.12.14, missing pio/CMake/Ninja/SDL2/Xvfb/xdotool, spec requires Python 3.12.10 and pioarduino 6.1.19. Enforced unrestricted network, proxy unreachable before TLS (HTTP 000); no insecure TLS. Requested restricted package_managers/allowlist change did not complete, fresh status unchanged. Resolve proxy/runner connectivity before package installation; select/publish correct pinned environment only after owner review. Do not independently change common S3 environment, loosen TLS or repeatedly attempt stalled installation. Use GitHub Actions for achievable pinned build/test work and offline source/test planning meanwhile.
- Archive main independently observed `96c50ddc8a4f74c89acdfaf8b777c63fc793555f`; index still awaiting first C3 bundle. Latest artifacts independently listed as unexpired, expiry 2027-03-03: run 47084609396 firmware artifact ID 15708444852 (45,938,868 B), host 15707328631, QEMU input 15710055275, QEMU boot 15708059430; simulator run 47086844035 ID 15710196317. Retain exact candidate, manifests, hashes, sanitized evidence; confirm artifact access policy and never publish experimental firmware. No payload retrieved by coordinator.
- Archive workflow .github/workflows/archive-folio-nooir-c3-candidate.yml needs scoped archive secret FOLIO_NOOIR_ARTIFACT_READ_TOKEN (source repository Contents:Read and Actions:Read). Both workflow and source scripts/cloud/archive_folio_c3_candidate.py hardcode older source 45a9f2cb/run 46844624822/checkpoint path; workflow checks out moving continuation branch while script requires exact old revision. Secret alone won't resolve this mismatch. Prepare reviewed parameterized/pinned exact-source archival implementation, validate source/run/artifact identity and tool revision independently, preserve older checkpoint if useful, prioritize latest validated 17bc01b2 + 89d9ecb5 evidence. No overwrite, LFS staged-pointer check, normal push with concurrency reconciliation, fresh selective LFS retrieval and checksum/ZIP/inner verification. Owner must configure scoped secret through GitHub settings; no credential exposure or chat secrets. Archive workflow dispatch/secret configuration not performed by coordinator.
- Continue all independently achievable C3 roadmap work including shared device-aware manifest/update contract, upstream/Metalio review, feature integration and targeted CI tests. Do not infer roadmap completion from passing tests; report source-specific remaining gates. Keep legacy firmware.bin C3 compatibility, non-writing validation for experimental targets, no physical flashing, stable merge, release, or changes to unrelated projects. Cloud-first consolidated physical testing preference applies.

### S3 Classic CFF integration and Pro native-font multi-book checkpoint — 2026-12-04

Coordinator independently checked S3 branch head `f6526398ded1a61504f444e6be38075dd563e331` and [Actions 47162310789](https://github.com/toshio2011/folio-nooir/actions/runs/47162310789), both jobs and all listed steps successful. CTest 732/732 per agent; Classic five-format lifecycle, settings/restart, isolated CFF profile build and rendering comparison passed. [Handoff](https://github.com/toshio2011/folio-nooir/blob/f6526398ded1a61504f444e6be38075dd563e331/PORT_HANDOFF.md).

- Classic integrated SDL2 static OTF/CFF test: OpenDyslexic loaded on both entries, body-text pixels differed from built-in font, cover identical as expected, page turn changed pixels and repeated Reader exits/reopens passed. Host application evidence only; Classic firmware-QEMU and physical CFF validation open.
- Archive provenance distinction: current private archive main independently observed at `84af31acf42edb60543b32351b8210781b980ace`. Archive index, README and source archive record agree that 535,802-byte evidence ZIP SHA-256/LFS OID `504978214a266f598615e6ce200a5e472c8163b1762a8ec65d51a5e65478ff56` contains earlier successful run 47157678226 at source 55a80a3b3e4e22e7d5f2382441fcd8cef0ff0ef6, not final 47162310789 at f6526398. Agent reports fresh shallow clone at payload commit a6fd439aec8e5ac5c79386898c56abbba3ffce70 verified retrieval, outer digest, ZIP and 52 inner hashes. Coordinator checked records, not actual LFS payload. Preserve distinct provenance; final rerun CI independently confirmed, don't relabel existing ZIP or needlessly duplicate identical evidence.
- Additional published handoff milestone: Pro native CFF single-guest multi-book runner c3bb4b9b61f1f669c28f635d3b065aa63a494f4d on preserved 2756113f CFF candidate passed 7 Reader entries/exits, 8 turns, 16 to 18 pt UI reflow and three switches between two EPUB paths; both paths persisted in Recent Books. First exit 198,320 B internal free; six steady exits 197,744 B and largest block 147,444 B; session minimum 168,484 B. PSRAM 7,253,804 B during active work to 7,670,028 B on exit; minimum 7,189,724 B. Bounded 65,536 B/64-slot glyph cache reached 53 slots with zero eviction. Sixteen render samples including refresh 1248–5183 ms, median 2171 ms. Initial limited same-session evidence, not cache saturation/endurance or physical/peripheral proof. Agent reports separate archived fresh retrieval; see source S3_ARTIFACT_ARCHIVE.md.
- S3 device-aware update requirements published at docs/S3_DEVICE_AWARE_UPDATE_REQUIREMENTS.md; C3 owns common contract. Proposed trusted signed manifest, exact target markers, chip/board/layout/version/size/hash validation, staging and inactive-slot write/verify, final OTA selection, battery checks. Current Pro/Classic table dual 0x640000 app slots; no generic firmware.bin fallback. App health-confirmation call and bootloader rollback configuration not established; first-boot rollback release blocker. Keep experimental/no-flash guards active; no actual firmware write authorization. Mock rejection/interruptions, disposable virtual flash only if supported.
- Next: publisher-embedded fonts, UI fallback, malformed/missing glyph handling, per-book/scalable preferences, native cache saturation/eviction and PSRAM lifecycle, sleep/USB ownership, Classic firmware QEMU feasibility and CFF validation, common S3 hardware/coexistence. Apply owner preference for Cloud-first autonomous SDL2/QEMU/SDK/mocked peripheral validation and consolidated deferred physical acceptance, rather than stopping at each hardware-only gate. Coordinate C3 shared application/OTA contract and Picco reuse; no duplicate Metalio investigation. No physical flash, stable merge, public release or shared Cloud configuration change.

### Picco QEMU five-format, persistence and power milestone — 2026-12-03

Supersedes earlier open guest entry/settings gates at the reported test checkpoint only. Coordinator independently verified branch and open draft PR #4 head `d42b6ebc6a92d1dae8c15c2dbbac358d38d00526`, [validation record](https://github.com/toshio2011/folio-nooir/blob/d42b6ebc6a92d1dae8c15c2dbbac358d38d00526/docs/picco/VALIDATION_2026-12-03.md), and successful dedicated [Actions 47082712861](https://github.com/toshio2011/folio-nooir/actions/runs/47082712861) firmware build/identity/write guards and simulator jobs. Generic PR [47082724110](https://github.com/toshio2011/folio-nooir/actions/runs/47082724110) at same head completed failed: clang-format, cppcheck, host-test Configure, and general Build CrossPoint. Diagnose exact logs, coordinate shared workflow fixes with owner; do not bypass guards/checks. PR body/HANDOFF still contain stale earlier guest-gate descriptions; reconcile.

- CBZ fixture eight unique pages; validation record documents missing normal-view touch dispatch (previously end-of-book only), corrected with shared logical left/right thirds after modal/back/zoom handling. Accepted touch and page-ready diagnostics precede SDL2 changed-pixel assertions. Coordinate shared application review with C3 owner rather than assuming only harness timing.
- QEMU 0.9.3 reported five-format Reader entry and button/touch turns with 500 ms touch holds rather than unreliable default 150 ms; EPUB page-2 screenshot restored after cold reset, Stable Pages setting persisted after separate cold boot, landscape CW and touch passed, modeled sleep/wake passed. Disposable virtual SD only. Validation record identifies guest BIN as earlier 5,938,992 B SHA-256 a700f8d452c85cedf96138aa50ae2cb4844fd8a6291590c4609105b88bb4b6dc, whereas CBZ-fix candidate is 5,939,168 B SHA-256 7d1c3d865e57b0d7cdfab015b2c93c0eac64b740814b6d4ebf6716497955d7cc. Reconcile provenance.json, matching BIN/ELF and runner source; rerun relevant guest gates on corrected exact image if needed. Do not attribute older-image QEMU success to newer firmware.
- Picco app slot 15,138,816 B, earlier image ~39.2% slot, clean static RAM 93,216/327,680 B. QEMU Reader internal free ~219–222 KiB except reopened EPUB 211,480 B; PSRAM free/largest ~7.29 MiB. Emulator-only timing/heap and per-region free-minus-largest gaps are not physical performance or absolute fragmentation measurements. BLE disabled, common S3 owner handles resource/coexistence.
- Agent reports private LFS five-format/persistence bundle at 7a462e2 (SHA-256/OID a5ea275ff972db5501933c393250a56ef2b6bc348fb1ae9b0101461f2a2d3609, 70 embedded hashes), power/rotation at ef6afed (2123496862e05e7c3b6d92f0b4a8038f2a0350dd64279eb4e0a8de64a945f915, 22 inner hashes), fresh retrieval/outer/inner/ZIP checks passed. Coordinator independently fetched both archive commit READMEs; sizes disagree with source validation record (1,730,107 vs 390,571 B; 296,122 vs 97,991 B), same reported OIDs. Current observed archive main 403ca2e19d7e81357cf21132a491cb1d3329162a index lacks these entries; verify ancestry/current pointers and exact payload sizes, reconcile index and docs, no force push. Coordinator has not independently retrieved actual LFS payload.
- Non-flashing physical session proposed: observe current installed firmware on owner's Picco, record firmware/model revision, back up reading data, baseline frontlight/switch, rotation/touch, display refresh, USB/SD normal transfer/eject, charging and sleep/wake. These are device/current-firmware reference observations only, not physical Nooir validation. No connection to device from coordinator, no physical session scheduled or authorized automatically. Do not flash candidate or alter stock partitions, enable OTA/SD update or attempt destructive recovery. BOOX-specific stock restoration/app-only installation unverified; require safe recovery and explicit owner approval before any Nooir physical installation. Actual Nooir hardware acceptance remains open.
- Continue independent non-flashing work: exact-source guest validation, PR CI resolution and documentation/archive reconciliation, device-aware update adapter requirements under shared C3 contract, stock recovery research and S3 coordination. Shared Cloud config unchanged; no merge/release/firmware write authorized.

### S3 Classic settings, repeated Pro baseline and font component checkpoint — 2026-12-03

Supersedes earlier open Classic SDL2 settings/restart and Pro archive-index gates. Published S3 head independently verified at [1a3c424f](https://github.com/toshio2011/folio-nooir/commit/1a3c424fe1600c361f55ad1a690582a0ff7e883d); clean working tree agent-reported. [Handoff](https://github.com/toshio2011/folio-nooir/blob/1a3c424fe1600c361f55ad1a690582a0ff7e883d/PORT_HANDOFF.md).

- Independently checked [Actions 47070072678](https://github.com/toshio2011/folio-nooir/actions/runs/47070072678) succeeded on `42ed80172d5d736803dea9d18a1f416665b57bcd`; handoff records 732/732 CTest, five-format Classic Reader lifecycle and button-driven Reader settings change 14 to 16 pt, reflow, saved fontSize: 2, process restart using same folder-backed SD, EPUB spine 1/page 0 restoration and matching selected-size screenshot. No production change; host SDL2 evidence only, not firmware cold boot or physical validation.
- Three independent Pro QEMU runs on archived exact 30fd6f7b BIN/ELF passed UI reflow/preference/cold-restart regression. First-page 5150–5172 ms, cached turns 2112–2113 ms, reflow 2106–2107 ms, minimum internal heap 166,512–166,532 B, stable largest block 139,252 B (temporary build low 131,060 B), post-Reader cleanup 198,476 B each run. One 2,204 B PSRAM pixel-cache allocation observed; no native glyph-cache statistics. Separate processes do not prove same-session leak/fragmentation behavior, physical speed/PSRAM or coexistence.
- FreeInkFont pinned SDK host component ASan/UBSan suite passed 42/42 render/options, 7/7 minimal and 7/7 explicit-off; four static OpenDyslexic OTF/CFF faces memory/stream rasterized, compiler stack-frame checks passed; raster parity hash 7656bad41d252034. SDK component evidence, not integrated Reader/C3 cpfont/Classic CFF/publisher/UI fallback or full lifecycle proof. Earlier Pro native-font evidence remains source-specific.
- Private archive current observed head `403ca2e19d7e81357cf21132a491cb1d3329162a`. Agent reports fresh-clone retrieval and outer/inner checksum and ZIP validation for Classic CI (archive 1ddd16c2), repeated Pro QEMU (b78398f8), FreeInkFont host evidence (ae04ee40). Coordinator checked published records, not binary payloads. Prior stale Pro settings index now independently confirmed corrected, explicitly records 39 embedded checksums and fresh retrieval at 3e5439cc.
- Next: integrated Classic CFF Reader tests, publisher font support, UI fallback, scalable/per-book preferences, malformed fonts and missing glyphs, bounded native glyph caches and long-lived repeated Reader sessions with internal heap/largest block/minimum/PSRAM sampling, resource lifecycle and coexistence. Preserve C3 compatibility and shared app ownership. Cloud configuration unchanged; no physical flash, stable merge or public release.

### Proposed unified release and device-aware OTA architecture — 2026-12-03

Coordinator reviewed released 1.6.7 ReleaseJsonParser.cpp and OtaUpdater.cpp: parser matches literal firmware.bin; release endpoint is repository releases/latest. Latest released 1.6.7 assets include firmware.bin and SHA256SUMS.txt. At prior read-only inspection current C3 parser still matches literal filename; S3/Picco experimental or no-flash flags disable OTA check/install pending per-model manifest and verified policy. Do not enable those write paths merely to implement selection tests.

Proposed future common-version release assets: firmware.bin (legacy C3 only), folio-nooir-{version}-x3-x4.bin (byte-identical C3 alias), folio-nooir-{version}-x4pro.bin, folio-nooir-{version}-x4c.bin, folio-nooir-{version}-picco.bin, manifest.json, SHA256SUMS.txt. Four builds, five downloadable BIN aliases/assets when all ready. Only publish validated model assets; never substitute S3 image for firmware.bin. Keep legacy filename and numeric three-segment release tag compatibility for older C3 updater. Common app version does not imply simultaneous hardware readiness. C3 can ship independently; ports converge when validated. Legacy releases/latest compatibility requires stable-release publication policy that does not replace the latest C3-compatible asset with an incompatible or S3-only release.

C3/1.6.8 owns shared manifest/schema/parser/update policy and release packaging; S3 owns Pro/Classic trusted build/device identity, partition/update/recovery adapter and mock validation; Picco owns device-specific installation/recovery restrictions. One shared updater contract, no competing schemas. Strict model/board identity (not just ESP32-S3 chip), exact version/size/hash, partition bounds, trusted signed metadata design, battery/recovery/rollback gates, bounded streaming, fail closed on missing/ambiguous/wrong-device/corrupt/incompatible assets, no generic fallback on S3. Verify legacy C3 path, all model selection combinations, staged mixed/partial releases, malformed metadata, interruption and wrong-model BIN rejection using fixtures/mocks and disposable emulator state; no real firmware write enabling without separate validation and owner approval. If a model asset is absent, safely report no compatible update or retain its last supported version; decide whether future per-device latest lookup is needed for staggered release policy. Proposal discussed with owner, implementation not yet verified or authorized for release. Prepare separate C3-owned shared contract instructions; S3/Picco consume it and do not duplicate.

### Duplicate PlatformIO tools retirement — 2026-12-03

Agent reports retirement of only the older PlatformIO tools subtree: all 10,728 files SHA-256 matched retained protected recovery/testing environment copies; no direct exact-path project reference, reparse points or active users found. Removed 2,611,915,271 logical bytes; measured free-space gain 2,626,797,568 bytes. Current D: free bytes 14,298,320,896. Sum of measured gains from four cleanup passes 5,563,760,640 bytes, not net drive delta due to intervening activity. Exact deletion manifest and cleanup report retained locally; no builds or other deletions. Coordinator has not independently inspected the local filesystem.

- Retain remainder of older PlatformIO home pending dependency reconciliation. Its C3 framework-libraries package differs from retained environment in 98 files including SDK configuration, linker settings and compiled libraries; differences may be profile-specific, not automatically disposable. Older native-build references and missing SCons/build issue documented locally. Protected active hardware-foundation environment/junction and pinned recovery/testing environment untouched. Continue positively verified redundant-file retirement under existing conditional authorization, but preserve coherent package dependencies and unique differences; classify against exact pinned package provenance without builds or unnecessary copies. Exact private paths stay in local records.
- Spine archive remains unpublished per local report; Git Credential Manager lookup timed out, normal push and metadata-only checkout stalled at credential operation and were interrupted. No credentials exposed or force push. Coordinator independently checked newer private archive main `b403664354022fb9c8bf9c3a6e09bdbce36f62c2` (Picco simulator input retry evidence), no matching Spine bundle entry in index. Refresh latest tip before replay, diagnose authentication separately with bounded noninteractive checks; user may need to complete interactive sign-in or use authorized Cloud archival route. Never expose credentials or substitute ordinary Git blobs for LFS. Fresh selective payload retrieval and outer/inner checksums remain pending. Historical unique firmware bundle not uploaded; retain both local payloads and migration archive. Do not let archive blockage prevent safe independent cleanup.

### Bulk compiler-intermediate retirement — 2026-12-03

Supersedes earlier local storage measurements. Agent reports removal of only generated .o/.a intermediates from seven preserved 1.6.8 candidate build trees and corresponding .pio build tree after safety checks (5,029 files, 2,018,236,772 logical bytes). No active process references or reparse points found in target trees. D: free bytes before 9,420,681,216, after 11,448,680,448; measured gain 2,027,999,232 bytes. Latest reported free bytes 11,449,696,256. Sum of measured gains across three retirement passes 2,936,963,072 bytes; not identical to net drive change due to intervening activity. All 36 recorded candidate BIN/ELF/map/bootloader/partition/manifest files rechecked byte-identical; stack-usage/dependency records, logs and firmware outputs retained. Exact deletion inventory and before-prune hash CSV retained in private cleanup records. No builds or other paths removed. Coordinator has not inspected local filesystem.

- Spine evidence remains local. Agent reconciled against previously fetched archive 566dfc089bbbe25c99719d462f83b69db4d85e93, but ordinary push stalled in local credential handling and was interrupted. Coordinator independently observed newer remote archive head 1ddd16c28bb98fc9a32c928be0c79dd2f80668a0; no local Spine evidence bundle entry in index (unrelated EPUB spine position reference is not the bundle). Refresh current tip, preserve concurrent entries, diagnose credential/network blockage with bounded noninteractive checks and normal push. Fresh selective LFS retrieval and outer/inner checksum verification still required; retain local payload. No force push, no wholesale existing LFS downloads.
- Historical ~102 MB unique candidate remains archive-first. Active hardware-foundation PlatformIO junction and pinned recovery/test environment protected. Separate older real PlatformIO home is plausible next large recovery, but current handoff references for native build/SCons setup mean dependency reconciliation is required before retirement; no deletion proposed. Preserve migration archive, source, personal data, recovery tools and other projects. Continue previously authorized positively verified generated-output cleanup only; uncertain/protected content remains retained. Exact private paths stay in local report.

### Approved cache retirement execution — 2026-12-03

Agent reports the separately approved older PlatformIO cache directory alone was removed, with no reparse points or active process references. Logical size 419,951,047 bytes; measured D: free space 9,265,864,704 before and 9,422,045,184 after, gain 156,180,480 bytes. Combined measured gains from the two approved retirement passes are 908,963,840 bytes; intervening free-space changes mean this is not the net drive delta from the first baseline. No builds or other deletions. Exact paths remain in private local records.

Spine staged pointer/OID verified; local archive commit 291395d658d6e703efd8c2ce10857e0526e01fef based on then-fetched 566dfc089bbbe25c99719d462f83b69db4d85e93, which is older than the subsequently observed remote 3e5439cc. Normal push stalled in credential/network handling and was interrupted; remote publication and fresh LFS retrieval unverified. Fetch current remote again before reconciliation; do not force-push. Retain Spine payload and unique historical ~102 MB build artifacts (no duplicates found in scanned matching-size active-worktree files). Retain separate active hardware-foundation PlatformIO home/unique Xtensa toolchain and pinned local recovery environment. Next: group regenerable caches/generated outputs into meaningful bounded retirement batches, check package versions and consumers, protect unique evidence/source and migration archive. User asked about manual bulk deletion; no blanket approval inferred. Coordinator recommends against deleting everything and favors a concise exact-path keep/delete inventory instead of repetitive individual cache audits. Local measurements are agent-reported, not independently inspected.

### First local retirement execution — 2026-12-03

Supersedes the first deletion proposal status below. Local measurements and execution are agent-reported; the coordinator has not inspected the local filesystem.

- Only two literally approved existing paths removed: old PlatformIO distribution archive directory (six SHA-256-matched copies retained in pinned environment) and historical checksum-only output directory. Both reported absent afterward. D: free bytes before 8,534,798,336, after 9,287,581,696; measured recovery 752,783,360 bytes. No builds or other removals. This is actual measured free-space gain, not the earlier logical-size proposal.
- The approved cache path as received by the agent did not literally exist (missing path separator); the actual older PlatformIO cache of 419,951,047 logical bytes was correctly left untouched. Coordinator recommends a separate explicit exact-path approval with literal code formatting, final active-use/dependency/reparse-point verification and before/after free-space measurement. No new deletion authorized by this record. Exact private paths remain in local report/conversation only.
- Historical approximately 102 MB output BIN, ELF, map, bootloader and partition image hashes recorded in local cleanup report; no matching hashes found among matching-size files in the scanned Folio candidate roots. Retain and archive first; limited scan does not prove global uniqueness. Separate PlatformIO home with distinct Xtensa toolchain retained because hardware-foundation handoffs reference Core 6.1.19 identity. Pinned local recovery/testing environment intact. Preserve migration archive, recovery tools, personal data and unrelated projects.
- Spine ZIP and verified staged LFS pointer retained locally. Checkout attempt stalled and was stopped without overwriting concurrent archive additions or force-pushing. Coordinator independently rechecked remote archive main at 566dfc089bbbe25c99719d462f83b69db4d85e93 and found no published Spine index entry. Upload and fresh retrieval still pending; investigate a bounded, low-storage metadata-only reconciliation and normal push, followed by selective LFS retrieval and checksum verification. Do not repeat a stalled full checkout or claim recovery based on pointer alone. Local cleanup report updated. Continue independent assessment of larger regenerable outputs; no additional deletion without specific approval.

### First local deletion proposal — 2026-12-03

This is an agent-reported retirement proposal, not an authorization or completed deletion. The coordinator has not independently inspected the local disk. Exact paths remain in the private local cleanup report and approval conversation, not public project notes.

- Source reconciliation and eight-image Spine privacy review remain complete. Local final selector superseded by stronger Cloud AWK implementation at 1c99136f8bde91fc4aeb8f77e4ff5b794e7c5f8a; no stale edits replayed. Spine sanitized bundle remains 388,839 bytes, SHA-256 `092f06d4fc5b68ed26db9390ed0b4e475a7b85db0a964f45ddb506ac47860aa5`, matching staged LFS pointer. Local archive commit not published. Coordinator independently rechecked private archive main at 566dfc089bbbe25c99719d462f83b69db4d85e93; no Spine entry in published index. Reconcile and push normally, then independently retrieve and verify all checksums before claiming preservation.
- First meaningful proposed deletion batch comprises older PlatformIO regenerable cache (419,951,047 logical bytes), older distribution archive directory (752,771,237 logical bytes; six archives SHA-256 matched to retained pinned environment copies), and historical checksum-only directory (40 logical bytes). Total 1,172,722,324 logical bytes (~1.09 GiB); actual allocated/reclaimed bytes unmeasured. Agent reports no reparse points or active PlatformIO use. Coordinator recommends the exact batch for explicit user approval, with final dependency/active-use checks before removal and measured free-space delta afterward. No deletion authorized by this note, none performed. No additional paths or parent directories may be removed under this proposal.
- Retain pinned recovery/test environment, separate XTensa toolchain home pending consumer verification, historical ~102 MB BIN/ELF/map/bootloader/partition evidence pending hash comparison and preservation, migration archive, personal books, simulator SD images, recovery tooling and other project workstreams. Keep Spine payload until archive recovery verified. Continue independent large-cache classification and preserve unique artifacts; no builds or unnecessary large copies. Local cleanup report updated per agent.

### Subsequent local preservation checkpoint — 2026-12-03

This supersedes older local-retirement readiness statements below. Local facts are agent-reported; coordinator has independently checked the published archive index and head, not the local filesystem.

- Source reconciliation complete: the Cloud AWK final RAM/Flash selector at eb60edac8e2b511074b95535227d0e2e3bb43749 strips ANSI, retains final summaries and rejects missing results; stronger than local grep/tail. Local selector and stale workflow/status documentation superseded, not replayed; local edits left untouched. Do not repeat source/SDK reconciliation.
- All eight Spine before/after simulator images reviewed locally: synthetic fixtures and simulator UI, no observed private identifiers. Sanitized evidence ZIP prepared, 388,839 bytes, SHA-256 `092f06d4fc5b68ed26db9390ed0b4e475a7b85db0a964f45ddb506ac47860aa5`. Staged LFS pointer OID and size matched; README, checksum and index changes in unpublished local archive commit `229622f1bf18f2036301c679dcf0a85b2f6e342c`. Push did not complete due to concurrent archive advance; archive retrieval and preservation are not complete. Coordinator checked current published archive head `566dfc089bbbe25c99719d462f83b69db4d85e93` (S3 Actions 47059049283 archival), with no Spine entry in current index. Fetch/reconcile with current archive tip, preserve other owners' entries, reverify staged LFS pointers and OID/size, push without force, independently retrieve and verify outer/inner checksums and ZIP integrity. Keep local payload until verified. Avoid exposing private paths or evidence publicly.
- Historical approximately 102 MB logical build directory contains BIN, ELF, linker map, bootloader, partition table and checksum; not disposable until hash-comparison and preservation of unique artifacts (including ELF/map). Separate checksum-only generated directory contains 40 bytes, no reparse point or active process found locally; eligible for inclusion in a future approval batch, not approved or deleted. No deletion or build occurred; no additional storage recovered. Migration archive (~9.09 GB logical) remains protected.
- Next parallel priority: bounded path-specific measurement and dependency/active-use/reparse-point checks of larger PlatformIO homes, generated build outputs, caches, simulator/toolchain files. Distinguish unique content and required physical recovery/flash tooling from demonstrably regenerable outputs; assess logical and allocated/reclaimable sizes separately, include shared/hardlinked content and reconstruction evidence. Produce first meaningful verified deletion proposal with exact private paths, sizes and exclusions; no deletion without specific user approval. Do not block independent cache classification on archive push conflict; no new builds or unnecessary large copies, local operations confined to designated D: drive.
- Coordinator also observed C3 published head `ec41033f6b0d8ca37a8927f9abf122798055cfb3` (test: verify simulator page content and CBZ navigation); this is a source observation only, no newer test results inferred. Local reconciliation does not require replaying historical edits onto it.

### Subsequent Picco validation checkpoint — 2026-12-03, 15:39 MYT observation

This checkpoint supersedes earlier Picco readiness, archive and QEMU assumptions below; earlier evidence remains historical.

- [Draft PR #4](https://github.com/toshio2011/folio-nooir/pull/4) is open, unmerged, targeting the S3 foundation branch. Published Picco head [dd109b4a](https://github.com/toshio2011/folio-nooir/commit/dd109b4a9a268ee1f6b3e0141a798dc04d82292e). Exact locally built and archived firmware source `0935d94c6447a32aa133dd08049b65c7d5cddc89`; app-only image 5,938,992 bytes, SHA-256 `a700f8d452c85cedf96138aa50ae2cb4844fd8a6291590c4609105b88bb4b6dc`. Not for flashing. Keep separate firmware/simulator profiles, unchanged shared Cloud configuration and pinned S3 tooling.
- Coordinator independently confirmed [Actions 47055861189](https://github.com/toshio2011/folio-nooir/actions/runs/47055861189) succeeded on `65d9904ee0ee8fe3cbdee73bad521100f425e896`, including both firmware and SDL2 jobs, identity/write guards, candidate verification, startup smoke and five-format reader lifecycle. The two subsequent commits modify only docs/picco/HANDOFF.md; follow-on [Actions 47057213918](https://github.com/toshio2011/folio-nooir/actions/runs/47057213918) also succeeded on dd109b4a (both jobs). Do not conflate the archived binary source with either CI source.
- Local SDL2 and CI lifecycle passed for EPUB, TXT, XTC, XTCH, CBZ (entry, page movement, exit/reopen); touch capture delta observed for first four, CBZ unchanged/inconclusive. Frontlight startup persistence passed in CI. FreeInk SDK host input, touch, battery/charger model and frontlight tests reported passing. Published handoff reports QEMU 0.9.3 Picco guest boot to Home and Library; Picco QEMU is now established as a reported startup-validation option, not full guest-reader or physical evidence.
- Private archive index independently confirms the Picco checkpoint under the existing S3 organization (archive head `92da273e6506f6f2c2b6e6ff77b1239c81c1c786`). Agent reports fresh-clone LFS retrieval, outer SHA-256, ZIP integrity and all 52 inner checksums passed; coordinator has not independently downloaded the payload. No public firmware binary distribution.
- [Handoff](https://github.com/toshio2011/folio-nooir/blob/dd109b4a9a268ee1f6b3e0141a798dc04d82292e/docs/picco/HANDOFF.md), [foundation](https://github.com/toshio2011/folio-nooir/blob/dd109b4a9a268ee1f6b3e0141a798dc04d82292e/docs/picco/FOUNDATION.md), [parity](https://github.com/toshio2011/folio-nooir/blob/dd109b4a9a268ee1f6b3e0141a798dc04d82292e/docs/picco/PARITY.md), [Cloud environment proposal](https://github.com/toshio2011/folio-nooir/blob/dd109b4a9a268ee1f6b3e0141a798dc04d82292e/docs/picco/CLOUD_ENVIRONMENT.md). Shared environment change remains owner-review only.
- Next: isolate CBZ touch with event/ready-state and known distinct-page assertions, expand Picco QEMU reader and persistence evidence where supported, review memory/input/frontlight/USB/SD/power gates, compare BOOX-specific stock recovery and app-only installation evidence. Preserve current checkpoint and all protected partitions; no physical flash, merge, public release or unguarded update path. Coordinate common S3 improvements with S3 owner, shared app with C3 owner; do not duplicate their work.

### Direction and ownership

One Nooir application, five intended devices, four proposed model-compatible firmware packages under a common version: combined X3/original X4 (C3, retain legacy naming), X4 Pro, X4 Classic, BOOX Picco (S3). Only existing released C3 support is established; the additional devices are experimental. Keep the Nooir renderer, themes, application and validated BLE behavior. Use board capabilities and shared interfaces rather than separate competing forks. Reading stability, memory and recovery safety precede visual enhancements. No stable merge, public firmware release, physical flashing or partition changes authorized by this handover.

| Owner | Published branch | Observed source head |
|---|---|---|
| 1.6.8 / shared application / C3 | `codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02` | `eb60edac8e2b511074b95535227d0e2e3bb43749` |
| S3 common hardware / Pro / Classic | `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127` | `b3abc55c796ed64bd7efa778b4e445eb3aa4b869` |
| Picco device adapters | `codex/nooir-picco-foundation-20261203` | `98d6cca5ea9e09887d32ba5c0da41cdbd9c8092a` |
| Local preservation / retirement | Separate local task, not a feature-development owner | Original C3 checkpoint `45a9f2cb44059e44e075a058a75ed2241d22b3bc`; local changes remain |

Heads above and the private archive index were checked via GitHub on December 3. Test, physical and local filesystem claims below are attributed to workstream reports and documented evidence; the coordinator has not independently rerun the binaries, retrieved LFS payloads or inspected the local disk.

### C3 / 1.6.8

- Subsequent read-only observation: C3 head advanced to `1c99136f8bde91fc4aeb8f77e4ff5b794e7c5f8a` (simulator Library selection detection from focus signal). This supersedes the earlier head in the table for C3 only; test completion at this newer commit is not established. The local seven-file comparison used eb60edac, so check any subsequent relevant changes before final disposition.
- Original development checkpoint `45a9f2cb44059e44e075a058a75ed2241d22b3bc`: reported 859/859 host checks and Original X4 firmware build (Actions [46844624822](https://github.com/toshio2011/folio-nooir/actions/runs/46844624822)). Final linked flash 6,068,661 bytes (92.6%), static RAM 69,252 bytes (21.1%); BIN 6,082,816 bytes, SHA-256 461a93cb183bf25f290c5b8c71bc6c66796fa56d500ace2a99a9b9e56ce29b3a. No physical validation.
- Cloud continuation initially at `4e76082cbdbca26632fbb0d2fa1902c85a220633`, now observed at the newer head above, whose commit stabilizes simulator selection and C3 QEMU diagnostics. Do not mistake initial baseline tests for tests of the new head. Current task completion and newest integrated validation results are not confirmed.
- Shared settings fix `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5` separates persistence from UI capability filtering. Touch profiles previously omitted fadingFix while semantic validation required it. S3 integrated the correction and guest migration/restart passed; do not implement a competing serializer.
- C3 owns shared UI/theme, library/reviews/favorites/collections/tags, Reader customization and per-book settings, independent status bars, stats/journal/calendar, shared BLE decoders and mapping profiles, localization/font/resource catalog, sync/Nearby/plugins, compatibility and format-specific reader behavior. Finish actual-page preview, regression/stress and remaining roadmap gates; retain C3 cpfont and investigate native fonts only after measured feasibility. Keep existing BLE admission, async cleanup, reconnect, IINE Mini and low-memory behavior.
- Use the [sanitized engineering handoff](docs/cloud/FOLIO_NOOIR_1.6.8_SANITIZED_ENGINEERING_HANDOFF_2026-12-03.md), [original X4 roadmap](docs/roadmaps/FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md), [CrossInk checklist](docs/roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md), [upstream adoption matrix](docs/roadmaps/FOLIO_NOOIR_1.6.8_UPSTREAM_ADOPTION_MATRIX.md), and [cloud build guide](docs/cloud/FOLIO_NOOIR_1.6.8_CLOUD_BUILD.md). Follow the sanitized handoff rather than publishing private local notes.
- C3 private archive first bundle still awaited according to current archive index. C3 Cloud owns archiving its own remote-generated checkpoint, local task owns unique historical local evidence.

### S3 Pro / Classic

- Pinned S3 SDK `4d01f71ec5f322987cad4a309684ae2f6f6dc047`; C3/base SDK `958720659ea289ae325e83db20049d0ea844800d`. Prior native TTF and static OTF/CFF Pro QEMU rendering/exit/reopen worked at earlier checkpoint; Classic CFF runtime and physical acceptance not established. Prior integrated CFF images consumed about 94.7% (Pro) / 94.6% (Classic) app flash. Keep source-specific memory evidence separate.
- Shared settings fix integrated at `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`; both experimental Pro/Classic builds succeeded. Actions [47035220774](https://github.com/toshio2011/folio-nooir/actions/runs/47035220774): 732/732 CTest and Classic SDL2 EPUB/TXT/XTC/XTCH/CBZ page turn, exit/reopen coverage. Earlier 725/725 plus Classic menu/button smoke at Actions 47029144961 is historical, not full format evidence.
- Pro QEMU SD write failure resolved by redirecting XDG data/config/cache directories into disposable `.cloud/qemu` paths. Reusable `scripts/run_s3_pro_qemu_settings_persistence.py` validates legacy migration with temp promotion, backup-only recovery and cold restart with byte-identical settings on firmware from 30fd6f7b. No firmware code change in this validation milestone.
- S3 published handoff at b3abc55c; clean working tree reported. Read [PORT_HANDOFF.md](https://github.com/toshio2011/folio-nooir/blob/b3abc55c796ed64bd7efa778b4e445eb3aa4b869/PORT_HANDOFF.md), [S3 feature parity](https://github.com/toshio2011/folio-nooir/blob/b3abc55c796ed64bd7efa778b4e445eb3aa4b869/docs/S3_C3_FEATURE_PARITY.md), [settings investigation](https://github.com/toshio2011/folio-nooir/blob/b3abc55c796ed64bd7efa778b4e445eb3aa4b869/docs/investigations/S3_QEMU_SETTINGS_MIGRATION.md) and S3 build/archive guides on that branch.
- Next: Pro five-format firmware QEMU and reading-position restoration; malformed/interrupted guest writes; native UI/publisher fonts, bounded PSRAM caches, flash/IRAM/heap headroom, touch/frontlight and Classic button/tilt adapters, BLE/USB/Wi-Fi/Nearby, SDMMC, refresh and power. No Classic guest QEMU machine established. Host, guest and physical evidence are separate.
- Keep common S3 hardware interfaces reusable for Picco. S3 owns shared native rendering, PSRAM, radio/storage/power lifecycle and device adapters for Pro/Classic. Do not independently implement Picco or repeat C3 Metalio research.

### BOOX Picco

- Branch and source head now independently observed, based on S3 b3abc55c. Foundation and parity docs exist: [FOUNDATION.md](https://github.com/toshio2011/folio-nooir/blob/98d6cca5ea9e09887d32ba5c0da41cdbd9c8092a/docs/picco/FOUNDATION.md), [PARITY.md](https://github.com/toshio2011/folio-nooir/blob/98d6cca5ea9e09887d32ba5c0da41cdbd9c8092a/docs/picco/PARITY.md). Latest observed commit connects peripheral capabilities and simulator adapters. Exact-source compilation, full simulator coverage, archive recovery and hardware acceptance not yet confirmed here.
- Upstream CrossPoint PR 3947 / merge 261726f6, later CrossPoint 1f641315, FreeInk 5cc4da3c, CrossInk d53849e1 and simulator 20ded4de are pinned in Foundation. S3 SDK pin already includes Picco profile. Reported profile: ESP32-S3, 16 MiB flash / 8 MiB PSRAM, 800x480 panel, TMA525C touch, side buttons and edge-driven slide switch, dual-channel frontlight, native 4-bit SDMMC/MSC. Hardware revisions, charging, physical insets, GPIO and recovery require acceptance.
- Build targets `nooir167_picco_exp`, `simulator_nooir167_picco`; keep outputs isolated. BLE HID disabled in initial baseline pending resource/lifecycle gates. Use stock partition constraints, PICCO identity marker, external app-only workflow and reject firmware writes; vendor bootloader, NVS, OTA data, safeboot and other protected partitions remain protected. Official stock recovery unverified.
- Picco agent owns device-specific adapters only, reuses S3 common foundation and C3 features, and should not duplicate shared BLE/font/UI or Metalio research. Next establish exact-source build, SDL2 startup and five-format lifecycle, input/rotation/frontlight/switch, settings persistence, resource measurements, validated recovery, separate guest/physical tests. No Picco QEMU hardware machine assumed.

### Upstream decisions

CrossPoint = compatibility and core hardware; CrossInk = selective Reader modernization, actual-page preview, sync, resource management and plugin concepts; FreeInk = hardware foundation; Metalio = additional UI/BLE/resource lifecycle reference. No wholesale upstream replacement.
- Metalio Plus `CloudZao/Metalio-E-INK4-Plus` pinned `2742932aa324ee3b08280068e1be2b961400969e`; sibling E-INK4 for SPI study. C3 owns the comprehensive investigation. Published adoption matrix confirms queued scope, not adopted code. Investigate HID report descriptors/decoders (Free 2, Free2-R unvalidated, Free3-R, Smart 1-E, HBTR002-X/003-X), deduplication, bounded event queue and generation invalidation, async stack cleanup; retain existing reconnect behavior rather than disabling saved preference after timeout. Visual dithering (8x8 shared Bayer texture), grouped settings, six-position visual status bars, independent margins, coalesced edits, typography, background workers, font SD/mount ownership, safe downloads/rollback. Plus S31/LVGL/parallel display is not a drop-in C3/S3 implementation. Verify per-component license, fonts and assets, retain attribution. Native ELF execution deferred; no proprietary cloud dependency.
- S3 and Picco consume relevant findings through owners, not duplicate comprehensive research. Shared features implemented once.

### Cloud environment / preservation

Use Cloud-first development. Existing S3 environment should be reused for all S3 profiles where compatible; separate build targets and artifacts. Dedicated reusable environment publication awaiting owner review as last reported. C3 Python 3.12.10 / pioarduino 6.1.19 and S3 Python 3.12.14 / pioarduino 6.2.0.post1 are distinct pins. Follow owning build guides and SDK hashes, not arbitrary upgrades. Current reported S3 unrestricted network policy and system CA/TLS verification; no TLS bypass. Picco initial environment lacks some build tools; CI installs shared pins and SDL2/Xvfb on Ubuntu 24.04. No new local toolchain required.
- Central private archive `toshio2011/nooir-artifact-archive`, observed head `9810903b50c56aaf4ce6c4506d2048137ed3afd5`. Index records S3 baseline/CFF checkpoint, 725 host smoke, settings-fix BIN/ELF, 732 Classic five-format validation and Pro three-case QEMU persistence. Latest guest bundle reported outer SHA-256/ZIP and 42 inner hashes verified from fresh checkout. C3, cross-device, MihonNooir and web emulator first bundles awaited at observed index. Picco use the existing S3 checkpoint organization per Foundation.
- LFS staging verifier `scripts/verify_git_lfs_staging.py`: require initialized filters, staged pointers, uploaded objects, independent authorized retrieval, outer/inner hashes and integrity. Prior ordinary ZIP blobs corrected forward-only; old blobs remain in history. No unauthorized rewrite. Archive meaningful reviewed milestones only, not every temporary build; no secrets, private images or personal data. Keep binary payloads private.

### Local retirement and handover control

Local SDK dirty state reported fully represented by patch at base 958720659ea289ae325e83db20049d0ea844800d; four modified files, reverse-check succeeded, committed patch SHA-256 3d2e37ac22cf8727bd1e6aff6431617a3f60b071e972a2d01e7857ec048b191f. No additional unique SDK commits/edits identified; do not repeat the completed investigation. Local Git LFS 3.7.1 and authenticated read-only private archive access confirmed; write/retrieval not yet performed. Local agent now reports comparison of all seven edited workflow/documentation files against C3 eb60edac completed: most local cloud-run status edits are stale and must not overwrite Cloud. The only possible remaining workflow difference is the final-size-line selector. Coordinator independently inspected newer C3 head 1c99136f8bde91fc4aeb8f77e4ff5b794e7c5f8a: original-X4 manifest workflow already strips ANSI escape codes, retains the last RAM/Flash summary matches and fails if either is missing. Compare exact local selector semantics against that implementation; no replay of stale edits. Representative Spine screenshots and evidence notes reviewed locally show generated simulator fixtures and controlled renderer comparisons, with no obvious private information in sampled images; full image-by-image privacy review, checksum packaging and upload remain pending. Two small historical build folders reportedly have no reparse points or running-process references; one contains a 40-byte checksum file plus a directory, the other about 102 MB logical files and still requires content classification. Neither is approved for retirement. The local cleanup report records this progress; detailed paths remain private. Next actions: finish selector equivalence and unique-source disposition; review/package all Spine evidence; complete one authorized LFS upload and fresh retrieval; independently classify generated outputs and present first verified deletion batch. Large PlatformIO, SCons, simulator and migration archive dependencies/allocated sizes remain unresolved. No upload, deletion or build occurred in this pass. Migration archive path discrepancy resolved locally; approximately 9.09 GB logical files retained; no exact allocated-space estimate or verified deletion batch. Earlier emergency cleanup reclaimed space, but latest audits deleted nothing. Do not conflate cloud reproducibility with preservation of every local artifact. No builds, no unnecessary large local copies, all local operations on designated D: drive. Preserve personal data, recovery/physical testing tools, unique experiments, other projects and cleanup records. Independently verify disposable caches and toolchains; exact paths, junction/active-use/dependency checks and reconstruction evidence before user-approved deletion. Detailed private paths stay in local records.
- Instruction tracking: user confirmed C3 received full Metalio prompt; adoption matrix confirms queued investigation. S3 reported it did not duplicate Metalio research. Picco full task plus environment guidance prepared; published branch confirms the workstream started, but exact prompt delivery not separately verified. Latest S3 continuation and local first-archive/deletion-batch prompts prepared, delivery not separately confirmed. Do not resend every prior prompt; compare published state and resume only unfinished work.
- Coordinator maintains this cross-workstream record; agents keep their own technical handoffs and roadmaps. No need for all agents to edit this file. Preserve historical decisions below, supersede stale instructions explicitly, record exact source/test layers and next actionable milestone. Keep MihonNooir and standalone Web Emulator separate and untouched; their own notes remain authoritative.

---

## Folio Nooir 1.6.8 original-X4 development — 2026-11-26

The active work is isolated on D: in `codex/folio-nooir-1.6.8-development`, based on checkpoint `f39bbd75568c74223217114825cad97c691047a5`. Follow the [dedicated 1.6.8 roadmap](docs/roadmaps/FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md) and [continuation checkpoint](docs/milestones/FOLIO_NOOIR_1.6.8_DEV_CONTINUATION_2026-11-26.md). The 1.6.7 official source and image remain preserved.

The first increment adds deterministic, fixed-size page-edge marks within the existing Spine rendering path and advances the dynamic spine cache version from 12 to 13. It does not alter layout packing, selection geometry, thumbnails, navigation, BLE, memory thresholds, or cover faces. Simulator captures and final candidate build are pending. Do not claim device refresh or performance parity from host/emulator checks.

Retain the personal 0–5 star rating in `BookStateStore`; reset preserves it. Current metadata overrides cover title, author, and synopsis only. Written personal reviews and book favorites do not exist yet and require bounded, lazy, backwards-compatible persistence design, separate from sleep-image favorites, imported metadata, and reading progress. Existing library filename sorting/search/status filters and recency shelves should be reused before adding scans or metadata filters.

The 1.6.7 adaptive BLE disconnect-render-cleanup-reconnect cycle, four memory thresholds, worker-owned shutdown, command retention, event-scoped recovery, NimBLE pools, watchdog/partial-initialization risks, and physical evidence provenance remain protected. Separate host, simulator, and physical results. No release, tag, merge, push, or flash is authorized.

## Combined X4 stabilization pass — 2026-10-09

The current pass keeps reclamation transition-scoped. ReadingStats entry
releases only RecentBooks-owned rebuildable cover-source state, popup state,
and the local `recentBooks` copy (including its per-book strings); the
persistent `RecentBooksStore` is retained. The local copy is restored once
after the stats child is destroyed, before the resumed shelf render. No normal
scroll, browse, cached page turn, or steady-state font path performs cleanup.

Settings BLE now has an explicit `TransitionSensitive -> ReturnPending ->
StableIdle` state and epoch. The old `hasPendingRenderWork()` predicate made a
BLE connected notification's own Settings redraw look permanently
resource-sensitive, causing connect/stop oscillation. Successful admission
consumes the transition; only a new explicit child/heavy transition can arm a
new stop. BLE-OFF remains inert.

Web/Transfer remains an exclusive-memory session: BLE admission is suppressed
for the complete session, rebuildable runtime caches are released once on
entry, and HTTP/Wi-Fi/server teardown completes before UI reconstruction and
normal BLE admission on exit. `/api/settings` uses a two-pass fixed-buffer
stream with a measured Web-only guard; schema and image/section semantics are
unchanged. The pass adds no timers, polling retries, per-frame cleanup, or
steady-state cache churn.

## X4 COM audit and bounded memory repair — 2026-10-09

The newest physical log confirms three independent return failures. The Reader
shared-cache owner is the global `SdCardFontManager` loaded-font set: its
`SdCardFont::releaseReaderCaches()` frees rebuildable advance, kern/ligature,
mini-glyph, and overflow state while retaining font registration/coverage. The
existing Reader-exit order also clears the built-in decompressor before this
shared release, proving the topology
repair: the physical case moves from about `98.7/22.5 KB` after renderer
shared release to `108.8/49.1 KB` after Reader shared-cache release. A new
one-shot deep tier may call that same audited release only after normal Reader
return cleanup fails, the Reader is quiescent, return-pending is armed, and a
cold/incomplete section or image/grayscale-scratch miss marked heavy work.
Fully cached normal page turns never arm it.

The repeated image-miss stop/start sequence is retained. The log shows the
connected heap shape returning to the same roughly `30.2/27.6 KB` state after
each NimBLE stop/start, without monotonic NimBLE-only erosion. There is no
safe event-driven coalescing point that avoids image semantics, so no change
is made to that behavior.

Stable Settings return now has one narrow, one-shot candidate: the global
built-in `FontDecompressor` page/hot buffers. It runs only after a
BluetoothSettings return has been armed and the Settings frame is stable; it
does not clear SD-font ownership or UI lists. The observed `99.6/34.8 KB`
case remains under the unchanged `98,304/36,852` admission floors until this
reclaim is measured on hardware. Wi-Fi Settings remains a separate low-memory
case and stays deferred; no stale Wi-Fi child owner was proven.

`ReadingStatsActivity::StatisticsSnapshot` owns the day/book/achievement
vectors and the per-book strings. The explicit Stats exit now releases that
snapshot before child destruction, then releases only the rebuildable built-in
font decompressor buffers, with diagnostics before/after each stage and at
child destruction/RecentBooks resume. The retained RecentBooks local
book/string copy is released only for the Stats child boundary and restored
once before the parent shelf render; persistent store data is not reloaded from
book metadata files.

Bookmark capacity reclaim, Reader-exit shared-cache release, the renderer
scratch decision, ImageBlock/PXC, Section semantics, Web settings, XTC,
BLE-OFF behavior, and the `98,304` free / `36,852` largest-block floors remain
protected. This pass is not flashed, committed, or pushed.

The final offline `gh_release` build completed successfully after the source
review: PlatformIO reports 61,396 bytes static RAM and 5,804,659 bytes linked
flash. The physical X4 validation checklist remains outstanding.

## Focused BLE stabilization pass — 2026-10-09

The Settings BLE stop was caused by `SettingsActivity::bluetoothResourceSensitive()`
being unconditionally true. Returning from `BluetoothSettingsActivity` therefore
made the parent Settings screen a resource-sensitive activity, so the centralized
lifecycle stopped NimBLE and had no stable parent-render event that could admit it
again. The pass now arms a one-shot return on the child result, keeps BLE blocked
through the Settings render, and admits it on the next event-driven lifecycle pass
only after the render work is complete and the existing 98,304-free / 36,852-largest
floors pass. BLE-off remains inert and `ensureStarted()` remains idempotent.

The repeated `reader_caps_a ... bm=0/16 bytes=960` item is
`EpubReaderActivity::cachedBookmarks`, a `std::vector<BookmarkEntry>` loaded by
`loadCachedBookmarks()`. `BookmarkEntry` contains the two bookmark strings,
percentage, and three cached position fields; the load path clears the vector and
reserves 16 entries even when the bookmark file has no rows. Its uses are the
quiescent diagnostics, menu visibility, load, add/remove/save, and current-page
flag paths. The BLE-return cleanup now swaps only an empty vector at the existing
one-shot quiescent boundary, after font/UI/CSS cleanup, and rechecks admission once.
Live bookmarks are never released; the vector rebuilds lazily on the next load or
bookmark action. The physical expectation is up to 960 bytes reclaimed.

The RecentBooks-to-Reader trace is now logged at request, before and after outgoing
RecentBooks destruction, before and after Reader shell entry, before and after
EpubReader entry, and after the first render boundary. The outgoing activity already
dies before EPUB/Section construction; the precise safe ownership fix releases only
the rebuildable `recentBooks` vector during `RecentBooks::onExit()` before thumbnail
source invalidation. No global shelf-cache purge was added. The fragmented case
remains safely deferred unless physical logs show a largest-block improvement.

ImageBlock/PXC behavior, Section build/suspend/cache semantics, Web settings, the
40-row scratch, Reader exit cleanup, XTC activity-specific safety, and BLE floors
remain unchanged.

## Uncached section post-persist release — 2026-10-08

After uncached section persistence, release builder-only state before BLE
return admission; cached page behavior must remain unchanged. The audited
section-local `BuildContext` owns the live HTML parser/Expat state, parser
scratch, page LUT, build path strings, and temporary HTML ownership. These are
destroyed after the committed `section.bin` swap; serialized pages retain the
resolved text/image layout needed by the current Section. The shared CSS
parser's rules are cleared at the same boundary, and its empty hash-bucket
capacity is now released only after the build context is gone. No live CSS
rules, current page, current Section, image state, font cache, or 40-row
scratch is released here. `section_post_persist_before_release` and
`section_post_persist_after_release` report the build-context and CSS-capacity
heap deltas. BLE floors remain 98,304 free / 36,852 largest; return-pending is
still one-shot and event-driven.

## BLE return polish — 2026-10-08

The restored 1.6.3 ImageBlock/PXC source-extraction, decode, draw, and cache
pipeline is protected and remains outside this BLE-only pass. BLE may stop
temporarily for heavy Reader work, but an enabled session that was running and
connected is now explicitly marked for automatic return after Reader becomes
quiescent.

The return policy is one-shot and event-driven per BLE-return event: normal
Reader idle disposable-font cleanup must complete first, admission must still
fail, and only then may the bounded return cleanup release UI-fallback font
glyph arenas and empty CSS parser bucket capacity. There is no per-page
reclaim, timer, polling loop, repeated retry, or current-page/section/image
purge. A fragmented failure remains pending quietly until BLE lifecycle state
creates a fresh return event. The 98,304 free-heap and 36,852 largest-block
floors are unchanged; diagnostics distinguish free-heap shortage from
largest-block fragmentation. The reusable 40-row grayscale scratch is retained
because releasing it would force a new allocation on a connected cached turn;
it is not counted as expected recovery.

BLE-OFF remains inert: no return-pending state, BLE thresholds, return cleanup,
or NimBLE work affects ordinary Reader behavior. Reader exit, sleep, Wi-Fi,
duplicate-connect joining, and one-shot BluetoothSettings deferral remain
separate lifecycle paths.

## Regression restoration — 2026-10-08

Roosevelt EPUB images physically worked before the BLE coexistence work. This
pass restores `ImageBlock.cpp/.h` to the canonical 1.6.3-compatible pipeline:
source resolution/extraction, tolerant historical PXC replay, original decode,
draw, and cache generation. The later exact-geometry/strict-length policy,
temporary-cache promotion, cache-invalidating replay changes, and image-path
telemetry were removed from the normal path. The P1 figure/full-page parser
work remains layout-only: it chooses page geometry and caption/page breaks;
the canonical ImageBlock still owns JPEG/PNG/PXC loading and drawing.

BLE remains a lifecycle concern. The FreeInk host's synchronous in-flight
connection claim is retained, application callers now report join/no-op rather
than duplicate starts, and BluetoothSettings render deferral is coalesced to a
single pending event until render completion. The latest on-demand Reader
glyph experiment was reverted to the proven normal font scan/prewarm behavior.
Reader-exit shared font/cache/scratch release, the reusable 40-row scratch,
BLE-OFF inertness, and the 98,304 / 36,852 admission floors remain protected.

Web `/api/settings` bounded diagnostics/streaming remain separate and were not
changed by this image restoration. Physical Roosevelt validation and release
sign-off remain pending for the rebuilt binary.

## Stabilization correction — 2026-10-08

The physical candidate `9A23C1D70A161F8492E43F349AD036A88B6EB1D266F776112DCD1A40C04DF1D5`
regressed BLE-connected cached Reader turns. Its `reader_cached_reclaim` records
showed zero bytes reclaimed and then deferred BLE stops, so that latest
pre-render reclaim experiment is being removed. The previous cached-page path,
40-row renderer scratch, Reader-exit shared-cache release, event-driven
re-admission, sleep cleanup, and unchanged 98,304 / 36,852 floors remain in
scope.

The on-device BluetoothSettings bug was traced to the parent Settings activity
remaining on the activity stack and keeping global BLE admission sensitive.
BluetoothSettings now ignores only that lightweight Settings parent after its
own render work is quiescent; a Reader parent remains protective. Manual paired
or scan connect requests join an existing in-flight request instead of issuing
duplicate `connect_start` attempts.

Roosevelt images still show placeholders, but the latest physical log contains
no `EPUBIMG`, `.pxc`, or source-recovery records. Diagnostics now cover the
parser's pre-PXC decisions and every ImageBlock/layout placeholder, so the
actual failing source/format/dimension/cache decision can be identified. The
self-healing PXC path is not claimed physically executed until those records
appear.

Web Transfer/browser Settings remains a P0 hard-reset path. Repeated missing
`thumb_226.bmp` probes are now covered by a fixed-size, session-scoped negative
cache on both library and thumbnail routes, with no synchronous thumbnail
generation. `/api/library`, `/api/library/cover`, `/api/stats`, and both
`/api/settings` methods emit bounded begin/complete heap and client diagnostics.
The current ELF maps MEPC/RA to `esp_cpu_wait_for_intr`, saved PC to
`esp_system_reset_modules_on_exit`, and MTVAL into FreeRTOS `prvIdleTask`; this
does not prove WebServer ownership and remains compatible with a panic/reset
after another task corrupted memory or stack.

## Project goal

Folio Nooir is a bookshelf-focused firmware fork of CrossPoint Reader for
Xteink X3/X4 devices. The primary goals are:

- responsive Library, Recent, and Finished navigation for large libraries;
- reliable EPUB reading, image rendering, clipping, and highlighting;
- direct CBZ reading with safe image/cache handling;
- conservative memory, SD-I/O, display, and power behavior on physical X3;
- feature parity between the native X3/X4 simulators and shared reader logic;
- a responsive independent Carousel theme and Folio shelf layouts with
  prepared HQ-cover support;
- on-device Reading Statistics and Statistics Sleep without adding work to
  reader/page-turn paths;
- no regressions in XTC/XTCH, TXT, sleep, web, dictionary, or existing reader
  workflows.

## 1.6.4 release-candidate checkpoint — 2026-10-07

The current Folio Nooir 1.6.4 checkpoint is being prepared on branch
`reconstruct/folio-nooir-1.6.4`. This checkpoint captures the integrated source,
tests, and documentation state; it is not a claim that the final physical BLE
validation has passed.

### P0 Web UI / Transfer

- The `HalFile::close()` startup assert in Transfer was traced to an ownership
  error and fixed with ownership-safe `closeFileIfOpen()` handling.
- Web UI / File Transfer was physically confirmed to open and work after the
  fix.
- The retained P0 memory work includes streamed `/api/stats`, no full stats
  duplication, reduced Settings descriptor copying, temporary upload buffers,
  library temporary-buffer reuse, thumbnail/client cleanup, WebSocket upload
  cleanup, complete Transfer teardown, and BLE re-evaluation after cleanup.

### Reader BLE lifecycle

The actual normal-page churn root cause was the unconditional post-input handoff
in `src/main.cpp`: `pollBle()` led to `bleHadActivityThisFrame()` and then
`bleinput::stop()` before Reader had classified the action. That unconditional
handoff and its pending flag were removed. Stable cached page turns should now
keep the running BLE host alive.

BLE is still deliberately stopped for resource-sensitive Reader paths:
initial unstable Reader open; section/cache build or miss; new-section
transitions; partial rebuilds; first-use image decode or cache misses; loading
UI; quality-recovery or full-refresh work; queued work while rendering is
occupied; exit/settings-triggered reflow; and Wi-Fi, Web UI, sleep, OTA, or
other resource-sensitive activities.

The `BLE wanted` and pending re-admission semantics remain intact: failed
admission does not clear pending intent, lifecycle events trigger
re-evaluation, and there is no polling loop. The memory floors remain 96 KiB
free heap and 36 KiB largest free block. Physical evidence showed repeated
NimBLE teardown/reinitialization to be the proven fragmentation amplifier; no
specific Reader cache was proven to be a permanent leak.

### P1 EPUB

The bounded P1 work remains present: small caps; `hgroup`; bounded `>` and `+`
selectors; verse hanging indents; letter roles; table captions; bounded
`colspan`; figure, `figcaption`, and full-page image handling; and CSS cache
version 14. The implementation keeps the performance rules: no DOM, no general
browser CSS engine, no deep or unbounded selectors, and the ordinary fast path
is preserved.

### P2 carryovers included in 1.6.4

- Empty CSS span/inline spacing now queues transient `padding-left` geometry
  onto the next real token. Line breaking, hyphenation, RTL reordering, and
  positioning account for it; no synthetic DOM token or cache-format change
  was added.
- KOReader oversized `getProgress()` handling uses a bounded 8 KiB streaming
  response buffer, rejects oversized, incomplete, or aborted bodies, and parses
  the bounded buffer directly without an extra retained `getString()` copy.
- No other P2 items were included in this checkpoint.
- The remaining P2 backlog is limited to items not already equivalent or
  superseded; broader parser, cache, global-per-book, and memory-policy changes
  remain deferred.

### Build and release-candidate checkpoint

- Version: **1.6.4**.
- Latest physical-test/release-candidate `firmware.bin`: **5,803,184 bytes**.
- SHA256: `7F9586900C9D4E4A5DA065E9E7E25AA155B9886795F1F8BB57B9E46D0D2EC2CE`.
- Build succeeded; flash/app slot is **5,789,035 / 6,553,600 bytes (88.3%)**.
- Static RAM is **60,996 / 327,680 bytes (18.6%)**.
- Linked components include **NimBLE-Arduino 2.5.1** and
  **BleKeyboardHost 1.0.0**.
- `git diff --check` was clean at the build checkpoint.
- Web UI physical validation passed; final BLE physical validation for this
  exact RC is still pending.

### Near-term roadmap

Next is the short physical BLE validation: cached page retention across pages
1–4; temporary drop and recovery when entering a heavy/new section; BLE return
after Transfer; and largest-block behavior. If that passes without a new
blocker, release 1.6.4 quickly rather than expanding scope.

Later 1.6.5 candidates are the remaining safe CrossInk/parser carryovers, a
regression/torture suite, more BLE controller UX/support, deterministic builds,
CBZ improvements, formal X3 validation, and X4 Pro/Classic work later.

The durable EPUB/CSS research record is
[`docs/EPUB_CSS_RESEARCH.md`](docs/EPUB_CSS_RESEARCH.md). It captures the
current Nooir parser/layout/cache baseline, the constrained-reader findings
from Microreader, CrossPoint, and PapyriX, known selector/inheritance and
malformed-EPUB gaps, memory/performance gates, torture fixtures, candidate
dispositions, and the phased research-to-implementation order. It is
documentation only and does not authorize firmware/source changes.

The Folio Nooir **1.6.3 development line is officially open** at checkpoint
`12e66d191fe87a0b0006305e2ea661528b4efb65`. Released 1.6.2 remains the
compatibility and measurement baseline; the first 1.6.3 task is the clean
flash/headroom audit. Opening the line does not itself change firmware
behavior, cache formats, dependencies, partitions, or generated resources.

Folio Nooir **1.6.2 is released** and is now the compatibility baseline. Tag `1.6.2` resolves to `25df494020874150a047e2a4b3be62c3e40151e8`; the known-good 1.6.2 firmware/source milestone is `85dda52a102163b40fd4a2ddfde65e6cdc23af36`. Any new source work belongs to the **1.6.3 development line**. The known-good
1.6.2 firmware/source milestone is `85dda52a`, which includes the current
dictionary, reader lifecycle, KOSync/Font Manager, and Spine work. The 1.6.1
EPUB work covers Arabic/RTL support, text shaping, fonts, layout,
malformed-EPUB recovery, bounded typography, EOF finalization, and warm
page-turn responsiveness. CBZ/Manga preparation and cache work remain future
planned phases; the complete deferred plan is preserved in
`docs/CBZ_MANGA_PLAN.md`.

## Current phase status and gate — 2026-09-24

- **Phase A — headroom/foundations:** FROZEN / COMPLETE.
- **Phase B — EPUB foundation/performance:** FROZEN / COMPLETE. Its B1/B2
  physical findings remain durable engineering context; the temporary
  profiling changes were removed and no Phase B optimization remains to be
  implemented.
- **Phase C — EPUB CSS correctness:** COMPLETE / FROZEN.
  - **C1:** deterministic source-order/per-property cascade — committed and
    physically validated on the old-model XTEINK X4.
  - **C2:** transactional CSS-cache publication — committed and physically
    validated through normal cache creation/reuse/reboot on X4; destructive
    interruption or power-loss testing is not claimed.
  - **C3:** bounded compound selectors — committed and physically validated
    on X4.
  - **C4:** per-property `!important` cascade — committed as
    `601b7005a0d8eb0f975ed0a77ee02f0fb9d4b12c` and physically validated on X4.
  - **C5:** targeted inheritance — not implemented; deferred because no
    meaningful reading failure was demonstrated.
  - **C6:** additional resilience hardening — not implemented as a separate
    Phase C slice; deferred into evidence-driven Phase D work.
- **Phase D — EPUB resilience + richer rendering:** NEXT / ACTIVE PLANNING.

Phase C is frozen at `CSS_CACHE_VERSION = 13` and
`SECTION_FILE_VERSION = 41`. It leaves a deliberately bounded CSS subset:
deterministic per-property source order, bounded specificity, repeated
selector blocks, ordinary inline styles, supported tag/class/ID compounds,
up to three required classes, class-token-order-independent matching,
per-property `!important`, importance > specificity > source order, supported
inline/important interaction, `display:none` cascade interaction, and
transactional CSS-cache publication. It is not browser-complete CSS and does
not claim descendant, child, sibling, attribute, pseudo, universal,
generic-AST, complete-inheritance, font-family, arbitrary-specificity, or
user-origin support.

Phase D must preserve bounded memory, incremental parsing, warm-cache behavior,
the section-cache lifecycle, low hot-path allocation pressure, minimal
unnecessary SD work, Arabic/Quran behavior, pagination, and the principle that
Nooir can get smarter, but not sluggish.

The integrated standalone Phase C validation EPUB passed on a real old-model
XTEINK X4. It covered 62 visual tests across C1/C2/C3/C4, hidden/display
behavior, cache reopen/reuse, and resilience. ZIP/container/XML structure was
checked; EPUBCheck was unavailable and is not claimed. No destructive power-
loss test was performed. The shared `gh_release` configuration compiles X3/X4
paths, but physical Phase C validation is X4 only.

Final C4 engineering state: 5,470,841 linked bytes, 5,484,688-byte
`firmware.bin`, 1,068,912 padded app-slot bytes remaining, and 53,448 bytes
static RAM. C4 versus C3: +3,176 linked flash, +3,168 padded bytes,
-3,168 app-slot margin, and 0 static RAM.

FreeInk is a real Nooir dependency through the `freeink-sdk` submodule. The
1.5.10 baseline uses the Nooir-specific FreeInk commit
`958720659ea289ae325e83db20049d0ea844800d` (`9587206`). Its only SDK diff is
`libs/book/FreeInkBook/third_party/tjpgd/tjpgdcnf.h`, changing
`JD_FASTDECODE` from `1` to `0` to use the portable Huffman path and avoid the
fast-path grayscale artifacts seen during Nooir validation.

## Authoritative development workspace

The workspace migration completed on 2026-09-18. The authoritative Windows checkout is now **`D:\fatiha\side`**. All normal Windows development and production `gh_release` builds must use that checkout.

The active Linux validation checkout is **`/home/fatiha/side-wsl`**, a clean native-WSL mirror of the D: source exposed to WSL at **`/mnt/d/fatiha/side`**. Simulator/build synchronization therefore flows:

`D:\fatiha\side -> /mnt/d/fatiha/side -> /home/fatiha/side-wsl -> simulator/build validation`.

The previous Windows location **`C:\Users\fatiha\Documents\side`** is intentionally retained as a pre-migration safety/reference checkout only. The previous dirty native-WSL checkout is likewise retained as **`/home/fatiha/side-wsl-pre-d-migration-20260918`**, preserving original HEAD `90c42ce35ad3cc594a8f70ebac6d7e05bc283ada`, its branch, modified state, and representative untracked font/test fixtures. Neither preserved location is an active workspace: do not develop or build there, sync over it, reset/clean it, or delete it. It may be inspected read-only for historical reconciliation.

Migration validation used branch `codex/folio-nooir` at `124581ff14db309ffca52c4d334fd08409b43d96`, with clean D: and fresh WSL states matching the remote at that checkpoint. Firmware version source was still 1.6.2, `SECTION_FILE_VERSION = 41`, and FreeInk remained exactly `958720659ea289ae325e83db20049d0ea844800d`. The fresh Windows toolchain is D-local Python 3.12.10 with PlatformIO 6.1.19 and `D:\fatiha\side\.pio-home`; the fresh WSL mirror validated with Python 3.12.3, PlatformIO 6.1.19, and SDL2 2.30.0.

Fresh migration validation produced a successful normal `gh_release` at **6,497,905 linked bytes**, **6,511,760-byte firmware.bin**, **41,840-byte final app-slot margin**, and **53,576-byte static RAM**. `simulator_x4` and `simulator_x3` both built and ran through Boot to RecentBooks without crashes/allocation failures; missing virtual-SD fonts/books/home-state messages were expected. The historical released 1.6.2 measurement remains **6,492,279 linked / 6,506,128 bin / 47,472 margin / 53,492 RAM**. Keep both records until the approximately 5.6 KB fresh-build discrepancy is explained; do not silently rewrite the historical measurement.

## Current repository state

Authoritative parent repository:

- Branch: `codex/folio-nooir`
- Published 1.6.1 release/tag commit:
  `2c817a73f1a1143d7f62ac1e768501280abacaa3`
- Known-good firmware/source milestone:
  `85dda52a feat: stabilize Nooir readers, sync and Spine Shelf`.
- Fetched remote Quran fixture commit: `e0478714 Quran Epub`; merge
  synchronization commit: `5efe0695`. The remote commit adds only three Quran
  EPUB fixtures and is not a new firmware baseline.
- Released 1.6.2 tag: `1.6.2` -> `25df494020874150a047e2a4b3be62c3e40151e8`
- 1.6.2 firmware/source milestone: `85dda52a102163b40fd4a2ddfde65e6cdc23af36`
- The completed 1.6.0 source, translations, README inventory, and related
  integration work are committed and pushed on this branch.
- The 1.6.0 source was integrated by merge `0f1bd556`; `b12f2732` added the
  dedicated 1.6.0 README summary and `ccddded2` is the latest README-only
  remote update.
- The former safety checkpoint `safety/1.6.0-carousel-layouts-hq` at
  `9c8e9751` is an ancestor of this branch.
- The normal/default PlatformIO environment has compiled successfully, and
  Carousel/HQ cover plus Statistics/Sleep behavior has been physically
  exercised on X4. The separate WSL mirror has also passed the current
  simulator smoke checks; it remains a separate validation checkout.
- The 1.6.1 release is complete. The current 1.6.2 milestone is known-good;
  documentation/release preparation and firmware publication remain separate
  operations.
- Current normal `gh_release`: linked flash `6,492,279 / 6,553,600` bytes,
  `6,506,128` padded `firmware.bin`, `47,472` app-slot bytes remaining, and
  `53,492` static RAM. This is `7,472` bytes above the preferred approximately
  40 KB release cushion.
- `gh_release_diag` enables `NOOIR_EPUB_DIAGNOSTICS=1` and
  `NOOIR_KOSYNC_FONT_DIAGNOSTICS=1`; it is diagnostic-only at `6,506,717`
  linked bytes / `6,520,560` padded bytes with `33,040` remaining. Normal
  `gh_release` does not enable those macros.
- Host suite: `211/211`; focused Spine suite: `13/13`; WSL
  `simulator_x4` and `simulator_x3`: pass and reach RecentBooks; physical X4:
  pass. Physical X3 hardware is not claimed. Windows simulator builds are
  blocked before compilation when `sdl2-config` is unavailable.

### 1.6.1 released baseline

The release retains the completed 1.6.0 baseline and includes the
reviewed Arabic/EPUB foundation and typography work. This includes Arabic
fallback, shaping/RTL integration, Quranic-mark bounds compensation,
malformed-XML recovery, generic block flow, bounded CSS typography,
EOF/page finalization, and the warm page-turn fast path. The section cache
version is `41`, with shaping and fallback contract discriminators retained.

Temporary physical missing-glyph and EPUB memory-pressure diagnostics were
used during investigation and have been removed from the release source. The
functional fallback, font grouping, and rendering fixes remain. Physical X4
validation covered the EPUB fixes and Arabic/Quran reading paths; physical X3
validation is not claimed here. Existing ignored build outputs are not release
assets unless their source and configuration are positively verified. The
separate WSL simulator mirror has unique branch/worktree state and must be
inspected before future synchronization; it must not be reset blindly.

The detailed CBZ/Manga preparation and cache plan remains deferred in
`docs/CBZ_MANGA_PLAN.md` and is not part of this EPUB release scope.

The remaining focused 1.6.2 investigation backlog is in
`docs/FOLIO_1.6.3_BACKLOG.md`. The current dictionary enhancement batch and
its successful-source behavior are documented there; no further feature
implementation is authorized from this context alone.

Nested `freeink-sdk`:

- Local branch: `nooir-1.5.10-tjpgd`
- Local commit: `958720659ea289ae325e83db20049d0ea844800d`
- `origin`: `https://github.com/toshio2011/freeink-sdk.git` (user fork)
- `upstream`: `https://github.com/Free-Ink/freeink-sdk.git` (official)
- Branch `nooir-1.5.10-tjpgd` is pushed to the fork and remote verification
  resolves it to `958720659ea289ae325e83db20049d0ea844800d`.
- The parent tree points `.gitmodules` at the user fork and commits the exact
  tested `9587206` submodule pointer. Do not update it to an untested SDK SHA.

The authoritative source tree is kept separate from the simulator mirror.
Scratch paths such as `.codex-*`, `_epub-inspect*`, `codex-work-monitor/`, logs,
probes, caches, binaries, and build output must remain untracked and untouched.

## CURRENT IMPLEMENTED FEATURES

### CBZ

- Native CBZ reader with ComicInfo.xml metadata, cover/thumbnail caching,
  metadata-first retrieval, and Library/Recent/Finished integration.
- Recent is updated when a CBZ is opened for reading, not when details or
  metadata are merely viewed.
- Fit Width, Fit Page, Landscape, Zoom, Reset View, page picker, RTL/LTR page
  order, per-book page bookmarks, and direct bookmark/page jumps.
- Bounded archive/page limits, path-budget checks, extraction limits,
  malformed-image handling, fail-soft placeholders, and transient-file cleanup.
- PixelCache replay, persistent atomic page staging, queued navigation,
  stale-candidate protection, and bounded read-ahead. X4 uses up to three
  pages; X3 uses a conservative one-page lookahead with memory/ownership
  checks.
- Fit Width, Landscape, and Zoom share the same page-cache identity. Landscape
  and Zoom use half-screen pan steps, while foreground navigation cancels or
  queues competing read-ahead work.
- Read-ahead status is shown in a reserved lower area with page/cache progress
  and a Next-ready marker. Cache misses show a lightweight progress state so
  the reader does not appear frozen.
- Reset Progress removes CBZ `progress.bin`; per-book Clear Reading Cache
  removes generated CBZ reader pages while preserving progress; global Clear
  Reading Data remains the broader shelf/progress/statistics cleanup action.
- Web transfer optionally normalizes progressive CBZ JPEGs to baseline JPEGs;
  baseline JPEGs and PNGs remain unchanged.

### EPUB and clipping

- Bounded JPEG/PNG/TJpgDec image paths with dimension/overflow guards,
  progressive/long-Huffman fallback handling, safe cache writes, and cleanup
  of incomplete PixelCache files.
- No full-resolution source framebuffer is allocated for large images.
- PixelCache replay and image failure handling are bounded and fail-soft.
- Clipping/highlight restoration preserves regular, bold, and mixed-style runs
  independently of the highlight overlay across save/load, reflow, and font
  changes.
- A shared long-operation indicator supports user-facing CBZ and EPUB loading
  without continuous animation or repeated e-ink refreshes.

### Library, Recent, and metadata

- Viewing synopsis/details, refreshing metadata, and cache retrieval do not
  create false Recent entries.
- CBZ/EPUB metadata and cover retrieval are cache-aware and metadata-first.
- Existing shelf snapshot, Recent, Finished, statistics, bookmarks, and
  clipping behavior is preserved.

### Retained readers, annotations, and device workflows

- EPUB remains the primary reflowable reader, with bounded image handling,
  typography/reflow caches, progress, bookmarks, clipping/highlighting, and
  KOReader-compatible progress synchronization.
- XTC/XTCH and TXT/Markdown retain their format-specific reader paths,
  progress, cover, sleep, and resume behavior.
- StarDict dictionary lookup remains available from reader settings and text
  selection, with persistent lookup history and bounded index preparation.
- Bookmark, clipping, highlight, Reading Summary, and per-book statistics
  workflows remain available from the reader and book-action surfaces.
- Wi-Fi setup, browser-based file transfer, Calibre Wireless, WebDAV, OPDS,
  OTA update support, and the web To-Do and Clock & Weather flows remain part  of the supported device workflow.
- Themes and settings retain independent layout, typography, orientation,
  refresh, sleep, dictionary, network, and device-configuration persistence.

### Synchronization and compatibility

- KOReader Sync accepts all successful HTTP 2xx responses, including bodyless
  successful updates, while still validating required progress payloads.
- The public default server is `https://sync.koreader.rocks:443`.
- Filename matching uses the existing filename identity and requires the
  actual filenames to match across devices. Binary matching retains KOReader's
  partial-MD5 content identity and requires identical files. The earlier
  apparent Filename incompatibility was caused by different filenames, not a
  hashing defect. Nooir ↔ actual KOReader interoperability is physically
  confirmed; do not change the Filename algorithm.
- Font Manager installation/download is physically confirmed; diagnostic
  identity markers and sync payload traces remain diagnostic-only.
- X3/X4 native simulator support, X3 geometry/profile handling, simulated X3
  tilt controls, compatibility scripts, and documentation are already merged
  in the parent history.

### Carousel, Folio, and cover caching

- The independent Carousel theme has persisted 3-Cover and 5-Cover layouts,
  circular navigation, safe 0/1/2/3/4-book handling, screen-derived geometry,
  mirrored trapezoidal side covers, opaque far-to-near draw order, and the
  existing graphical Library behavior.
- Folio Nooir Recent and Finished each have independent `3 Covers`, `4x2
  Grid`, `3-Cover Carousel`, and `5-Cover Carousel` choices. Folio Carousel
  rendering is restricted to the shelf region and does not replace the
  graphical Folio Library.
- Carousel centers and Statistics Sleep can use a valid explicitly prepared
  360px cover and immediately fall back to the existing 220px cover. Side
  covers, Folio shelves, and Statistics Books remain on 220px sources.
  Navigation and sleep never synchronously generate HQ covers.
- `Prepare Carousel Covers` is an explicit progress flow. Individual cache
  refresh can refresh an existing HQ file, while normal navigation and Library
  retrieval retain their existing behavior.
- Featured covers use the active Folio 3-Cover rendered geometry at runtime,
  preserve aspect ratio, and use the shelf-compatible 220px rendering path so
  Featured, 3 Covers, and the 4x2 grid remain visually consistent.
- Carousel performance work retains a six-entry source-handle cache, frame-
  local source protection against LRU eviction, unavailable-HQ probe caching,
  and shared perspective-rendering precomputation/fast paths without caching
  decoded pixel buffers or changing image quality.
- The optional Spine layout is available independently for Recent and Finished.
  It uses fixed bounded planning, deterministic widths/heights and
  White/LightGray/DarkGray tones, restrained spine styles, UTF-8-safe
  title/author rendering, title-only fallback, filename-stem fallback only
  when metadata is absent/malformed, shelf/plank/support styling, an optional
  decoration-only plant, pagination, and shared render/hit rectangles. Valid
  Arabic metadata remains Arabic and uses the existing font/Bidi/shaping path;
  it is not converted into a filename.

### Reading Statistics and Sleep

- Reading Statistics is a unified activity with Overview, Calendar, Books, and
  Achievements tabs. It persists daily reading time, sessions, and pages,
  keeps up to 730 days of daily history, calculates current/longest streaks,
  and derives twenty achievements without double-counting book totals.
- Overview includes the seven-day chart, totals, averages, and book/streak
  KPIs. Calendar supports bounded month navigation and daily intensity/details.
  Books uses circular navigation and cached 220px covers only. Achievements
  preserves the two-column X3/X4-safe layout where the display allows it.
- Reading Stats Sleep and Minimal Stats Sleep use bounded cached-cover layouts
  with valid 360px-to-220px selection, no generation/preparation during sleep,
  and aspect-preserving rendering. Legacy Cover Sleep, Cover Overlay Sleep,
  and Cover Clipping Sleep retain their separate full-screen crop/stretch/fit
  behavior.

### Settings, integration, and translation

- Carousel layout, Folio Recent layout, and Folio Finished layout are separate
  persisted settings with independent defaults, filtering, migration, and
  translations.
- The unified Statistics entry is integrated into Folio while per-book
  statistics, Reading Summary, bookmarks, and clippings remain available.
- New Carousel, Folio layout, HQ preparation, Statistics, Sleep, status, and
  achievement labels use the normal translation-source/generation workflow.
- PDF and FB2 reader support are not implemented; only feasibility notes are
  present.

### Web and power reliability

- Web To-Do saves reject overlapping requests, avoid duplicate submissions, and
  pause background refresh while the user is editing.
- Clock & Weather web actions prevent duplicate sync requests and show a
  progress state. Slow network operations feed the task watchdog; temporary
  station-Wi-Fi loss does not automatically end web mode.
- Power-lock transitions avoid redundant active requests and unnecessary
  frequency bouncing while retaining normal sleep/deep-sleep behavior.


## Post-1.6.2 upstream plan — 1.6.3 development line

Folio Nooir **1.6.2 is released**. Any new source change belongs to the **1.6.3 development line** unless explicitly scoped otherwise. The first 1.6.3 objective is to recover flash and preserve/expand heap safety before adding another large subsystem.

### Upstream sources and policy

Track CrossPoint Reader, CrossInk, InkPointX, CrossPDF (PDF architecture), and CrossLink (Bluetooth/X4 reference). Repeat an upstream-delta audit during each Nooir release cycle and classify work as **TAKE NOW / INVESTIGATE / LATER / SKIP / ALREADY COVERED**. Upstream is a source of fixes and ideas, not Nooir's target state; never wholesale-merge simply to catch up.

### 1. Flash recovery — first priority

The 1.6.2 production baseline is 6,492,279 linked flash, 6,506,128 padded firmware.bin, 47,472 app-slot bytes remaining, and 53,492 static RAM. With a preferred ~40 KB production cushion, this is too little headroom for casually adding OPDS, PDF, FB2, or Bluetooth. Before large features, generate a linker/map-level breakdown and audit compiled-in themes, bundled/fallback fonts, icons/assets, inherited unused activities, translations, web assets, duplicate theme/rendering code, dead linked functionality, LTO/garbage collection, and resources that can safely move to SD. Compare CrossPoint's SD-theme direction and CrossInk's font/build-size reductions. Keep Folio Nooir built in unless separately proven safe. Never enlarge/change the partition. Investigation target: recover meaningful headroom, ideally 100–200 KB or more, but claim only measured normal gh_release savings.

### 2. EPUB / fonts / images / memory

Read [`docs/EPUB_CSS_RESEARCH.md`](docs/EPUB_CSS_RESEARCH.md) before changing
EPUB/CSS behavior. It distinguishes existing Nooir equivalents from upstream
ideas and marks claims that still need source, fixture, or hardware
re-verification.

Re-diff Nooir against current CrossPoint and CrossInk before adding formats. Re-evaluate CrossPoint #3521 font-cache fragmentation, #3501 SD/SPI batching, #3398 / 9d2f234 packed Font Manager catalog, 3555ff5 image-fragmentation work, 06b5d5b SD-font ligature-view cleanup, and f4b4ff0 partial font-cache space-width recovery. Some older upstream ideas are already adapted in 1.6.2; never port them twice. Also compare CrossInk deferred SD-font discovery, debounced progress writes, streaming EPUB tables, framebuffer lending during indexing, cancellable pre-indexing, low-heap dictionary guards, overlay-image fixes, XTCH memory fixes, and font-cache release around overlay PNG work. Preserve cache version 41, pagination, Arabic/Quran rendering, image quality, and working KOSync unless separately tested evidence requires a change.

### 3. SD/SPI performance

Benchmark CrossPoint #3501-style SD/SPI batching because EPUB, CBZ, XTC/XTCH, covers, metadata, dictionaries, fonts, sleep images, and caches are SD-heavy. Measure before/after on X4 and treat it as an optimization candidate, not an automatic port.

### 4. XTC / XTCH

Keep Nooir's streaming/retained B/W-plane architecture. Diff current CrossPoint/CrossInk for concrete chapter-listing, token-scan, settings, memory, cache, or SD-I/O fixes. Prefer small isolated fixes and re-test XTC/XTCH after shared SD/image/font changes.

### 5. FB2 — strong candidate after flash recovery

Audit InkPointX FB2 in detail. Prefer normalizing FB2 into Nooir's existing reflow/chapter/layout machinery instead of shipping a second full reader, reusing typography, images, progress, bookmarks, statistics, dictionary/clipping, Arabic/Bidi where valid, and cache/lifecycle infrastructure. Prototype separately and measure flash/RAM before integration.

### 6. OPDS — after headroom exists

Audit CrossPoint and InkPointX OPDS for saved servers, search, pagination, authentication if present, direct download, cancellation, XML parsing, persistence, and library refresh. Prefer the smallest useful implementation. Measure linked flash and peak TLS/parser heap before deciding whether it belongs in normal firmware.

### 7. PDF — experimental branch, reflow first

PDF remains unimplemented. Compare InkPointX fixed-layout/raster/zoom with CrossPDF-style text/reflow and SD-prepared caches. For Nooir's novel use case investigate reflow/one-time SD preparation first so the existing reading experience can be reused. Keep fixed-layout raster PDF separate. Do not promise scanned/image-heavy or arbitrary PDF compatibility. Measure parser/raster flash cost, preparation peak heap/largest block, cache size, latency, and failure behavior.

### 8. Bluetooth remote input / BLE — research first, experimental implementation only

Do not treat this merely as "Bluetooth page turner support" and do not merge a full BLE stack into normal Nooir before flash/memory headroom exists. First perform a comparative BLE/HID audit across relevant XTEINK firmware implementations (including CrossLink, the Chinese X3/CrossLink lineage where source can be obtained, CrossInk, CrossPoint/current BLE work, CrumBLE/community implementations, and other working X3/X4 BLE firmware). Record the exact stack/library and build configuration used, supported HID report types, pairing/bonding, reconnect behavior, sleep/wake lifecycle, failure recovery, and how each implementation hands input to its UI.

The key research question is the **remote's actual input behavior**. Some remotes may emit simple keyboard/consumer-control clicks, while swipe-style/touch-oriented remotes may emit mouse/pointer movement, wheel data, press/release sequences, or another multi-report HID pattern. Nooir should eventually capture and decode the complete relevant HID report/sequence before deciding what it means. Do not prematurely collapse the first report into Next/Previous Page. Investigate a bounded pipeline such as: **BLE/HID transport -> raw report capture -> HID decoder -> bounded sequence/gesture recognizer -> normalized trigger -> configurable Nooir mapping -> existing Nooir action/input dispatch**. This should allow supported remote inputs to be mapped to useful actions without making the BLE layer EPUB-specific. A development/diagnostic BLE Input Inspector may log report type, usage/key/button, modifiers, movement/wheel values, press/release/repeat, and recognized sequence; it need not ship in production if its flash cost is undesirable.

Study **memory and battery architecture as seriously as compatibility**. For every firmware/stack, measure or determine linked-flash cost, static RAM, BLE initialization delta, idle-connected heap and largest free block, scan/pair/reconnect peaks, per-event allocation behavior, fragmentation over repeated connect/disconnect cycles, task/stack sizes, whether buffers/pools remain resident, coexistence with Wi-Fi, and whether BLE can be fully or partially released when disabled. Compare BLE-only host-stack choices and compile-time feature trimming rather than assuming the largest/default stack is appropriate. Investigate bounded/on-demand allocation and reusable pools only where they improve Nooir's actual measurements.

Battery/power study must include radio duty cycle, scanning policy and timeout, connection interval/latency/supervision choices where exposed, always-on vs reader-only/on-demand BLE, reconnect/backoff policy, CPU frequency/wake-lock behavior, light/deep-sleep interaction, whether a bonded remote can reconnect after device sleep/wake and remote power cycling, and the battery cost of leaving BLE enabled during a normal reading session. Avoid continuous aggressive scanning or needless CPU wakeups. Measure physical X4 battery/current behavior where practical rather than inferring efficiency from code alone.

Prototype BLE only in an isolated experimental profile/branch after Phase A establishes comfortable headroom. Compare at minimum: no-BLE baseline, BLE compiled but disabled, enabled/disconnected, scanning, connected-idle, active remote input, repeated reconnect, reader page turns, dictionary/menu use, EPUB/CBZ/XTC activity, Wi-Fi interaction, and sleep/wake. Validate button responsiveness and lost/duplicate/repeated events. X3 remains the shared resource budget; physical X3 support is not claimed without hardware evidence. The eventual goal is a small, robust **Bluetooth Remote Input** subsystem that understands the remote faithfully, maps inputs flexibly to existing Nooir actions, reconnects reliably, and has measured/acceptable flash, memory, and battery cost.

### 9. Quick Actions / UI Dark Mode

Quick Actions remain a good isolated candidate after flash/memory work: preserve the audited CrossInk model of one configurable trigger, five persisted actions, shared popup, context filtering, and existing Nooir dispatch. Full UI/System Dark Mode remains a larger separate project; Reader Dark Mode already exists.

### 10. 1.6.3 sequencing and evidence rules

Recommended order: **flash map/recovery -> EPUB/font/image/memory upstream delta -> SD/SPI benchmark -> small safe fixes -> Quick Actions if headroom allows -> FB2 prototype -> OPDS -> PDF experiment -> Bluetooth experiment**. This is planning, not authorization to implement all of it in 1.6.3. Every upstream adaptation must record source commit/PR, why Nooir needs it, whether Nooir already has an equivalent, measured flash impact, RAM/largest-block effect where relevant, regression risk, and affected X3/X4/shared tests. Never trade recovery safety, cache compatibility, Arabic/Quran behavior, or physical X4 stability merely to match upstream.

## AUDITED / PLANNED / FUTURE FEATURES

- Reader Dark Mode is implemented. Full UI/System Dark Mode is **not
  implemented** and remains deferred.
- Quick Actions are **not implemented**; they were audited/planned only and
  may be considered for a later release.
- There is no X4 Pro simulator target, and X4 Pro/S3 compatibility is not
  claimed without hardware evidence.
- PDF and FB2 readers are not implemented; only feasibility documentation is
  present.
- CBZ/Manga preparation and cache architecture remain deferred to the separate
  `docs/CBZ_MANGA_PLAN.md` audit. Existing direct CBZ reading is implemented.
- Ubuntu built-in font flash optimization, hyphenation flash reduction, further
  EPUB responsiveness/memory work, and remaining typography improvements are
  backlog investigations, not current release claims.

## Important decisions and constraints

1. **X3 safety is the baseline.** Avoid full-resolution buffers, concurrent
   decoders, background threads, aggressive SD activity, persistent CPU wake
   locks, or unbounded cache growth.
2. **Serialize foreground and prefetch work.** Foreground page rendering always
   wins. A stale or cancelled prefetch must release ownership before foreground
   cache work begins and must never replace the active page cache.
3. **Keep format-specific changes isolated.** CBZ changes must not alter EPUB,
   XTC/XTCH, TXT, or clipping behavior unless a shared fix is proven safe.
4. **Do not weaken safety guards for appearance.** Preserve image bounds,
   memory limits, cache validation, and failure cleanup even when an image is
   difficult to decode.
5. **Use explicit Git staging.** Never use `git add -A` in this repository;
   exclude scratch, logs, probes, generated caches, binaries, and build output.
6. **Submodules are separate release units.** Nooir pins one exact, tested
   FreeInk commit. Do not update the parent pointer to an SDK commit that is
   not reachable from the user's fork. Keep `origin` as the fork and
   `upstream` as official; do not push to official Free-Ink. Avoid a blind
   `git pull` inside the submodule.
7. **Explicit release actions.** Tags, GitHub Releases, firmware assets,
   flashing, and physical-device validation require an explicit request and a
   positively identified build/configuration.
8. **1.6.3 sequencing.** The released 1.6.2 behavior is the immutable comparison baseline. Start with flash-map/recovery and measured upstream memory work; do not change Arabic/Quran behavior, rendering quality, pagination, cache format, KOSync interoperability, partition layout, or user SD data without a separately approved task.

## Simulator workflow

The native simulator checkout is separate from the authoritative Windows
repository:

- WSL working copy: `/home/fatiha/side-wsl`
- WSL branch: `safety/wsl-cbz-before-carousel-merge-20260824`
- Supported environments: `simulator_x4` and `simulator_x3`
- Windows is the source of truth; synchronize Windows to WSL for simulator
  validation only.
- Do not make unique feature changes in WSL or assume parent changes are
  present there automatically.
- Before syncing future simulator work, inspect its branch, HEAD, tracked
  changes, untracked files, and simulator-specific configuration. Preserve any
  genuinely unique local simulator work; never reset it blindly.
- Current WSL validation reaches RecentBooks on both targets. Synchronization
  backups at `/home/fatiha/nooir-sim-sync-backup-20260917` are outside the
  repository and must never be committed. Windows simulator validation is
  blocked before compilation when `sdl2-config` is unavailable.
- Detailed setup, virtual SD-card usage, keyboard controls, tilt testing, and
  limitations are documented in `docs/simulator.md`.

## Key resources

- Main repository: <https://github.com/toshio2011/folio-nooir>
- Authoritative development branch: `codex/folio-nooir`
- 1.6.1 source checkpoint before release preparation:
  `c13eda8c490b53c0d787d641e144b4e1d332478b`
- Previous 1.6.0 safety checkpoint: `safety/1.6.0-carousel-layouts-hq` at
  `9c8e9751`
- GitHub source merge: `0f1bd556`; README 1.6.0 summary: `b12f2732`
- Native simulator checkout: `/home/fatiha/side-wsl` (separate from this
  Windows copy)
- Simulator guide: `docs/simulator.md`
- File/cache format notes: `docs/file-formats.md`
- Nested SDK: `freeink-sdk/`
- SDK fork target: <https://github.com/toshio2011/freeink-sdk>
- SDK official upstream: <https://github.com/Free-Ink/freeink-sdk>
- Upstream reader / CrossPoint reference:
  <https://github.com/crosspoint-reader/crosspoint-reader>
- CrossInk reference (reader, display, sleep, Bluetooth, and OPDS ideas):
  <https://github.com/uxjulia/CrossInk>
- InkPointX reference (FB2/PDF/OPDS and reader architecture):
  <https://github.com/yokki-vans/InkPointX>
- CrossPDF reference (PDF reflow/SD-preparation architecture):
  <https://github.com/davemessew/CrossPDF>
- CrossLink reference (Bluetooth and device workflows):
  <https://github.com/DaisonChun/crosslink>
- vCodex/Codex reference (display and firmware ideas):
  <https://github.com/marcoand75/cpr-vcodex-steroids>
- Flowe OS reference (clock/weather and utility UI ideas):
  <https://github.com/andrewjiang/flowe-OS>
- Xteink X3 upstream source/release reference:
  <https://gitee.com/daixinchun/xteink-x3/releases#release-v20260617>

Local test fixtures used during CBZ/EPUB investigation are outside the
repository and must not be copied into Git. Recheck their paths on the local
machine before using them.

## Recommended next steps

1. Treat tag `1.6.2` at `25df4940` as the released compatibility baseline and `85dda52a` as the known-good firmware/source milestone used for the recorded production measurements.
2. Begin Phase D with a short source re-check focused on malformed/problematic EPUBs, huge or hostile CSS/value cases, huge paragraphs, image-heavy behavior, tables/layout edges, low-memory failure behavior, and graceful degradation.
3. Use the failure ladder: full supported styling -> reduced safe styling -> default styling -> readable text. Revisit C5 inheritance only if a real fixture or book exposes a meaningful reading problem; C6-style hardening is evidence-driven.
4. Preserve the Phase A/B/C freeze boundaries, the partition, cache formats, Arabic/Quran behavior, KOSync interoperability, user SD data and the exact FreeInk pin.
5. Keep future changes scoped and measured. Every approved normal firmware change should be compared with the relevant clean baseline and report linked flash, padded `firmware.bin`, app-slot margin, static RAM, and relevant X3/X4 evidence.
6. Continue physical X3 validation when hardware is available. Preserve the separate WSL simulator workflow and do not treat simulator success as physical X3 evidence.

## Useful handoff checks

```text
git status --short --branch
git diff --check
git -C freeink-sdk status --short --branch
git -C freeink-sdk diff --check
git log --oneline --decorate -12
```

For any future change, first state whether it is CBZ-only, EPUB-only, shared,
simulator-only, or documentation-only. Keep the smallest safe change, verify
the affected path, and stop at the next unrelated blocker.

## Deferred Nooir UI refresh — design decisions captured 2026-09-19

This is a **post-Phase-A / later implementation phase**, not authorization to start the large UI rewrite now. Finish the original 1.6.3 flash/headroom, memory, regression, and physical-X4 work first. Recovered headroom is a safety margin first and a feature budget second. X3 remains the resource budget for shared UI.

### Non-negotiable preservation contract

The UI refresh is a **presentation project, not a functionality-reduction project**. Preserve all existing information, actions, button mappings, short/long presses, touch gestures, tabs, popups, paging/scrolling, conditional states, status indicators, Back behavior, selection wrapping, orientation behavior, and dynamic button hints unless a separate change is explicitly approved. Before changing or mocking any screen, inspect the actual current Nooir activity/source and make a behavior/information inventory. Existing source behavior wins over generated mockups.

Generated mockups from the 2026-09-19 exploration are visual references only. They repeatedly invented controls, labels, rows, summaries, and footer actions. **Do not implement invented mock content.** In particular, utility screens must use their real current rows/states and real mapped footer labels.

### Visual direction

Keep Nooir's existing identity: monochrome/e-ink geometry, thin rules and dividers, strong typography hierarchy, restrained spacing, simple line/rectangle icons, soft selected rows, compact status/value presentation, and existing cover cache. Prefer reusable primitives over bitmap assets. Avoid texture packs, custom bitmap icon packs, animations, extra full-screen framebuffers, or redraw-heavy effects. Use chevrons only for genuine submenu/detail/selector behavior; booleans may use compact toggle/check visuals; direct/cycled values remain right-aligned without implying a submenu.

Create/reuse a small shared Nooir presentation layer where it actually reduces duplication (header, section title, row, selected row, divider, popup, tab, progress, metadata, button hints). Every visual addition must be measured for linked flash, RAM/largest free block where relevant, redraw cost, button responsiveness, and X3/X4 parity.

### Screens already Nooir — protect their composition

- Library, Recent, and Finished remain recognizably as they are. Keep Featured Book, the middle book-display section, compact statistics, tabs/navigation/actions/info, and existing behavior.
- Existing middle layouts remain. The requested Spine addition means a **2-row Spine View** in the middle book section, not a replacement shelf/theme. The current Spine implementation must be traced/extended because the audited planner/rendering appears to provide one shelf row; do not claim two rows until implemented and tested.
- Existing Statistics information architecture remains: Overview, Calendar, Books, Achievements, with the current selection/navigation/touch/button behavior. Polish it; do not replace it with a new dashboard.
- Existing To-Do information architecture and actions remain. No dates, categories, notes, subtasks, Today/Upcoming tabs, or due dates were approved.

### Special UI treatments approved for later implementation

- **Reader Menu:** floating Nooir panel over the visible book page, retaining every current action and its conditional visibility. Same brain, new clothes. No action may disappear merely because a mock moved it.
- **Reader Settings/Text Settings:** may share the reader-overlay family; retain the real tabs (Font, Size, Layout, Style, Dict., Controls), live book preview where technically safe, and current behavior.
- **Dictionary result:** floating panel over the book where feasible. Show real dictionary/source information above the headword, real plain-text StarDict definition, source/page status, and the activity's real dynamic four-button hints. Do not invent pronunciation/audio/synonym/source tabs.
- **Book Info:** evolve Synopsis into Book Info while preserving full synopsis paging/navigation. Approved additions are cover/title/author, useful real metadata, real progress/statistics where available, and editable star rating. Prefer Nooir-owned rating metadata rather than modifying the EPUB.
- **Statistics:** retain the exact existing four-tab structure and data; apply Nooir polish only.
- **To-Do:** retain the exact current task model and eight-option action popup; apply Nooir polish only.
- **Main Settings:** retain exactly the four persistent categories Display / Reader / Controls / System and their real conditional rows/actions. Preserve tab-level/list-level Back and Confirm semantics. Footer labels are dynamic and must come from the existing mapped-input behavior, not a hard-coded mock.
- **Reading Stats Sleep / Minimal Stats Sleep and To-Do sleep presentation:** include existing sleep-screen variants in the visual refresh, but inspect the exact current renderer first. Preserve existing content/functionality. Custom sleep images remain custom.

### Shared utility treatment

Wi-Fi/network, KOReader Sync, OPDS, OTA/update, Font Manager, keyboard, shared popups/dialogs, file browser, and other utilities do **not** need bespoke redesigns. Give them the shared Nooir visual language while retaining each activity's existing state machine, content, actions, and mapped button hints.

Source-audited examples that must be preserved:

- **Wi-Fi:** scanning/auto-connect, saved-network ordering, network list, hidden network entry, password keyboard, connecting, save-password prompt, forget-network prompt, failure handling, retry/rescan, signal/encryption/saved indicators. Network-list mapped hints are Back / Connect / conditional Forget / Retry; other states use their own existing mappings.
- **KOReader Sync settings:** exactly Username, Password, Sync Server URL, Sync Device Name, Document Matching, Send Metadata, Sync Behavior, Sign Up, Authenticate. Preserve the real right-side values/status and Back / Select / Up / Down mapping. Do not add Enable Sync, Sync Now, Last Sync, or Sync Help from mockups.
- **OPDS server settings/list:** preserve saved server rows plus Add Server, Download Folder, Filename Format; editor fields are Name, URL, Username, Password, with Delete for an existing server. Preserve browser/search/download/error/loading flows. Do not add invented catalog-management menu rows from mockups.
- **OTA:** preserve the existing check / confirmation / Cancel-or-Update / progress / no-update / failure / completion / restart flow.
- **Font Manager:** preserve the existing online family manifest/list, Download All/Update All when applicable, per-family download/update, progress/error/completion, Wi-Fi handoff, and memory safeguards. Do not add an invented top-level font menu.

### Resource and implementation gates

Do not start the large UI implementation until Phase A proves comfortable production headroom. First recover/measure flash, then prototype one representative shared-style screen (Reader Menu is a good high-value candidate), compile A/B, and benchmark physical X4 plus X3/X4 simulators. Overlay designs must not assume an extra full-screen framebuffer; reuse the existing rendered page or another bounded strategy only after measurement. Preserve fast paths such as DictionaryWordSelect's lightweight highlight snapshot/FAST_REFRESH and OTA/network render throttling.

The goal is: **make Nooir look much more like Nooir while keeping it lightweight enough for X3 and at least as responsive as it is now.**

## BLE research dossier

The detailed Bluetooth Remote Input research, HID-capture architecture, firmware comparison notes, memory/power test matrices, evidence gaps, and future implementation sequence are preserved in [`docs/BLE_REMOTE_RESEARCH.md`](docs/BLE_REMOTE_RESEARCH.md). Treat that dossier as research input only; re-audit upstream refs before implementation because BLE stacks and firmware branches may change.

The BLE research is intentionally ecosystem-wide rather than limited to obvious page-turner forks. See [`docs/BLE_ECOSYSTEM_SURVEY.md`](docs/BLE_ECOSYSTEM_SURVEY.md) for the 47-entry catalog screen, additional BLE lineages, transferable memory/power/input patterns, and the expanded future audit queue.

## 1.6.4 stabilization continuation — 2026-10-08

The reconstructed local checkout is on `reconstruct/folio-nooir-1.6.4` at
`d9af683b6f9758c479fefe43aaecc0460c0b5803` (`Prepare Folio Nooir 1.6.4
release candidate`). This commit is the pre-final-fix safety checkpoint. The
working tree must not be reset or discarded; `sdkconfig.gh_release` is the
intentional untracked build configuration.

The unconditional post-input BLE teardown was removed before this checkpoint.
Physical evidence confirms the important cached-page behavior: BLE reconnects,
normal cached EPUB pages render, and BLE remains connected. Do not restore a
BLE stop after every page turn. The remaining BLE issue was the 8,000-byte
grayscale strip scratch allocated per tiled grayscale render while NimBLE was
resident, followed by poor largest-block recovery. The final-fix direction is
to reserve one reusable renderer-owned strip scratch during reader heavy setup,
reuse it for cached pages, release it before section/EPUB teardown, and only
gate a render when the scratch cannot be guaranteed. A local fallback remains
bounded and narrow.

Measured BLE admission floors remain unchanged: 98,304 bytes total free heap
and 36,852 bytes largest free block. Physical logs show that total free heap
can recover to roughly 98–102 KiB while the largest block remains around
34,804, 25,588, or 21 KiB; this is why cold admission can correctly fail. The
source proves existing rebuildable font/page/CSS cleanup boundaries, but the
exact allocator owner of every surviving hole is not proven by source alone.
BLE intent must remain wanted/pending after a failed floor check and be
reevaluated at real lifecycle transitions, never by polling.

BLE OFF is a required BLE-less mode: no NimBLE init, connection/reconnect,
admission-floor decision, pending work, BLE-specific render teardown, or
BLE-only memory reservation may affect the device. Turning BLE off at runtime
must stop NimBLE, release its resources, and clear pending intent; turning it
back on may re-enter normal admission. Home, Recent/Library, Reader,
Reader Settings, main Settings, sleep, Transfer, Web Settings, and Reading
Stats must remain ordinary BLE-less behavior.

The Web Settings and Reading Stats symptom is a full device reset, not a
normal Wi-Fi disconnect. Two patterns remain recorded: a degraded post-Reader
heap with repeated missing `thumb_226.bmp` activity, and a fresh-boot
immediate-Transfer reset before the normal server memory log. The pre-final-
checkpoint `gh_release` ELF matched the reported SHA256 prefix `b27d8dfff`;
`0x40389af6` and `0x40389ae6` resolve to `esp_cpu_wait_for_intr`, while
`0x4038e3b0` resolves to FreeRTOS `prvIdleTask`. The rebuilt candidate is a
different ELF and must not be used to decode that older panic. These addresses
do not identify an application WebServer root cause without the panic
reason/backtrace. Existing route streaming and ownership fixes remain
preserved. WebSocket shutdown now clears
the static callback trampoline before synchronous close callbacks, and missing
thumbnail 404s receive a short deterministic negative cache while valid cover
retrieval remains intact.

Do not call this release-ready until the new candidate passes physical BLE-on
cached-page, heavy-section/pending re-admission, BLE-OFF, and Web UI/Transfer
reset tests. Do not flash, commit, or push the final fixes automatically.

## 1.6.4 second stabilization pass — 2026-10-08

The first reusable-scratch candidate removed the physical `OOM: grayscale strip
scratch (8000 bytes)` failure and improved largest-block recovery to about
57,332 bytes after CSS cleanup. It still left Reader idle at roughly 97,756
bytes free / 57,332 largest, just 548 bytes below the unchanged BLE admission
floor of 98,304 bytes. Reader destruction returned about 9.3 KiB, consistent
with the session-long 8,000-byte scratch plus activity overhead; the source
confirms that the scratch was `displayWidthBytes * 80` rows.

The second candidate changes only the Reader strip geometry: the existing
band loop now uses 40 rows, so the reusable allocation is
`displayWidthBytes * 40` (about 4 KiB on the 800-pixel panel). The renderer
already handles arbitrary final bands and streams each band to the controller,
so AA/polarity behavior is unchanged while idle Reader should recover about
4 KiB of useful margin. The session scratch is still released before Reader
section/EPUB teardown. BLE floors and lifecycle semantics are unchanged.

The post-`connected_idle` `connect_start` was audited. The automatic host poll
queues a reconnect only when the live host is not connected, not already
connecting, and not scanning, after the permission callback allows it. The
application cold-start path is also gated by `!BleHid.isRunning()`. With no
complete log proving a redundant request, no BLE lifecycle rewrite or
speculative reconnect change was made; a later `connect_start` remains either
a real link-drop recovery or a deliberate direct settings request until the
physical log distinguishes those cases.

Sleep overlay PNG allocation remains behaviorally unchanged. Source inspection
shows PNGdec embeds a 32 KiB zlib window, inflate state, a 16,416-byte row
buffer, palette, and file buffer in each `PNG` object. That explains why a
contiguous decoder allocation can fail near a 57 KiB largest block despite
102–108 KiB total free, but the exact capability pool is not yet physically
proven. Decoder-failure telemetry now reports `sizeof(PNG)`, configured row
buffer, and free/largest values for default, internal 8-bit, DMA-capable, and
generic pools. No custom sleep image support was removed or blindly shrunk.

This candidate remains not release-ready until physical validation confirms
+Reader idle margin/BLE re-admission, repeated section transitions, BLE OFF
+inertness, the duplicate-connect interpretation, and sleep PNG diagnostics.

### Third stabilization pass — 2026-10-08

The latest physical run confirms that the 40-row reusable grayscale strip
removed the old 8 KiB scratch OOM and allows BLE to reconnect inside Reader
after the initial CSS cleanup (about 101,852 free / 65,524 largest). It also
shows a separate heap-shape failure: repeated BLE-connected cached/heavy page
turns progressively reduce the largest block, with the connected session
reaching about 5,612 bytes minimum free. After BLE stop and idle cleanup,
total free recovers but the largest block remains fragmented.

The strongest physical signature is an exact approximately 30,708-byte
largest-block ceiling across Reader exit: section release, EPUB release,
disposable-font release, and activity destruction all leave that ceiling in
place. RecentBooks then settles around 90–94 KiB free / 30,708 largest,
versus a clean baseline near 103 KiB / 65.5 KiB. Reader exit therefore was
not a hard recovery boundary. The 59,456-byte sleep-PNG decoder allocation
failure is now treated as a consequence of this fragmentation, not an
independent PNG design problem.

Source ownership audit identifies the most credible pinning owner: the global
SdCardFontSystem/font-manager retains Reader-built advance tables and lazy
kern/ligature data after disposable font cleanup. These allocations are
created lazily by page layout, can occur while NimBLE is resident, and outlive
both bleinput::stop() and EpubReaderActivity destruction. The static
ImageBlock pixel cache and global renderer state remain monitored suspects,
but their normal render guards release their temporary buffers. Physical
attribution to the exact 30,708-byte block is not yet proven until the new
before/after diagnostics are captured.

The lifecycle fix adds an explicit Reader-cache release after section/EPUB,
disposable-font, renderer scratch, and ImageBlock teardown. It clears
Reader-built font advance/kern/ligature/mini caches while preserving font
objects, coverage, registrations, and rebuildability. Reader exit now logs
heap shape at BLE-connected cached render, BLE stop, idle cleanup, every exit
stage, shared-cache release, activity destruction, and RecentBooks activation.
The NimBLE source audit already shows end() disconnects, deletes the client,
and calls NimBLEDevice::deinit(true); no BLE rewrite is justified without
physical before/after evidence.

### 1.6.4 fourth stabilization pass — 2026-10-08

The next physical evidence to address is BLE coexistence inside Reader, not
Reader exit: connected idle is commonly about 29–32 KiB free and cached/light
turns can consume more than 10 KiB, fragmenting the largest block and causing
BLE stop/reconnect cycles. The source audit found no retained previous Page
object to discard. This pass therefore adds a BLE-ON/runtime-only, headroom-
gated reclaim before cached/light renders. It releases a residual ImageBlock
pixel replay slot, previous-page footnote/highlight vector capacity, and
rebuildable SD-font glyph/bitmap/overflow arenas. Section layout, current page
state, EPUB ownership, CSS/parser state, stable-page data, font registration,
coverage, and essential metadata remain resident. If the local runtime policy
still fails after that bounded reclaim, the existing event-driven BLE stop and
render retry is used as the last resort. The cold admission floors remain
unchanged at 98,304 free / 36,852 largest.

BLE-OFF remains inert: the new policy is called only for an enabled, running
BLE host and a cached/light page, with no BLE-specific reclaim, render gate, or
fallback stop in the disabled path. It does not add polling or delays.

The Roosevelt `img_9_13.pxc` / `img_9_14.pxc` evidence is an invalid-cache
failure path, not proof that raw image size is too large. PXC v1 is the
historical four-byte width/height plus exact 2-bpp payload format and has no
separate version byte. Invalid geometry or exact-length mismatch now closes,
removes, and reports the cache; the original EPUB source is resolved or
re-extracted, decoded to the current page, written to a sibling temporary PXC,
atomically promoted, and validated before reuse. Bounded per-session failure
memoization remains in place. Diagnostics identify cache invalidation/removal,
source extraction, decode format/dimensions/heap, cache promotion, and source
render success. Hardware validation is still required to prove Roosevelt
images render on the target.

### Targeted stabilization continuation — 2026-10-08

Physical evidence from candidate firmware SHA256
`DB5CC1B2ED39022757CA5A524B703E90F4D9A167CA65353B00E3D826BD148F4E` and ELF
SHA256 `291E92734A8C2E286E73242397397425C6A6DB5D53EED6E3D1D7F7EB32117AC7`
shows cached BLE-connected Reader rendering falling to 1,128 bytes and later
704 bytes minimum free heap, then recovering at idle to roughly 29 KiB free /
26 KiB largest. Treat this as transient render pressure. BLE direct connection
inside BluetoothSettings passes; duplicate `connect_start` remains. Roosevelt
reaches `decision=image_block` for `OEBPS/image_rsrc587.jpg` with an existing
464x287 PXC cache, but the downstream replay/draw result is still unknown.
The `/api/settings` route begins near 34.7 KiB free / 22.5 KiB largest and
resets before completion. Reader-exit recovery still passes.

The continuation skips only the expensive font scan/prewarm on BLE-connected
cached pages and preserves the original BLE-OFF path. It claims BLE connection
ownership synchronously, logs one `connect_join_inflight`, traces PXC replay to
actual framebuffer writes, requires exact cache geometry/length, and replaces
the settings GET dynamic JSON document with a reusable 256-byte direct stream.
The Reader-exit boundary, shared cache release, 40-row scratch, BLE floors
98,304 / 36,852, BLE-OFF inertness, thumbnail negative cache, and existing
P0/P1/P2 fixes are not to be broadened or removed. Hardware validation remains
required before any release decision.

### Reader advance-workspace / Web teardown follow-up — 2026-10-09

The latest X4 report identifies a late-Reader `SdCardFont` topology failure.
`buildAdvanceTableRange()` previously requested a fixed 4,098-entry
`uint32_t` array (16,392 bytes) once per paragraph during uncached layout,
regardless of paragraph length. It now sizes that transient workspace to the
UTF-8 byte upper bound (capped at the unchanged 4,096 unique-codepoint limit),
checks the largest block before allocation, and memoizes a failed size per font
until topology improves or an explicit font-cache release occurs. No advance
table or mini-font cache is purged on ordinary cached page turns. Mini interval
allocation failure leaves the font on its stub view; its failed interval arena
may be gone while unrelated retained glyph/bitmap arenas remain, and later
glyph/read-order failures perform the existing full mini-arena cleanup.

Web teardown is now instrumented by owner (HTTP/request handlers/WebDAV,
WebSocket clients, UDP, upload/global state, DNS, mDNS, Wi-Fi scan state, and
radio deinitialization). Arduino's `WIFI_MODE_NULL` implementation already
stops and deinitializes the ESP Wi-Fi driver; no second raw deinit is added.
Home/RecentBooks transitions prepare this teardown before constructing the
replacement activity, and ActivityManager logs the post-stack
`exclusive_exit_clean` boundary. BLE remains Web-exclusive through teardown and
replacement UI entry.

`GET /api/settings` now walks static descriptors by reference and serializes
the dynamic sleep/font options directly, avoiding per-request copied
`SettingInfo` vectors and captured family-name copies. It retains the fixed
256-byte writer and exact Content-Length pass. Its Web-only admission floor is
20 KiB free / 8 KiB largest; the physical 10-refresh and full Web-exit checks
remain outstanding. This source pass does not alter EPUB image/PXC, section
build/suspend/cache semantics, XTC, BLE floors, or BLE-OFF behavior. The
separate BLE HID canonical-navigation changes in `MappedInputManager.cpp` and
`OptionPopup.h` are preserved in the same working tree and included in the
release build.

While Web-exclusive mode is active, ActivityManager now skips its recurring SD
UI-font load service; released fallback arenas are not recreated by the main
loop. The normal loader resumes after Web teardown and replacement UI entry.
Settings POST uses the same allocation-stable approach as GET by visiting base
settings by reference and applying dynamic keys directly.

### Physical stabilization follow-up — 2026-10-09

The Stats/Calendar parent-return path had two distinct defects: ActivityManager
held `RenderLock` while RecentBooks rebuilt state through a helper that
re-entered that lock, and the saved shelf framebuffer could still be treated as
valid after Stats had overwritten it. Restore now copies the in-memory
RecentBooks store once, restores the selected tab/index, invalidates only
rebuildable carousel sources, forces a fresh shelf frame, and keeps BLE gated
until `displayBuffer()` completes. No persistent book metadata scan is added.

`/api/settings` still uses a 256-byte application writer and exact Content-
Length pass, but chunks now go through synchronous `NetworkClient::write()`;
short writes stop the route instead of allowing descriptor generation to
continue after transport backpressure. Arduino-ESP32's lwIP headers mark
`SO_SNDBUF` unimplemented and do not expose queued-byte depth, so diagnostics
report the unavailable transport metric rather than pretending the queue is
bounded by a socket option. The route retains its 20 KiB / 8 KiB Web-only
admission guard.

Web exit explicitly closes the active HTTP socket before destroying handlers,
and records whether the default STA/AP `esp_netif` handles actually disappear
after Wi-Fi deinit. The ESP-NETIF/TCP-IP core is process-lifetime; do not call
the unsupported global deinitializer to chase free-heap readings. Whether the
remaining physical Web-exit deficit is TIME_WAIT/TCP state or another lower
layer owner still requires X4 evidence; the source now exposes the active
client and netif boundaries without delaying or polling.

SD-font render scopes now retain mini interval/glyph/bitmap/kern capacities;
the old low-free-heap scope reset caused repeated release/rebuild on cached
renders. Kern-row scratch is stack-bounded, failed kern/mini/advance
allocations are memoized to an explicit retry generation, and capacity growth
preserves the old arena if replacement allocation fails. `shrink_to_fit()` was
removed from the page prewarm scope. At Reader exit, the selected Reader-size
font's global coverage owner is detached unless it is also an 8/10/12-point UI
fallback; RecentBooks' separate UI fallback fonts remain registered. The next
Reader entry reloads the selected size once. Physical heap attribution and
snappiness still require target validation.

The reported eight-page pause is consistent with the existing five-page
Reader lookahead window: the builder intentionally waits for reading to advance
before extending farther. `SCT build_wait` now identifies `reader_window` vs
heap gates; no section persistence/build semantics changed. The prior
input-sized advance workspace fix remains intact. No image/PXC, XTC, BLE floor,
or BLE-OFF policy changes are part of this follow-up.

Final offline `gh_release` build succeeded on 2026-10-09. Reported static RAM
usage is 61,396 / 327,680 bytes (18.7%); flash usage is 5,814,185 / 6,553,600
bytes (88.7%). The build output and copied `artifacts/firmware.bin` match.
Physical validation remains required, especially Stats/Calendar usability,
Web transport minimum heap and post-exit networking topology, and Reader SDCF
stability/exit topology.

## Paused stabilization continuation — 2026-10-12

The working tree is still based directly on `d9af683b6f9758c479fefe43aaecc0460c0b5803`;
preserve all existing edits and the intentionally untracked `sdkconfig.gh_release`,
`src/util/ReaderRenderBudget.h`, and `work/` contents. Do not flash, stage,
commit, push, or reset. The user chose one-shot NTP on every station Wi-Fi
session regardless of the old opt-out. The clock now uses one UTC system epoch;
valid Weather local timestamps plus their returned UTC offset can initialize
that same epoch, and NTP is latched once per Wi-Fi session and stopped after
its bounded attempt. Weather remains optional/daily. The obsolete visible
clock opt-out was removed while the persisted field and `/api/clock-weather`
compatibility key remain; old POST values are ignored. No clock-tick flash
writes or Wi-Fi-only-for-time path was introduced.

Clock reads/writes now share a small HAL mutex because the render and main
tasks can observe/update the shared epoch concurrently. Wi-Fi event callbacks
only enqueue state; the normal event path and Wi-Fi-selection handoff run the
sync outside the callback. Web/Transfer's main-task HTTP handling remains
synchronous, so a new station session can still occupy up to the existing
five-second NTP bound; physical Web-session validation must check this.

Sleep is now an explicit heap-recovery boundary before artwork/PNG decode. It
logs and releases only existing reconstructible owners: disposable renderer
font caches, Reader/shared SD-font layout caches and unreferenced Reader-size
font ownership, ImageBlock's existing render cache, and the reusable grayscale
strip scratch. It does not change PNG/PXC/ImageBlock decode semantics or the
framebuffer. The Reader scratch is consistently 40 rows at reservation and
use (about 4 KiB on the 800-pixel panel); Reader exit also tears down section,
EPUB, SDCF Reader caches/coverage owner, ImageBlock cache, and scratch. These
are source-level lifecycle fixes, not proof of restored physical heap shape.

BLE cold-admission floors remain exactly 98,304 free / 36,852 largest; no
admission check runs for BLE-OFF Reader work. Defensive stop is inert when the
host is already stopped, and an OFF/no-host Web session does not create a BLE
exclusive gate or emit sleep stop diagnostics. Host-library source confirms
poll returns immediately when `begun_` is false and `end()` clears the queued
key ring during real shutdown. The 40-row scratch matches the tiled render's
strip size; its reusable allocation is tried before any render-time fallback.

The Web Settings/Reading Stats symptom remains a full-reset report, not a
confirmed Wi-Fi disconnect. The only local `.pio` ELF hashes to
`43e31f8d5634661b4b435ba8b7de9e9d894c3ab1c10a7dbd151d0f568963689d`, which
does not match the supplied panic prefix `b27d8dfff`; no other ELF is present
in the checkout. Do not symbolicate that panic against this ELF. Panic class
and root cause remain unproven. Source traces show synchronous WebServer
handlers, parent-owned activity lifetime, server-owned route closures, and
ordered server/client/WebDAV/WebSocket/Wi-Fi teardown; Settings/Stats routes
do not call Wi-Fi disconnect. Preserve the streamed Stats rows, existing
cover display, and bounded 24-entry/five-minute missing-thumbnail cache.

The current source has not yet had the requested final build. Run
`git diff --check`, offline-only available static/tests, then exactly one
`pio run -e gh_release` when the tree is coherent. Record BIN/ELF/MAP paths,
sizes and SHA256, app-slot/flash and static DRAM usage, NimBLE link proof,
warnings and final Git status. Never flash automatically. Physical X4 BLE,
BLE-OFF, sleep-PNG, Stats/Calendar, Web Settings/Stats/Transfer, thumbnail,
upload, and Web-exit checks remain mandatory; do not mark release-ready before
those tests pass.

### Final source/build pass — 2026-10-12

This section supersedes the preceding build-pending paragraph.

The final `gh_release` build succeeded. RAM is 61,428 / 327,680 bytes
(18.7%); app slot is 5,820,533 / 6,553,600 bytes (88.8%). BIN:
`artifacts/firmware.bin`, 5,834,688 bytes, SHA256
`2A4C06489D1F8CC3782DC2F2FA3A706DB6EC0F56426D8DCD13271FF436370E78`.
ELF: `.pio/build/gh_release/firmware.elf`, 81,625,368 bytes, SHA256
`259744C6D47D412E95BB208EEDC5DADFA7E599984944A739010BED1D63728F2C`.
MAP: `.pio/build/gh_release/firmware.map`, 22,074,775 bytes, SHA256
`A7D8FB12E81FB516213EC1DCB1C4067A760337333873BFDD8173A0B724C95F1A`.
The linked ELF contains `BleKeyboardHost::begin/poll/end`,
`NimBLEDevice::init`, and `nimble_port_init`. No build errors; the existing
`CarouselTheme.cpp` explicit-`Rect` constructor warning remains. The first
PlatformIO invocation stalled in its Windows cp1252 output thread; the same
incremental build completed with UTF-8 output in 4m53s. No flash, stage,
commit, or push was performed. Physical X4 tests remain the release gate.
Automatic NTP reuses HalClock's existing bounded wait (up to five seconds) on
the main task; a Wi-Fi reconnect during an active Web session may pause request
handling for that bound. The old approximately 2.7 KiB Web-exit heap decrease
still has no source-proven owner; use the new per-owner physical checkpoints.

### Resumed source pass — 2026-10-12 (final build pending)

The local checkout remains the source of truth at
`d9af683b6f9758c479fefe43aaecc0460c0b5803`, branch
`reconstruct/folio-nooir-1.6.4`; preserve all existing dirty/untracked work.
The unconditional post-input BLE stop remains removed, and physical cached
Reader pages have already proved they can render while BLE stays connected.

The BLE Settings-row defect was in `MappedInputManager::bleEdge`: the
NavNext/NavPrevious cases handled PageForward/PageBack and side aliases but
omitted the direct canonical BLE edge. Direct canonical actions are now
consumed once through that same logical path; physical side mapping and Reader
page turns are unchanged. Reader return recovery now rechecks Level 1 after
its disposable font/empty CSS/bookmark releases, then may release the
renderer-owned grayscale strip exactly once at an idle boundary if admission
still fails. The strip is 8,000 bytes on the tested path; the existing
render-priority path stops BLE before rebuilding it. Cold BLE floors stay
98,304 free / 36,852 largest. `render_work_pending_or_inflight` is an explicit
queued/in-flight-work diagnostic, not a static activity label.

The 34,804 largest-block topology cause is still unproven. Targeted 8 pt font
coverage allocation/release pointer logs were added; the known 2,064-byte
coverage total remains only a hypothesis until X4 logs correlate those owners
with actual largest-block recovery. Sleep now also releases rebuildable
interface-font glyph/layout caches before custom PNG decode while retaining
font coverage ownership.

The Web Settings symptom remains a full device reset, not an ordinary Wi-Fi
disconnect. The current panic prefix `259744c6d` matches the pre-change local
ELF SHA256 exactly. The bundled Windows addr2line binary cannot launch
(`Illegal System DLL Relocation`), but pyelftools resolved the exact ELF DWARF
rows: MEPC `0x40389af6` -> `esp_cpu_wait_for_intr`, `cpu.c:64`; RA `0x40389ae6`
-> the same function, `cpu.c:57`; MTVAL `0x4038e3b0` -> `prvIdleTask`,
`tasks.c:4576`; saved PC `0x4038c1e0` -> `esp_restart_noos`,
`system_internal.c:115` (`ESP_INFINITE_LOOP`). The idle-task address lies in
deleted-task cleanup, and its idle hook calls the CPU wait function. The panic
reason/full backtrace is absent, so the exception class and application/Web
root cause remain unproven. The saved PC is not
`esp_system_reset_modules_on_exit`, which begins at `0x4038c1e2`.

`NetworkClient::write()` accepts bytes into the lwIP send path after a
socket-writable check; it does not prove remote ACK, and its `flush()` clears
RX data rather than draining TX. The exact TX queue depth is unavailable. The
bounded Settings serializer remains, but the prior 9,489-byte response showed
about 24,548 bytes of transient heap pressure. The Web UI now fetches
sequential descriptor pages, the old full-array API is retained behind a
response-size heap budget, and per-write requested/accepted bytes plus
before/after heap/client diagnostics are logged. This is source-level risk
reduction, not physical proof of stable repeated requests.

The Stats return/streaming behavior and unified UTC NTP/Weather clock path
remain preserved. NTP is one-shot on every existing Wi-Fi session, even when
the former auto-clock opt-out is Off; Wi-Fi is never enabled solely for NTP,
and no periodic polling is added. BLE-OFF continues to bypass host/admission
work in source; hardware BLE-OFF acceptance remains pending. Run source review,
`git diff --check`, available offline checks, then exactly one final
`gh_release` build. Do not flash, stage, commit, push, or call 1.6.4 release
ready before physical X4 validation.

Latest Settings BLE row-navigation report: `selectedSettingIndex == 0`
highlights the category tabs; positive indices highlight list rows, and the
option popup consumes input first. Continuous tab changes are gated to tab
focus because `ButtonNavigator` suppresses the matching release after a
continuous move. PageForward/PageBack BLE aliases remain; this is not an
alias-only fix. X4 must verify row steps, one-shot Confirm/Back, popup movement,
and unchanged physical side-button/Reader behavior.

The Reader cached-render largest-block budget now includes the full grayscale
strip allocation, so after a targeted Level-2 release it will not treat a
smaller contiguous block as sufficient to rebuild the strip.

Final `gh_release` build succeeded on 2026-10-12 (Python 3.12, UTF-8 mode).
`artifacts/firmware.bin`: 5,837,552 bytes, SHA256
`32B4BDC1F41031F77FFAE5793B9A037FCC253A573A8D960289F3E81EA578DA92`;
ELF: 81,633,764 bytes, SHA256
`254771284DC92529245C470ADBEB5111690504691B53A873A60A4AE70DD373B3`;
map: 22,076,112 bytes, SHA256
`CCBA54009D157B4F11611963D9B7C4A25AB0BE0558121C2E30A17D2B7333B561`.
Linked usage is 61,428/327,680 B RAM and 5,823,409/6,553,600 B app slot.
The map/symbol table contains BleKeyboardHost and NimBLE functions. No CMake,
CTest, or host C++ compiler is available for offline gtests; the Settings page
JavaScript syntax check and `git diff --check` pass. No flash, commit, or push
was performed. This remains a physical-validation candidate, not a
release-ready build.

## 2026-11-24 — workspace and release context

D: is authoritative for original-X4 1.6.7 development. The published tag remains separate from the experimental `_04` milestone and the clean-label build record. The full legacy C: tree is preserved on D: with zero recorded hash mismatches; removal remains pending because active Codex processes held working directories there. Keep C: out of development. The older Nov. 19 generated/junction/cache copy is not a complete mirror.

Web Emulator, X4 Pro/Classic, and the November 18 Reader Status Bar experiment remain separate from original-X4 firmware. The Status Bar candidate has its own verified 17-file patch and focused object-compile evidence only; no image or physical visual acceptance. See [the 1.6.7 continuation record](docs/milestones/FOLIO_NOOIR_1.6.7_DEV_CONTINUATION_2026-11-24.md) for experiment lineage, measured behavior, hashes, memory policy and outstanding safety gates.
