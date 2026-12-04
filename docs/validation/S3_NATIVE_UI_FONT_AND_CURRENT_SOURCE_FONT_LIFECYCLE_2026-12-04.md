# S3 native UI font integration and current-source lifecycle — 2026-12-04

## Source and build provenance

- Branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Firmware sources are the S3 checkout at `ac24b935b59d10d3021664a72aa904bc36be6531` plus the native UI scalable-family changes in the source checkpoint referenced by this report.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Toolchain: Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, esptool 5.1.2 and Xtensa 14.2.0+20251107.
- PlatformIO downloads used the verified system CA bundle; TLS checking stayed enabled. All build outputs and temporary simulator state stayed under the Cloud workspace.

## Current firmware output

| Target | BIN SHA-256 | ELF SHA-256 | Application slot | Static RAM |
|---|---|---|---:|---:|
| Pro `nooir167_x4pro_ble_exp` | `91431876731959d65e4a102e058b23fa17c897dce106aefd67af83c30b140169` | `80a4b279b1e50d2027731d20e50632c81f8a46f53d4ac838108692a58fa7f181` | 6,209,074 / 6,553,600 B (94.7%); 344,526 B free | 99,164 / 327,680 B (30.3%) |
| Classic `nooir167_x4classic_ble_exp` | `f322c4ba0b7d66aa826086af8a68e20120bb3802c50136fd9850808cb2c2d9d4` | `c079880b49c41dfa661a5b3781a9fcc01f58a2b4b6f0cdaedd3948198239157a` | 6,198,899 / 6,553,600 B (94.6%); 354,701 B free | 99,004 / 327,680 B (30.2%) |

Dedicated linker IRAM is 16,384 / 16,384 B in each profile. This is the dedicated IRAM region, not total IRAM/DIRAM attribution. The application partitions were unchanged. Full BIN/ELF pairs, linker maps, build logs, tool metadata and checksums are preserved in the private archive bundle listed in `docs/S3_ARTIFACT_ARCHIVE.md`.

## Implemented S3 native UI path

S3 native scalable font families can now be selected for UI roles without an exact legacy `.cpfont` 8/10/12 pt pack. The S3 UI font manager loads the selected TTF/static OTF/CFF face at the requested 8, 10 and 12 pt sizes, while C3/stock compatibility continues to require the existing `.cpfont` sizes. UI instances disable their own native glyph-bitmap arena because those roles are low frequency; Reader font instances retain the existing bounded glyph cache. Existing built-in and language fallback mappings remain available when the chosen family cannot supply a glyph.

Classic CFF-profile SDL2 host validation found OpenDyslexic, loaded it for custom UI roles, confirmed the low-frequency UI cache was disabled and produced a home screenshot with pixels different from the built-in font. Evidence: simulator SHA-256 `e08b02f933a565912890b33bee43290204c2c2dc61a7b0e1ad4b5436658f51d8`; OTF/CFF fixture SHA-256 `215f0b29780dbafa8c02f2f22118fb9e2ab6b27b6686e3f13c8754041a035f64`; built-in and native screenshots `db3953f07f2970264c3ae866a324e555bb57c62d0e51871f8afb962c7ee8c911` and `d895f0723a4a77e38fb7cd9bf1bc836254c5abdb54ddfc97e9f6a558dcbcfbcd`.

The separate CMake/CTest host suite passed 733/733, including the new S3-only compatibility case and unchanged legacy gate. Pro and Classic firmware targets both compiled successfully.

## Current Pro firmware-QEMU regression

The current Pro BIN/ELF pair passed UI-driven switching OpenDyslexic static OTF/CFF → DejaVuSans TTF → OpenDyslexic static OTF/CFF. Both settings changes passed temporary-file validation and promotion. Rendered page pixels distinguished the selected faces; stale section-cache entries were invalidated and rebuilt. After a cold guest restart, the selected CFF family, 16 pt size and spine/page position were restored. The page-body SHA-256 was identical before shutdown and after restart: `7d601cc6d561e21ea3d997f752ec3efe5e322fd6c012423e2c6485ab3cd2e787`. Two expected stale-cache invalidations were observed. Full sanitized run data is in the private artifact bundle.

This is firmware QEMU evidence, not a physical Pro display, touch, SD, PSRAM or power result. Classic UI/font evidence is SDL2 host simulation, not Classic firmware QEMU or physical validation.

## Publisher font contract and limits

Publisher-embedded EPUB fonts are not yet implemented. The current shared EPUB CSS parser still ignores `@font-face`; the S3 registry accepts one external SD face path per family. S3 does not introduce a competing CSS parser, publisher catalog or per-book preference store. The C3/1.6.8 owner must define stable resource/family metadata and per-book selection semantics; S3 will own bounded streamed-face handles, native rendering, PSRAM glyph quotas and Reader/sleep/USB/SD cleanup behind that contract. Required contract fields and safety constraints are in [`S3_PUBLISHER_EMBEDDED_FONT_INTEGRATION_2026-12-04.md`](../investigations/S3_PUBLISHER_EMBEDDED_FONT_INTEGRATION_2026-12-04.md).

Still open: publisher font extraction and selection, malformed-face and missing-glyph recovery, broader deterministic mixed-script coverage, multiple embedded families/styles, cache limits across multiple families, Native UI fallback glyph proof, per-book preferences, font cleanup across sleep/USB/SD transitions, longer current-source memory trend and physical PSRAM/display acceptance. No physical firmware write, stable merge, public release or firmware-write safeguard change occurred.
