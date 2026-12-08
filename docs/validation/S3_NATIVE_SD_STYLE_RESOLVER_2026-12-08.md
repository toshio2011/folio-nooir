# S3 native SD style-set resolver — 2026-12-08

## Source and implementation

Implementation is S3 commit `a3fdceb12c83bd82c1822e1e203aca7d17835ee5` on `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.

- `SdCardFontRegistry` recognizes a complete native style set in an existing family directory using `<family>-Regular.ttf`, `-Bold.ttf`, `-Italic.ttf`, and `-BoldItalic.ttf` (also `_` separators; extension and style suffix case-insensitive). It only marks the four-face route complete when all styles are present. It retains the legacy single-source path for variable/single-face native fonts and keeps `.cpfont` discovery intact.
- `S3NativeFontFamily::loadStyleSet()` checks each source's TTF/OTF validity, consistent internal family name, authentic weight/italic metadata, per-file size limit and stable content identity. The existing renderer adapters use four style proxies over one `FtFont` and one streamed SD source. A style change closes the active face/source before opening the requested style file. The existing 16 KiB workspace, bounded 64 KiB PSRAM glyph cache, GSUB/GPOS limits, cache fingerprinting and Arabic fallback route are retained.
- `SdCardFontSystem` forwards shared `SETTINGS.fontSizePt` to native SD-family loading/reload, allowing the complete 8–22 pt range. CPFONT continues to use the existing legacy size enum and closest-pack-size mapping. When both formats are in one family directory, existing CPFONT precedence remains.
- No settings, family IDs, persistence, chooser, parser, embedded font data, partition, or publisher CSS callsite changed. PR #30 remains the publisher CSS activation gate. Noto Serif bitmap resources and Arabic/Quran fallback remain.

## Focused host validation

- `S3NativeFontSourceTest`: **9/9**. Includes actual Noto Serif Regular/Bold/Italic/BoldItalic file metadata and glyph rendering at all 15 whole-point sizes from 8 to 22; each style maps to its corresponding file; the test storage observed at most one open font file. A wrong-style file set is rejected and cleanup returns allocator, workspace, cache and file counts to baseline. Existing malformed/short-read, fingerprint invalidation and long-session/cache bound cases also pass.
- `font_selection_compatibility_test`: **14/14**. Registry tests validate complete/incomplete face sets, exact style path mapping, Regular as the selected legacy path, and unchanged CPFONT inventory when both formats are present.
- Focused CMake build and test runs used the existing Cloud venv and build tree. This is host evidence only; it does not measure ESP32 heap, PSRAM behavior, page latency, or panel quality.

## Exact-source validation and remaining gates

Actions [48024507099](https://github.com/toshio2011/folio-nooir/actions/runs/48024507099) was triggered by this source. At report preparation, the Pro and Classic firmware builds, applicable host suite and Classic SDL2 job were still running; no result is claimed yet. The workflow uses the pinned pioarduino 6.2.0.post1 / semantic-version 2.10.0 environment and TLS verification.

After exact-source CI passes, preserve and archive matching Pro/Classic BIN/ELF/MAP and regression evidence. Add Pro firmware-QEMU rendering of this SD style-set path across representative sizes/styles before describing it as simulator-accepted. Measure cold and warm style switches, reflow and page turns, plus internal heap/largest block and PSRAM. Keep physical display/SD lifecycle/latency acceptance separate. Picco was asked to consume the S3 registry/renderer adapter from the same commit; Picco's own build and simulator acceptance remain separate. No device was flashed.
