# S3 publisher-embedded EPUB font integration boundary — 2026-12-04

## C3 contract follow-up — 2026-12-04

The C3 continuation branch was fetched read-only at `0637298e3327a220d53c096f90d20993dfe4d904`. Catalog implementation is `3fe69390ada1c2b46bb3f25552416d4d6001ca0a`; `f2c9e1d3bb26d76095378566aaeac8b46c5b160` repairs its host-test include path. The bounded `epub_publisher_font_catalog::Catalog` exposes publication-local `uint64_t` family IDs and weight/style masks; `CrossPointSettings` and the per-book `ReaderSettingsSnapshot` use `epubPublisherFontFamilyId`, with zero meaning the normal reader-font choice. Do not treat the older `3e23c655` note below as the latest C3 state; it is historical context only.

The exact shared contract is now inspectable, but it is not yet sufficient for an S3 renderer to load faces: at `0637298e`, the common CSS parser still ignores `@font-face`, and the family catalog has no face-to-OPF-resource mapping or lifetime-safe resource handle. C3 owns adding that discovery/provider boundary. S3 must not create a competing parser or preference model. The owned streamed source adapter and native-renderer host mocks remain the S3 boundary; the next S3 renderer step needs the C3 face-resource API.

The current-source S3 build/validation is recorded in [`../validation/S3_CURRENT_SOURCE_RESUME_2026-12-04.md`](../validation/S3_CURRENT_SOURCE_RESUME_2026-12-04.md). External TTF/CFF family switching and persistence pass Pro QEMU, but the fixture uses SD fonts; the run has no publisher catalog, per-book scope, heap minimum or PSRAM high-water measurement. Current S3 language/hyphenation data is compiled into firmware using the existing serialized Hypher binary trie format. C3's resource work now has source-level `AssetCatalog`, CPHY v1 `HyphenationPack`, `LanguageCache`, and adaptive `AssetCacheStorage` contracts; no S3 port has been compiled against them yet. Adopt those same formats and the SD/PSRAM cache fallback only after target-specific capacity, resource lifecycle, offline fallback and unchanged-partition checks are validated.

## Implementation progress — 2026-12-04

S3 now allows an installed scalable TTF/static OTF/CFF family to supply 8/10/12 pt interface-font roles without a separate `.cpfont` pack. Each requested UI size uses the native face renderer, while UI-role native glyph-bitmap arenas are disabled to avoid three extra 64-KiB caches. Reader roles continue to use the existing bounded cache. This behavior is S3 capability-gated; the legacy C3 `.cpfont` compatibility predicate is unchanged. Classic SDL2 host validation loaded and rendered an OpenDyslexic CFF family in custom UI roles. A localized Arabic UI render produced no missing-glyph diagnostic, confirming the existing Arabic fallback route. A malformed OTF was safely rejected, the invalid UI family preference was cleared through validated settings persistence, and the screenshot matched built-in fallback. Generic Unicode fallback is not claimed. The 733-test host suite and both Pro/Classic firmware builds passed. The current Pro firmware-QEMU TTF/CFF switching, settings promotion, stale-section rebuild and cold-restart page-position regression also passed. Exact provenance and hashes: [`S3_NATIVE_UI_FONT_AND_CURRENT_SOURCE_FONT_LIFECYCLE_2026-12-04.md`](../validation/S3_NATIVE_UI_FONT_AND_CURRENT_SOURCE_FONT_LIFECYCLE_2026-12-04.md).

This does **not** implement publisher-embedded font discovery or a common CSS/per-book catalog. `@font-face` remains ignored in the shared CSS parser, and S3 has no parser-facing resource catalog yet. The next implementation dependency is a C3-owned stable catalog record and preference contract. Once that exists, S3 can implement the native streamed face set without duplicating CSS parsing or common settings. No public issue/PR or shared Cloud configuration was changed for this update.

## Current capability

The current S3 profile loads one native TTF or static OTF/CFF file selected from an SD font-family directory. `SdCardFontRegistry::scanDirectory()` picks one preferred native path per directory; `S3NativeFontFamily` owns one `HalFile`, opens one `FtFont` file as four requested style instances, and registers its `FontChain` with the existing renderer. The Pro current-source QEMU run validates external SD fonts only. `.cpfont` loading remains the compatible path.

## S3 streamed-source adapter implemented

`S3NativeFontFamily` now accepts an owning `std::unique_ptr<S3NativeFontSource>` in addition to its existing SD-path overload. The source contract is read-only and random-access (`size`, `readAt`, stable resource identity); the family owns it for the entire FreeType face lifetime, validates the same 24 MiB bound and native-font inspection result, and fingerprints identity, size and bounded start/end samples for section-cache invalidation. Glyphs continue to stream into the bounded workspace/cache path; the adapter does not materialize a complete font in RAM. The existing SD implementation is now one `HalFile` source adapter and retains the same normal Reader selection path.

This is a renderer-facing extension point, not publisher EPUB support by itself. A future EPUB integration must provide a lifetime-safe random-access resource view or bounded scratch-file adapter after the C3-owned CSS/resource catalog identifies the face. Any decompression/extraction must enforce compressed and uncompressed size limits and reject malformed/corrupt members before selection. The C3 parser, shared font catalog, persisted per-book preference model and Reader UI remain untouched because the published C3 continuation at `3e23c6555094ef0e1a04a03f997e06576064a265` does not yet define that contract.

Publisher-embedded EPUB fonts are not yet wired into this path:

- `lib/Epub/Epub/css/CssParser.h` explicitly lists `@font-face` among ignored rules. `CssStyle` and `BlockStyle` currently retain publisher font size/line-height but no resolved family/face identity.
- `Epub::extractItemToFile()` and `readItemContentsToStream()` can stream package items to storage, but no manifest-bound font catalog resolves CSS `src` values to OPF resources or enforces a cache-size/lifecycle policy.
- S3's SD family registry represents one selected native face path, not a set of publisher regular/bold/italic/fallback faces. `S3NativeFontFamily` has one source handle; adding publisher faces needs bounded multi-source ownership and per-glyph fallback, not a synthetic SD family name.
- Existing section/CSS cache serialization has explicit versions. Any new resolved face references must be either stable per-book catalog IDs with a bumped cache version, or rebuilt when the font catalog fingerprint changes. A path or temporary renderer font ID cannot be persisted into section caches.

## Ownership and integration seam

The common EPUB parser/catalog and persisted per-book preference contract belong to the C3/1.6.8 application owner. S3 should expose a renderer-facing provider that accepts a validated per-book font catalog, maps bounded style/face references to streamed native `FtFont` instances, and falls back to the selected reader family / built-in fonts when a publisher face is missing or rejected. Preserve `.cpfont` and C3 behavior. Coordinate this model before changing common CSS or settings; do not create a second S3 parser or per-book settings store.

The S3 provider should own: bounded open-file count, maximum embedded-font bytes, path normalization beneath the EPUB container/cache root, supported TTF/static OTF/CFF inspection, PSRAM glyph-cache quotas, and cleanup on Reader exit, standby, USB ownership, SD remount, book switch and failed font load. Keep file extraction and cache promotion verified and atomic; a malformed face should be discarded without losing the current reader font or page.

## Next implementation sequence

1. Agree on a small shared catalog record: family alias, OPF resource ID/normalized path, weight/style, source kind and stable catalog fingerprint. Keep book-selected family preference in the shared per-book settings model.
2. Add host parser fixtures for relative OPF paths, multiple `@font-face` rules, unsupported URL schemes, missing resources, duplicate aliases, path traversal, IDPF/Adobe-obfuscated resources and malformed font data. Verify old section caches invalidate when the catalog contract changes.
3. Implement the S3 streamed font-set provider behind the catalog interface. Bound open faces and file descriptors; select a face by style/coverage and use a deterministic fallback chain. Retain existing selected SD fonts and `.cpfont`.
4. Validate Pro firmware QEMU and Classic SDL2 with embedded TTF and static CFF bodies, multiple styles, missing glyphs, malformed faces, CJK/Latin fallback, reflow and saved position. Capture cold/warm render time, heap largest block, PSRAM cache occupancy/eviction and cleanup after switching books and exiting Reader.
5. Exercise sleep/wake, USB storage ownership and SD removal/remount in mocked/host lifecycle tests; defer physical storage and PSRAM acceptance to the consolidated hardware session.

## Current-source baseline and limits

Pro source `3faf4da184ea234276bcb5a8136676b8e16daa16` now passes UI switching between external DejaVuSans TTF and OpenDyslexic static OTF/CFF, setting promotion and cold-restart family/size/page restoration. Font changes safely invalidate and rebuild stale section caches. The separate Pro glyph-cache saturation and long-session results remain tied to their recorded older firmware candidates and are not substitutes for multi-family embedded-font stress. Classic static OTF/CFF is SDL2 host-tested; no Classic firmware-QEMU model exists.

This document records the code boundary and implementation plan; it does not claim publisher-embedded font support is implemented. Shared parser/per-book model work requires the C3 owner contract. No production behavior, partition, firmware-write safeguard or Cloud configuration was changed for this investigation.
