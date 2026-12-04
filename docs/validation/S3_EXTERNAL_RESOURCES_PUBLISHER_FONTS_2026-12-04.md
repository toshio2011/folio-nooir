# S3 external language resources and EPUB publisher fonts — 2026-12-04

## Source and validation provenance

- Repository: `toshio2011/folio-nooir`
- Branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`
- Source: `fbcba9c2bb3ada2f7f7952bbb92b39337ef81d38`
- Base SDK: `958720659ea289ae325e83db20049d0ea844800d`
- S3 SDK: `4d01f71ec5f322987cad4a309684ae2f6f6dc047`
- Python: `3.12.14`; pioarduino: `6.2.0.post1`; semantic-version: `2.10.0`.
- GitHub Actions run `47354386390`: S3 CTest, Classic SDL2, Pro firmware and Classic firmware jobs all passed at the exact source commit. TLS verification remained enabled. Firmware-write safeguards remained set; no firmware write was run.
- Current read-only C3 continuation head: `11fdb42dcb8ddabee9febeeec7370bbb60d0fe30`. It adds reading-session sync but no publisher-family chooser. The shared discovery/resource contract is available; selection UI remains a C3-owned dependency.
- Picco's existing branch received the reusable staged-font cleanup log at `9aa9ae2` on top of `aa2f325`; this forwards staging lifecycle evidence without changing its settings model or parser.

## External language and hyphenation packs

S3 now uses C3's `AssetCatalog`, `LanguageCache`, CPHY v1 pack format, companion indexes and adaptive SD/PSRAM cache policy. English UI and English hyphenation remain built-in fallbacks. External package generation produced 30 UI language packs and nine non-English hyphenation packs. The 39-pack ZIP is `offline-resources.zip`; SHA-256 `dd327a72df7c2ff36c7689b30f5535932d2f25fc7aed84cd37257c003138f7e0`. `zipfile.testzip()` passed. Its manifests identify the source revision and mark build output unsigned; remote package download remains disabled until trusted origins and signing keys are defined.

The current host CTest includes catalog bounds and integrity tests, language allocation and cache tests, transactional install/restart, external French loading, corrupt-resource rejection and built-in English fallback. Firmware builds independently demonstrate the per-device flash effect against the matched pre-integration commit `92cc0d294a27fbbdb572409d85e7b7cf8915ee53`:

| Target | Before flash use | Current flash use | Change | Current static RAM |
|---|---:|---:|---:|---:|
| Pro | 6,231,726 / 6,553,600 (95.1%) | 5,683,202 / 6,553,600 (86.7%) | −548,524 bytes | 101,484 / 327,680 (31.0%) |
| Classic | 6,228,467 / 6,553,600 (95.0%) | 5,679,903 / 6,553,600 (86.7%) | −548,564 bytes | 101,324 / 327,680 (30.9%) |

Both builds retain their existing application partition. The 16 KiB dedicated IRAM region remains fully allocated; that report does not imply that the larger DIRAM region is exhausted. Current linker maps, memory summaries and both matched images are in the private evidence bundle. Host tests verify cache and atomic-install logic, but pack install on physical SD, USB ownership races, and hardware PSRAM behavior remain deferred.

## Embedded publisher fonts

The S3 reader consumes C3's EPUB CSS catalog and streaming resource provider. Native streamed TTF and static OTF/CFF faces flow through the bounded SD staging bridge into the existing S3 font adapter. The `ReaderPersonalizationStore` is authoritative for per-book `epubPublisherFontFamilyId`; profile-wide `CrossPointSettings.epubPublisherFontFamilyId` is no longer used for the selected EPUB face. Cache identity includes publication/generation and face identity; rejected staged resources abort, and committed resources are removed when the renderer releases them.

Pro firmware QEMU used fixture SHA-256 `d8ce11519320dcd972e196fa2635b5c7f7fd717c28b1848879342c5a405288d8`. Embedded `Publisher TTF Fixture` (759,720-byte face, family ID `7935617139117933460`) loaded and rendered with normal page layout. Embedded `Publisher CFF Fixture` (175,808-byte face, family ID `5794104103827311999`) loaded, streamed, restored across cold guest restart, and cleaned its staged file; however, the OpenDyslexic CFF fixture produced severe over-spacing, clipped glyphs, and 1,336 `GFX Outside range` entries per page run. A left-aligned diagnostic reproduced this, so CSS justification was not the cause. Treat CFF resource loading/lifecycle as passed, but this fixture's visual rendering as failed pending a suitable licensed representative fixture and renderer investigation. A separate same-source diagnostic with system Nimbus Sans CFF had normal layout and no out-of-range messages; its system font was not included in the archive and is not a formal acceptance fixture. The QEMU local firmware BIN SHA is `8f8992624079003c76eb924f687d4677c260a4b080566f54048802fce862759e`; ELF SHA is `1f6688a70cbbd836689ee16a3cbeabe79597b5f94541165b6f7765917bd2f226`.

Classic SDL2 host simulation passed its settings restart workflow, five supported reading-format page-turn/exit/reopen cases, static OTF/CFF rendering comparison, and native UI fallback/malformed-font checks. It does not provide publisher-face firmware emulation. This is host simulator evidence, not Classic firmware QEMU or physical-device validation.

## Shared chooser boundary and remaining work

C3's published interface defines discovery, stable family/face IDs, per-book family preference storage, and CSS weight/style ranking. The current C3 continuation branch explicitly has no shared publisher-family chooser; `selectFace()` is host-tested for weight/style, while the per-book preference carries family ID only. S3 firmware QEMU therefore seeds two per-book preference records and verifies production lookup/rendering/isolation. This is not evidence of UI-driven publisher-family selection or UI weight/style selection. Do not introduce a competing S3 preferences model or menu; connect the S3 renderer to the shared chooser/action once C3 publishes it.

Malformed/missing font fallback and face-rank selection have host tests; this QEMU run did not inject a corrupt ZIP face or cover non-Latin publisher font glyph ranges. Per-book cold restart and staging cleanup passed. The renderer QEMU report has no heap samples, so it supports no runtime memory conclusion. Physical PSRAM fragmentation, sleep/USB/SD ownership races, and BLE/Wi-Fi coexistence remain deferred acceptance work. Follow-up CFF visual evidence and screenshot/log hashes are in [`S3_PUBLISHER_CFF_VISUAL_FOLLOWUP_2026-12-04.md`](S3_PUBLISHER_CFF_VISUAL_FOLLOWUP_2026-12-04.md).

## Firmware artifact identities

GitHub Actions run `47354386390` produced the pair and maps stored in the private LFS checkpoint. The CI images are distinct byte outputs from the local pinned builds used by QEMU even though the source commit and declared tool versions match; they are preserved in separate directories and must not be treated as interchangeable. CI SHA-256:

- Pro BIN `b7f158eb2bc89d0cde22a5f8ab849572febcb7c4e8bb04cc102e79cbbd7a2e51`; ELF `717db389fb69feb1e6e8d4cedb71777b519bbd36d732dc83c31fb15f6f27619f`; map `680324f2886ecfc4dc6b4f47480ecdcffbf771dbad8fe0e6c08b665c9ea9de79`.
- Classic BIN `36833195f201bf7ea49544a0d069917a790e8e05971eeabb00b4670e3ea61284`; ELF `654db63c629d2548ef8998341e7ef882bf265fbcf8d8ff1d9456ce2aa0fac53b`; map `1f64a254cf450087220215997a2d46a91ebf0087a3fe03534cde4e18a7c2a8eb`.

The private checkpoint and CFF visual supplement paths, checksums, payload commits and fresh-clone recovery results are recorded in [`S3_ARTIFACT_ARCHIVE.md`](../S3_ARTIFACT_ARCHIVE.md).
