# S3 adoption plan for the shared publisher-font API — 2026-12-07

## Shared revision and gate

Master merged the bounded CSS face and glyph-fallback contract in PR [#21](https://github.com/toshio2011/folio-nooir/pull/21), integration commit `6aa4cd5449638f442ad63e328b7594bc25bb66f0`. The current integration branch tip reviewed is `3f25aefb`; C3 continuation tip reviewed is `657bf076`.

The contract adds numeric CSS weight/style selection (`selectCssFace`), bounded resource streaming for a transient CSS face (`streamCssFace`), and opt-in one-hop generic glyph fallback. The API preserves only the stable `FamilyId` as a persisted preference; a selected `FaceId` is runtime-only.

Master's PR #21 handoff explicitly keeps production computed-CSS wiring as a prerequisite to S3/Picco adapter work. That prerequisite is not present at the reviewed C3 or integration tips: no production `selectCssFace`, `streamCssFace`, or `setGenericGlyphFallbackEnabled` callsite exists. Although the CSS parser retains numeric weight and normal/italic/oblique in `CssStyle`, `ChapterHtmlSlimParser` still reduces these to bold/italic flags and `ParsedText::addWord` stores only `EpdFontFamily::Style`. The per-run request therefore does not yet reach the S3 renderer. S3 will not fork the shared parser or persist per-face choices. Resume adapter wiring when C3 publishes the production computed-style path and Master confirms the handoff is ready.

## S3 compatibility findings

### Native face bridge candidate (2026-12-08)

S3 implementation candidate `8aaead63ef1c65e45910a132e75a8840deffdfb` adds a bounded `prepareFace()` → `loadFace()` bridge for C3's approved PR #28 native-face contract. `prepareFace()` streams and validates one selected provider face, retains one SD stage, and returns its canonical `S3NativeFontSource::stableIdentity()` as the shared `fontContentIdentity`. C3 can therefore finalize the request before layout, then activate the same retained resource for the shared immutable face/size-or-bitmap plan. Size changes reopen the stage without another provider stream; identity/generation changes invalidate and restage; release removes the private stage and native renderer residency.

The focused adapter suite passes **9/9** locally, including warm activation at two point sizes, generation invalidation, single-stage ownership, and cleanup. Exact-source Pro/Classic firmware builds, CTest **839/839**, and Classic SDL2 validation passed in Actions [47975880162](https://github.com/toshio2011/folio-nooir/actions/runs/47975880162). The four original Actions bundles and evidence are preserved with verified LFS pointers and fresh-checkout retrieval at private archive commit [`10e35fa`](https://github.com/toshio2011/nooir-artifact-archive/tree/10e35fa511ec38e686b80056349f76e150828bde/folio-nooir/s3/checkpoints/2026-12-08-native-face-bridge-8aaead63). Firmware SHA-256 entries match; static flash use is 86.8% Pro and 86.7% Classic. C3 production measurement/drawing callsites remain necessary so both consume the same finalized plan. The Classic SDL2 ZIP omitted the executable named in its sidecar; included screenshots were checksum-verified. Pro firmware QEMU and physical acceptance are not included. No font engine, parser, preference model, or shared UI was added.

- The legacy `S3PublisherFontSession::load()` path still stages one 400/normal family face for the existing chooser. The new per-face bridge supports activation from the shared CSS request with one active renderer face and one retained SD stage. C3 production layout/draw callsites remain necessary; do not load one staged face per word or persist `FaceId`.
- The shared callback plumbing from integration commit `7944ab6d` is optional and capability-neutral. S3's current direct callback injection works for its existing family chooser. When production wiring is ready, route the S3 callback through the common `ActivityManager` → `ReaderActivity` → EPUB Reader path and retain Reader-scoped context. Keep the no-native-font compile path.
- The new renderer fallback is disabled by default. S3 must enable it only under the native-font capability and preserve the existing Arabic and CJK UI routes. Verify that shared `fallbackFontMap_` use does not route unrelated UI fonts through the publisher fallback.
- `streamCssFace` must retain the existing S3 stage limits, generation validation, source identity, short-read/integrity rejection, commit/abort cleanup, and SD file ownership. A font source is released before SD ownership transfers to USB MSC; abort or stale generation falls back to the existing reader font.

## Resource and performance baseline

Latest accepted exact-source build (`766bf07c`, Actions `47613834431`): Pro flash **5,687,330 / 6,553,600 B (86.8%)**, static RAM **101,484 / 327,680 B (31.0%)**; Classic flash **5,684,191 / 6,553,600 B (86.7%)**, static RAM **101,324 / 327,680 B (30.9%)**. Partition layouts are unchanged.

Accepted Pro firmware-QEMU baselines are emulator-only: the 11-open/exit warm workload had 4 B spread in exit free heap, stable 139,252 B largest internal block, and 7,669,516 B free PSRAM at each exit; the bounded glyph cache peaked at 53/64 slots without eviction. Separate saturation reached 64/64 slots and recorded 2,326 evictions; minimum internal free heap was 147,640 B and exit largest block 146,672 B. See the linked archived QEMU reports; do not repeat unchanged workloads.

Master's PR #21 handoff measured the shared `Catalog` at 3,496 B and notes `EpubPublicationFontAdapter::discover()` copies a catalog into a local candidate, consuming at least that much stack. Before enabling the production path on either S3 profile, capture compiler/runtime stack high-water and show at least **20% plus 512 B** remaining headroom. The shared selector microbenchmark is algorithm-level only; record new S3 measurements for per-run selection, staging, layout and page draw separately. Preserve the existing 16 KiB glyph workspace, 64 × 1 KiB bounded glyph cache, PSRAM admission floor and flash partitions.

For comparison only, the shared g++ 14.2 `-O2` microbenchmark (30 × 100,000 calls, 24-face catalog) measured disabled selection median/p95 **0.74/0.90 ns** and enabled selection **65.65/69.66 ns**. These are host algorithm timings, not S3 firmware or page-render latency.

Pinned environment and SDKs remain unchanged: base SDK `958720659ea289ae325e83db20049d0ea844800d`, S3 SDK `4d01f71ec5f322987cad4a309684ae2f6f6dc047`, Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, Espressif32 `55.03.37`, Xtensa toolchain `14.2.0+20251107`.

## Hardware behavior to preserve

| Area | Pro | Classic | Adoption constraint |
| --- | --- | --- | --- |
| Touch and controls | GT911 touch, capacitive Home, orientation transforms, shared lock/gesture policy, physical page keys | No touchscreen; six-key button-only navigation and recovery routes | Font menu and render callbacks must not consume or synthesize input. Keep Classic button actions unchanged. |
| IMU | Profile/capability dependent | QMI8658 tilt page turn | PR #10's standby retry is merged as integration commit `a0525d05`. Current S3 source additionally checks gyroscope capability and keeps the IMU awake only when tilt is enabled in Reader; preserve and review these power/duplicate-input guards separately. Do not conflate the integrated retry with full physical tilt acceptance. |
| Frontlight | Dual warm/cool channels through Pro adapter | No frontlight hardware | Keep per-board capability gates, PWM mix and sleep-rail behavior. Do not enable frontlight UI or code on Classic. |
| Storage/USB | SDMMC with Pro power gate; USB MSC ownership transfer | SDMMC with Classic power gate; USB MSC ownership transfer | Quiesce font readers and close staged files before MSC; synchronize, detach, recover on begin failure, and remount only through the existing lifecycle. Keep S3 checked-read shim rather than copying `HalStorage.cpp` wholesale. |
| BLE/Wi-Fi/Nearby | Shared protocols with S3 resource admission | Same shared services, button-only input | Preserve BLE HID connection limits and reader/Wi-Fi admission. Measure stalls and heap with radio activity; host mocks do not establish RF coexistence. |
| Update/recovery | Pro-specific package and rollback checks | Classic-specific package and rollback checks | Shared updater/manifest remains Master/C3-owned. Keep all write guards enabled; validate wrong-model, integrity and recovery paths only with mocks until separately authorized. |

The existing [`S3_PRO_CLASSIC_HARDWARE_PARITY.md`](../hardware/S3_PRO_CLASSIC_HARDWARE_PARITY.md) and [`S3_CONSOLIDATED_PHYSICAL_ACCEPTANCE.md`](../hardware/S3_CONSOLIDATED_PHYSICAL_ACCEPTANCE.md) remain authoritative for evidence levels and physical acceptance. The S3-specific gyro-capability and Reader-only wake guards are proposed as integration PR [#27](https://github.com/toshio2011/folio-nooir/pull/27); its focused tests, all 1026 host tests, formatting, cppcheck and integration default/sticky build passed in Actions `47777516404`. Existing Pro/Classic firmware builds validate the equivalent S3 path; no physical tilt result is claimed.

## Targeted regression matrix after the production path lands

Do not duplicate Master's parser/catalog contract tests. Reuse the merged CTest suites and add only S3 adapter coverage needed for these cases:

1. **Callback and capability path:** ActivityManager → ReaderActivity → EPUB Reader context lifetime; Pro native-font enabled; Classic SDL2/no-font compile path; null/disabled callbacks leave the existing renderer unchanged.
2. **Computed face selection:** one publication with regular 400, weight 500/600/700/900, italic and oblique faces, inherited nested styles and missing requested variants. Verify selected runtime face IDs, correct layout/draw face agreement, family-only persistence, and no `FaceId` in settings.
3. **Fallback compatibility:** mixed Latin, Greek, Cyrillic, Arabic and CJK strings; face coverage by requested style; no candidate/unknown glyph; one-hop behavior with missing/cyclic mappings; default-off behavior; existing Arabic fallback and CJK UI route unchanged.
4. **Staging and ownership:** generation change, short read, CRC/signature failure, oversized font, sink write/commit failure, abort cleanup, cache invalidation on face-content change, Reader exit, sleep/wake, SD removal/reinsert and USB MSC handoff/reacquire.
5. **Bounded performance:** catalog discovery stack high-water on Pro and Classic; selection and stage timings; repeated normal↔bold/italic face switches and reflow; cache saturation/eviction; heap/largest block/PSRAM before and after Reader exit; assert the 20% + 512 B stack margin and no monotonic resource loss.
6. **Device integration:** exact Pro firmware build plus matched-artifact QEMU visual run for mixed weighted runs/fallback; Classic firmware build and SDL2 button-only rendering/selection; existing full CTest and five-format Classic suite at a meaningful integration checkpoint. Keep hardware-only touch, frontlight, tilt, RF, SDMMC and panel acceptance deferred to the consolidated physical checklist.

## Current status

Shared PR #21 contract: **merged**. PR #28's bounded run/cache contract is separately approved; verify its landing SHA before using its types. Production computed-CSS face/fallback path: **not present** at the reviewed C3/integration heads. S3's bounded backend candidate is implemented at `cab217bc5cdce15d8ca9545d51b258246fd6cadb` and documented in [`S3_NATIVE_FACE_RENDER_ADAPTER_2026-12-08.md`](S3_NATIVE_FACE_RENDER_ADAPTER_2026-12-08.md). It retains one verified staged resource across point-size activations and verifies C3's `fontContentIdentity` against the S3 source's canonical `stableIdentity()`; it is **not production-wired** until C3 supplies the same immutable measurement/drawing plan. Exact-source Actions `47970316696` passed both firmware builds, CTest 838/838, and Classic SDL2 coverage. The Pro mixed-face QEMU visual run remains pending the shared production callsites. Exact BIN/ELF/MAP and CTest/SDL2 evidence is archived and freshly retrieved at private archive commit `1b3bc09dcbaeb108179c10f3d43e70a8275360aa`. No firmware was flashed and no safety guard or SDK pin changed.
