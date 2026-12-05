# Bounded S3 adapter intake for unified Folio Nooir 1.6.8

**Review basis:** S3 firmware source `433440dcb361b14f43d4cbab79e7b7fef1e68751` (report-only commits through `18f71dcbb1fd40c459f0d555dc39d47635e60318`), C3 continuation `13ec6a5103ba819690e6c80f69c19031da567e13`, unified integration source `33840b4b4891233141b76553d4054997cd299ae6`, S3 SDK gitlink `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. This is an intake map, not authorization to merge or a claim of physical acceptance.

## Review boundary

The C3/1.6.8 workstream owns shared Reader actions, chooser UI, settings schema and serialization, per-book personalization, menus/drawers, library/product flows, sync protocols and updater/manifest contracts. S3 contributes hardware-bound storage, input, display/power, radio lifecycle, memory placement and native font rendering. Preserve separate SDK gitlinks, Pro/Classic build profiles and partition identities.

The following shared files at S3 firmware source `433440dc` are byte-identical to C3 continuation `13ec6a5` and should be treated as common contract/source, not a forked S3 parser: `src/util/EpubPublisherFontCatalog.h`, `src/util/EpubPublisherFontDiscovery.cpp`, `src/util/EpubPublisherFontEpubAdapter.cpp`, and `src/util/EpubPublisherFontResourceProvider.h`. The stable `FamilyId` and `ReaderPersonalizationStore` are the common preference contract. The S3 adapter currently calls `selectFace(familyId, 400, normal)`; PR #5 requests the master-owned chooser/resource callback for generic glyph fallback plus CSS requested weight/style. Do not add local fields or chooser logic while that API is pending.

## Small review slices

| Slice | S3-owned files / boundary | Existing validation | Intake notes |
|---|---|---|---|
| Streamed font source and bounded renderer | `src/util/S3NativeFontFamily.{h,cpp}`, `src/util/S3NativeGlyphCache.h`, `src/util/S3MemoryPolicy.h`, and the S3 FreeInk raster adapter | Full host CTest 826/826; Pro and Classic exact-source builds; Classic SDL2 static OTF/CFF/native UI; Pro QEMU CFF/cache and 11-entry Reader session | Keep the random-access source read-only and lifetime-owned, preserve 16 KiB glyph workspace, 64×1 KiB cache slots, content identity and PSRAM admission. Reuse across S3 boards only behind memory/capability checks; do not compile into C3. |
| Publisher resource staging | `src/util/S3PublisherFontStaging.{h,cpp}`, `src/util/S3PublisherFontSession.{h,cpp}` | Injected staging tests cover commit/abort, bounded reads, integrity and cleanup; Pro QEMU verifies embedded-font lifecycle, malformed CFF fallback and cold restart | Stage/commit/abort remains a hardware storage bridge over the shared provider. Keep EPUB CSS parsing/catalog discovery and stable per-book preference common. Session integration must wait for the shared face-selection/fallback callback. |
| Font layout/draw identity correction | `src/activities/reader/EpubReaderActivity.{h,cpp}` around `readerRenderSpec()` and native face selection | `4eae0d35`; Pro QEMU zero out-of-range draws and screenshot pixel-identical on later `433440dc`; post-fix cold restart passed | This small S3 rendering correction is independently reviewable. Preserve section-cache/layout/draw face identity and existing `.cpfont` behavior. Forward to Picco only if its equivalent integration point exists and owner accepts it. |
| Language/hyphenation resource storage | Shared C3 `AssetCatalog`/`LanguageCache`/CPHY contracts plus S3 memory/storage backend files `lib/AssetCacheStorage/*`, `lib/S3AssetMemory/*`, `src/HyphenationPackStore.*` | Matched Pro/Classic builds measured 548,524 B / 548,564 B application-flash savings in Actions `47354386390`; subsequent S3 build at `47479830906` also passed | Reuse pack formats and catalogs. Review S3 SD/PSRAM backend separately; English fallback is required. Runtime SD install/remove, memory pressure, USB ownership and online signed-catalog delivery remain open; do not enable remote downloads. |
| Board I/O and lifecycle | SDK `BoardProfile` and S3 SDK services; `lib/hal/HalStorage.*`, `HalFrontlight.*`, `HalTiltSensor.*`, touch/input mapping, sleep/USB/BLE/Nearby adapters | Pinned SDK host mocks; display/RTC/PMIC host tests freshly rerun and archived; Pro/Classic firmware compile; Classic SDL2 | Preserve each board's pins, capabilities and power rails. Pro touch/frontlight and Classic six-button/tilt behavior remain separate. Host mocks do not claim radio, display, RTC, PSRAM or power hardware acceptance. |

## Storage shim already present on unified integration

Unified integration commit `33840b4` adds `lib/hal/HalStorage.cpp` checked-read compatibility (`readFileChecked`) and removes one obsolete PlatformIO platform version define to match the S3 storage API. Review this shim against the pinned S3 `HalStorage` implementation and SDK API at the current integration head. Preserve bounded reads, error return behavior and the checked-read host tests. Do not copy the S3 diagnostics-heavy `HalStorage.cpp` wholesale or overwrite newer master work.

## Do not intake from historical commits wholesale

S3 commits `f8678f7d` and `49324555` each include substantial shared parser/catalog/settings/resource files alongside device work. They are provenance only; they are not safe cherry-pick units. Build the master patch from the file slices above and their focused tests, then compare current C3/master/Picco copies. Keep `4eae0d35`'s renderer correction as a separate small diff. Keep chooser, settings, Reader drawer/menu, common sync and plugin implementation outside the S3 patch.

## Review sequence and gates

1. Confirm current master contract API for chooser callback, CSS face weight/style request and generic script fallback through PR #5; retain stable `FamilyId` as the per-book key.
2. Intake the bounded renderer/source and staging pieces against that API; keep the master `readFileChecked` shim and S3 ownership/error semantics intact.
3. Run focused host tests, complete CTest, exact-source Pro/Classic firmware builds, Classic SDL2 and Pro firmware QEMU on the candidate integration commit. Keep each result tied to BIN/ELF/MAP hashes and SDK pins.
4. Measure profile flash, static RAM, runtime internal heap/largest block, PSRAM, cache saturation/eviction and reader lifecycle. Do not enlarge partitions or lower safety budgets without reviewed evidence.
5. Record hardware-only gaps in the consolidated Pro/Classic checklist. No physical flashing or firmware-write policy change is implied.

Current exact evidence is linked from [`S3_C3_FEATURE_PARITY.md`](../S3_C3_FEATURE_PARITY.md), [`S3_ADAPTER_INVENTORY_1_6_8.md`](S3_ADAPTER_INVENTORY_1_6_8.md), and the validation reports. Latest newly archived host display/RTC evidence is `folio-nooir/s3/validation/2026-12-05-display-rtc-host-followup/evidence.zip`, SHA-256 `6c5fc0b318ab198bd6734b27b8acd485f123d90c5f1e597a94f97ff8a84443fc`; archive recovery at commit `ef2d309` verified the outer hash, ZIP and all seven embedded hashes.
