# S3 publisher-font staging bridge checkpoint — 2026-12-04

## Accepted upstream checkpoints

- Shared C3 provider source: `408572556d5828678e6df1275b5fdf5ab07176d1`.
- C3 Actions run `47306568342`: user-confirmed host regression, production firmware build, and QEMU boot passed.
- S3 Actions run `47309543254`: user-confirmed host CTest, Classic static OTF/CFF rendering, and native UI font/fallback passed.
- S3 development branch before this local implementation: `a66084d72bbe0905a8fbf2faa783911c5143905e`.

## Implementation in this checkpoint

The S3 source imports the C3 publisher-font catalog, CSS discovery, ZIP-backed
EPUB resource provider and their upstream tests. `Epub` now exposes cached and
lazy stylesheet discovery plus central-directory size/CRC metadata. The new
`S3PublisherFontStaging` maps C3's staged begin/write/commit/abort callbacks to
a private SD directory. The bridge caps resources at 8 MiB and chunks at 4 KiB,
verifies exact length, sfnt signature and CRC after closing the temporary file,
then atomically renames it and returns a random-access `S3NativeFontSource`.
The owning source removes only its own committed file after renderer release.
Boot cleanup removes bounded batches of private orphan files after SD mount.

`S3PublisherFontSession` discovers and selects the saved 400/normal family,
registers a native Reader face at the selected scalable size, routes missing CJK
glyphs through the selected Nooir/SD face, and detaches the runtime font and
staged file when Reader exits. It reuses the current family/size across unrelated
settings changes and reloads after size changes. Malformed or unavailable faces
fall back to the existing Nooir reader selection. The source's content identity
includes face, publication generation, size and CRC so replacement resources do
not reuse stale glyph-cache identity.

The shared `epubPublisherFontFamilyId` field is added to S3 settings and uses
C3's stable family-ID contract. It is currently profile-wide in this branch;
the S3 source does not yet include C3's per-book `ReaderPersonalizationStore`,
and no device-specific preference model was introduced. The shared UI for
choosing publisher faces remains a C3-owned integration point. Zero preserves
the user's existing built-in or SD font selection.

## Validation

- Focused publisher catalog/provider and S3 staging CTest: **31/31 passed**.
- Deterministic settings serialization contract: **4/4 passed**.
- The bridge test stages the SDK DejaVuSans TTF through the mock EPUB provider,
  loads it through the actual S3 FreeInkFont random-access renderer, renders a
  glyph, confirms unsupported-glyph reporting, and checks file/cache cleanup.
- Tests also cover malformed integrity, interrupted write/abort, face/generation
  cache identity, invalid size rejection, and cold-restart orphan cleanup that
  leaves unrelated font files untouched.
- Exact-source Pro and Classic firmware profiles compiled successfully from source `f8678f7d11a3262c12d4c1759a11f1328cf3fd19` with flashing disabled. BIN/ELF/map pairs were generated; memory reports are below.
- The embedded-font QEMU probe is blocked because a preloaded SD settings file did not reach the firmware settings provider; details are in [`../investigations/S3_PUBLISHER_FONT_QEMU_SETTINGS_SEED_2026-12-04.md`](../investigations/S3_PUBLISHER_FONT_QEMU_SETTINGS_SEED_2026-12-04.md). No `PUBFONT Loaded` event was observed. Host validation covers the actual native renderer and SD ownership mock; UI selection, embedded EPUB rendering in firmware QEMU, per-book preference persistence, Picco reuse, and physical PSRAM/SD lifecycle remain open.
- The complete current-source CTest suite passed **783/783**; settings schema contract passed **4/4**. Pro QEMU runner `run_s3_pro_qemu_native_font_family_switch.py` passed with this firmware BIN: external SD TTF↔CFF changes rendered distinct pages, two preference saves promoted atomically, three stale section-cache entries were invalidated/rebuilt, and selected CFF/16 pt/reading position restored after cold restart. This QEMU fixture tests existing SD fonts; it does not select or render an EPUB-embedded publisher face. The runner collected no heap samples, so it is not memory evidence. Median BW render was 111 ms; median total page render was 3,023.5 ms over six measured pages.

## Firmware build and resource baseline

Both profiles used the committed SDK submodules, Python 3.12.14,
pioarduino 6.2.0.post1, semantic-version 2.10.0 and PlatformIO's pinned
Espressif32 toolchain. `NOOIR_DISABLE_FIRMWARE_FLASHING=1` and
`NOOIR_EXPERIMENTAL_DEVICE_BUILD=1` were set for both commands. No upload,
flash validation, or partition modification occurred.

| Profile | App bytes | App use | Flash data | Flash code | DIRAM | Dedicated IRAM | BIN SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---|
| Pro | 6,231,726 / 6,553,600 | 95.1% | 3,279,208 B | 2,822,876 B | 184,466 / 341,760 B (53.98%) | 16,384 / 16,384 B (100%) | `8ed5226e8e7a03521426ae67c9dfb18283ad9ecac902de1fe331aecb62792145` |
| Classic | 6,228,467 / 6,553,600 | 95.0% | 3,284,072 B | 2,815,332 B | 183,831 / 341,760 B (53.79%) | 16,384 / 16,384 B (100%) | `3dc81b0c453655a198028e0dec9c6ab80d8a11f3ce5a75208199948d6ba47cef` |

ELF SHA-256: Pro `6e59e761b750bad3ebb5fdea3fd291f91d1f4e3644fadfab301912c1cc847403`;
Classic `f152e7d312a30febd4b0f33edd45797eb9f562ba637c88c7c3d77f107ee8a45d`.
The compiler emitted 319,000 B of deduplicated translation strings plus offset
tables in each profile. The ten currently linked serialized hyphenation tries
total 350,397 B in each image. These are S3's exact per-device pre-optimization
resource measurements, not savings. No external language/hyphenation pack has
yet been integrated into either image, so no S3 reduction is claimed. The C3
322,838-byte saving must not be projected onto either S3 profile. Rebuild
each target separately after the C3 shared format/cache backend is adopted to
measure net savings and overhead independently.

The complete 97,739,766-byte BIN/ELF/map and validation bundle is preserved in
the private archive at `folio-nooir/s3/checkpoints/2026-12-04-publisher-font-f8678f7d/bundle.zip`; outer SHA-256 is
`7466c5da95e1f09eeab9f465229d358192a50d4109a6cb957fa7ba7479f86131`. Its
LFS pointer was validated before commit, and a fresh checkout at archive commit
`842dd36211e293e49f1ec2503b47660c25c3e61f` retrieved the object and passed the
outer checksum, ZIP integrity, and all 26 embedded hashes. The archive index and
recovery record were updated at `d0522c2`.

The first PlatformIO attempt hit a pioarduino bootstrap metadata mismatch:
`platformio-core` 6.1.19's distribution is named `pioarduino-core`, although the
pinned ESP32 platform requests it under the historical `platformio` alias. The
exact pinned archive was installed into the ignored workspace cache with TLS
verification enabled; a local-only alias recognition in the ignored installed
platform bootstrap allowed the pinned build to continue. No tracked PlatformIO
or shared Cloud configuration changed. The attempted pio package downloads
retained TLS verification; no TLS disable was used.

## Language and hyphenation resource optimization

C3's published external-resource work is the reference implementation for
`AssetCatalog`, CPHY v1 packs, `LanguageCache`, and adaptive `AssetCacheStorage`.
C3 measured a 322,838-byte net reduction and approximately 88% application flash
use. S3 still compiles its existing translation and serialized hyphenation
resources into each device image. No C3 resource parser/store has been ported to
S3 in this checkpoint and no S3 size reduction is claimed. Next, port the shared
formats through the S3 storage/PSRAM backend, then build Pro and Classic
separately and validate offline fallback, corrupt/missing resources, SD/USB
ownership and cache lifecycle before claiming any target-specific savings.

## Reproduction and safety

Use the pinned Python 3.12, pioarduino 6.2.0.post1, and semantic-version 2.10.0
environment with SDK submodules at their committed revisions. PlatformIO state,
dependencies, firmware outputs and logs remain under the ignored `.cloud` and
build directories. TLS verification remains enabled using the Cloud-managed CA
bundle. Pro/Classic firmware commands retain both
`NOOIR_DISABLE_FIRMWARE_FLASHING=1` and
`NOOIR_EXPERIMENTAL_DEVICE_BUILD=1`; no upload or partition changes are part of
this checkpoint.
