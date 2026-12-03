# FreeInkFont TTF and static OTF/CFF host baseline — 2026-12-03

## Result

The S3 SDK's existing `freeink-sdk-s3/libs/font/FreeInkFont/test/host/run.sh` passed on the current pinned SDK gitlink. It used the repository's already tracked DejaVuSans TTF and OpenDyslexic OTF fixtures, ran its instrumented tests under ASan/UBSan, and made no firmware writes.

- FreeInkFont render/options TTF test: **42/42**.
- Minimal build profile: **7/7**; explicit optional-features-off profile: **7/7**.
- Static CFF faces: OpenDyslexic Regular, Bold, Italic and Bold Italic all passed metadata inspection and `A` glyph rasterization. The test exercised memory and stream face initialization, 16 px sizing, and None/Auto/Light/Native hinting. Accented glyph rendering is exercised where the face reports that glyph.
- Compiler stack-frame checks passed for the autofit module, raster module and CFF interpreter module.
- Default-render parity hash was `7656bad41d252034` across the tested optional-module profile.

## Evidence and boundary

Sanitized log, report and checksums are privately archived at `folio-nooir/s3/validation/2026-12-03-freeink-font-cff-host/evidence.zip`, private archive commit `ae04ee40bece73d4d4b01ed80c17f659b76b656b`, size 3,527 bytes, SHA-256/LFS OID `877335b5f6920d3d7061e3e34b416e3cfd155aec058dd46c54fda46d2dc6308c`. A fresh clone verified outer SHA-256, ZIP integrity and all embedded hashes.

This validates the SDK font component on the host; it does not show that Nooir's Reader uses this subsystem. It does not establish Classic SDL2 CFF behavior, firmware-QEMU output, `.cpfont` compatibility inside a native-font-enabled application, malformed-font fallback, publisher-embedded EPUB font discovery, native UI fallback chains, bounded PSRAM glyph caching, rendering quality on e-paper, or font ownership across sleep/USB. These remain S3 integration gates. Shared font selection/settings stay C3-owned.
