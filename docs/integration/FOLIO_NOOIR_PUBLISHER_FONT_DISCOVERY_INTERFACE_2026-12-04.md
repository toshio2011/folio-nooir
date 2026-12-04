# EPUB publisher-font discovery interface

This shared interface supplies publication fonts to a device adapter without
choosing a renderer. The C3 bitmap renderer and capability gate stay unchanged;
discovering a publisher font does not make it selectable on C3 or introduce
FreeType there.

## S3 integration

After the EPUB has loaded, the S3 reader can discover faces and stream the
selected publication resource into its existing native-font adapter. The
adapter lazily populates the stylesheet list when the EPUB's CSS rules came
from cache, so cached-reader opens still discover publisher fonts:

```cpp
epub_publisher_font_catalog::Catalog fonts{};
epub_publisher_font_catalog::EpubPublicationFontAdapter publicationFonts(epub);
const auto report = publicationFonts.discover(fonts);

const auto* face = fonts.selectFace(savedFamilyId, requestedWeight, requestedStyle);
if (face) {
  auto provider = publicationFonts.provider(fonts);
  const auto generation = publicationFonts.generation();
  // Pass a StagedResourceSink that writes into the existing streamed adapter.
  // Its commit callback publishes the face only after provider validation.
  const auto status = provider.stream(face->id, generation, 8u * 1024u * 1024u, sink);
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

`test/epub_publisher_font_catalog` has 24 focused cases covering CSS parsing
and resolution, stable IDs, weight/style selection, bounds, streamed signature
validation, CRC failure, missing/oversized resources, consumer abort, generation
invalidation, and staged-resource lifetime. Three fixture tests compile the
production Epub adapter against in-memory ZIP/EPUB behavior and cover
stylesheet-cache discovery, invalidation after open, and unavailable stylesheet
lists.

Integrated host CTest passed **931/931** at test commit
`408572556d5828678e6df1275b5fdf5ab07176d1` in Actions run `47306568342`. The
exact-head Original X4 C3 production profile compiled at 5,765,219 / 6,553,600
app-flash bytes (88.0%) and 69,212 / 327,680 static RAM bytes (21.1%). The
firmware BIN SHA-256 is `9ba772317d151843dcbc913a71fc664e9a03927e7350008b81ffc6ac4a0bca70`;
the ELF SHA-256 is
`0357484aefe82c71811eb505377c60e89a2f02a793e9538530536e257fda7230`. The
exact-head QEMU smoke passed and reached the app hardware-discovery marker.
SDL2 X3/X4 builds and headless five-format checks passed at unchanged product
source commit `615b2d954017ef736cf90bb4235a8169c9629fd9` in run `47305376384`.
These are host/Cloud results, not physical-device acceptance.
