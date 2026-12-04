# EPUB publisher-font discovery interface

This shared interface supplies publication fonts to a device adapter without
choosing a renderer. The C3 bitmap renderer and capability gate stay unchanged;
discovering a publisher font does not make it selectable on C3 or introduce
FreeType there.

## S3 integration

After the EPUB has loaded, the S3 reader discovers faces through the same C3
adapter and streams the selected publication resource into its native-font
adapter. The adapter lazily populates the stylesheet list when the EPUB's CSS
rules came from cache, so cached-reader opens still discover publisher fonts.
`S3PublisherFontStaging` implements the provider's `StagedResourceSink` in a
private directory on SD, verifies the closed file in bounded readback chunks,
and returns an owning `S3NativeFontSource`. The native renderer then performs
random-access reads from that source instead of retaining the EPUB provider.

The Reader-scoped `S3PublisherFontSession` selects a 400/normal face for the
saved family ID, registers the native face at the active Reader size, and
removes its runtime font mapping and staged file on Reader exit. Family and
size are reused across unrelated Reader setting changes; a size change stages
and loads the new scalable size before the next page render. Missing CJK glyphs
can use the currently selected Nooir/SD family through the renderer fallback
map. A malformed or unavailable publisher face falls back to the selected
Nooir font.

`CrossPointSettings.epubPublisherFontFamilyId` follows the C3 shared ID
contract and round-trips in the S3 settings file. The S3 branch has not yet
consumed C3's per-book `ReaderPersonalizationStore`; until that shared store is
integrated, this preference is global on S3. Zero preserves the user's current
built-in or SD-card font selection. The bridge is gated by
`FREEINK_CAP_NATIVE_FONTS` and is only built for native-font-capable S3 targets.

The API boundary remains suitable for Pro, Classic and Picco: each hardware
adapter supplies a bounded random-access source and storage ownership policy;
the C3 catalog/provider format is unchanged. Picco has not yet forward-ported
these files, so parity is a coordination item rather than a claimed result.

```cpp
epub_publisher_font_catalog::Catalog fonts{};
epub_publisher_font_catalog::EpubPublicationFontAdapter publicationFonts(epub);
const auto report = publicationFonts.discover(fonts);

const auto* face = fonts.selectFace(savedFamilyId, 400, kNormalStyle);
if (face) {
  auto provider = publicationFonts.provider(fonts);
  std::unique_ptr<S3NativeFontSource> source;
  const auto status = S3PublisherFontStaging::stage(
      provider, face->id, publicationFonts.generation(), pointSize, source);
  if (status == ResourceStatus::Ok) nativeFamily.load(std::move(source), pointSize);
}
```

`Catalog` family IDs are publication-local hashes of normalized family names.
Face IDs include the family, exact ZIP resource path, CSS weight range, style,
and format. IDs are deterministic for the same publication metadata. Hash
collisions fail closed. Per-book family preferences continue to use the
existing `epubPublisherFontFamilyId` field.

The CSS parser resolves `url()` against the stylesheet directory, decodes CSS
escapes and percent escapes, and rejects network/data URLs, root escapes,
malformed paths, and unsupported WOFF sources. It records TrueType/OpenType
format, normal/italic/oblique style, and CSS weights from 1 through 1000,
including variable ranges. `selectFace()` ranks style before weight so the S3
adapter receives a stable face choice.

## Bounds and validation

- At most 64 stylesheets are inspected, each at most 128 KiB.
- Each `@font-face` block is limited to 1 KiB.
- A catalog holds at most 12 families, 24 faces, and 2 KiB of resource paths.
- A font resource is limited to 8 MiB and each delivered stream chunk to 4 KiB;
  the provider does not copy a complete font into RAM or write into the EPUB.
- ZIP central-directory size and CRC32 are checked against streamed bytes. The
  sfnt signature must match the declared `.ttf` or `.otf` format.
- The `StagedResourceSink` has begin/write/commit/abort callbacks. Bytes remain
  staged until size, signature, CRC, and generation checks pass. Every failure
  after `begin` calls `abort`, so the native-font adapter must not publish a
  staged face before `commit`.
- Missing resources, malformed faces, unsupported formats, oversized inputs,
  consumer errors, integrity errors, and stale generations return distinct
  status or discovery counters. A rejected resource remains unavailable; the
  caller keeps the existing built-in font selection.

The adapter borrows both the `Epub` and `Catalog`; they must outlive each
synchronous provider call. Its generation token is unique within the running
process and changes on `invalidate()`. S3 should invalidate when the EPUB is
reloaded/replaced or SD storage is remounted. Any cached native face must key
its entry by publication identity, generation, and face ID, and discard old
entries when the generation changes.

## C3 and capability policy

The catalog and parser contain metadata only. Rendering remains behind the
existing `Capabilities.publisherFonts` gate. Keep that capability false on C3
while its bitmap renderer cannot consume native publisher fonts; do not add a
FreeType dependency to C3 to implement this interface. The interface does not
alter the existing SD font paths, settings, resource pack formats, or renderer
fallback behavior.

## Validation coverage

`test/epub_publisher_font_catalog` covers CSS parsing and resolution, stable
IDs, weight/style selection, bounds, streamed signature validation, CRC
failure, missing/oversized resources, consumer abort, generation invalidation,
and staged-resource lifetime. The production Epub adapter uses the same
provider contract over read-only ZIP metadata and streaming APIs.
`test/s3_publisher_font_staging` also passes the staged source through the S3
FreeInkFont random-access loader with a real SDK TTF fixture. It checks glyph
rendering, provider integrity rejection, stream interruption, identity
invalidation, private-file cleanup, and orphan cleanup after a simulated cold
restart.
