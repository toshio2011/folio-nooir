# S3/Picco Noto Serif resource compatibility review — 2026-12-08

## Decision and scope

This review applies the Master-approved 1.6.8 font direction: Lexend Deca is the intended default and Bitter the intended alternative; Noto Serif remains an optional compatible resource until an accepted replacement, migration, fallback and matched-resource regression is available. It does not change firmware resources or enable publisher CSS face activation. PR [#30](https://github.com/toshio2011/folio-nooir/pull/30) remains the CSS activation gate.

The scalable engine already used by S3/Picco accepts streamed TrueType/static OpenType sources and renders at physical whole-point sizes. S3's shared font contract covers 8–22 pt and Regular, Bold, Italic, and Bold Italic. Existing Lexend Deca/Bitter resources are OFL-licensed and already have S3 size/style host coverage; Pro firmware QEMU has active render evidence for Lexend at 8/14/22 pt and Bitter at 14/22 pt. This remains the selected replacement direction and does not need another font engine or a second package format.

## Noto Serif candidates

### Native scalable TTF source set

The repository's existing Noto Serif source set is four static TTF faces from CrossPoint source commit [`c5f82709c00f76ef4fdd1e8995400c7947549c94`](https://github.com/uxjulia/CrossPoint/commit/c5f82709c00f76ef4fdd1e8995400c7949c94), with the adjacent SIL Open Font License 1.1 notice. The OFL permits bundling and redistribution provided the license/copyright travels with the fonts. No Reserved Font Name is declared after the copyright line. These original, unmodified files are individually readable scalable TTF sources; FreeType can scale them for all whole-point sizes 8–22 without generating fifteen bitmap size variants.

| Face | Bytes | SHA-256 |
| --- | ---: | --- |
| NotoSerif-Regular.ttf | 504,932 | `a7e8ea1ab7e7d368b001c892d6148325fffc849a46e030e55e1bdc597bbe939d` |
| NotoSerif-Bold.ttf | 506,864 | `1b941681106aae26ead3a24c6f15b51f994b1b26adce8742a37ce96648f0fe0a` |
| NotoSerif-Italic.ttf | 534,156 | `15d5f8050fc1f142545e7a26a50bd07a0434eca535d4d98aad9d5e8f03741e43` |
| NotoSerif-BoldItalic.ttf | 534,540 | `2400339667ad2701320aa671e337d1632731e56b397564afe14e981124b899c6` |
| OFL.txt | 4,489 | `be2f3f8727ac2e18b714ad1c4336d4ddb3f3adbeb9a7f70bfab74d21f4d2b3fb` |

The uncompressed four-face font payload is **2,080,492 B**; including its license is **2,084,981 B**, before package metadata or archive overhead. It includes Latin/Greek/Cyrillic coverage, but does not replace Arabic/Quran coverage or shaping; preserve the existing Arabic/Quran fallback and validate any other required scripts independently.

**The prior adapter gap is implemented in S3 commit `a3fdceb12c83bd82c1822e1e203aca7d17835ee5`.** `SdCardFontRegistry` now discovers a complete Regular/Bold/Italic/BoldItalic static set; `SdCardFontManager` forwards the shared physical `fontSizePt` (8–22) to the existing streamed native family. The static-face adapter validates style metadata and switches one open source/FreeType face at a time, preserving the existing workspace and cache bounds. Incomplete sets retain the legacy single-source path, and CPFONT precedence/sizing is unchanged. Exact-source Actions `48024507099` passed Pro/Classic firmware builds, CTest 851/851 and Classic SDL2 static OTF/CFF rendering. The Noto files were covered by focused host adapter tests at all 15 point sizes/four styles; this establishes adapter compatibility, not device acceptance. Pro firmware-QEMU rendering, malformed/missing-face handling with the actual SD pack, full SD/USB lifecycle and physical measurements remain separate gates.

As a result, the four TTFs are a **viable source candidate, not an accepted S3/Picco downloadable pack yet**. Picco can reuse the same package and bounded resolver once its adapter consumes the shared contract, but needs its own exact-source and device acceptance. C3's bitmap renderer remains compatible only with actual CPFONT assets; no conversion or assumption makes these TTFs CPFONT.

### CrossPoint CPFONT v4 candidate

Master's reviewed `sd-fonts-m1-b4-r14` Noto Serif package is 1,085,376 B, SHA-256 `75ee013c87a2ff8fb4e62224999b31b8e64c298cfdc93056d66a5777ea770bd6`. It is a CPFONT v4 bitmap bundle with discrete 8/10/12/14/16/18 pt resources. The current S3 native source expects random-access TTF/static OTF and FreeType parsing; it cannot consume CPFONT as a native source. This candidate also lacks the 20, 21, and 22 pt sizes and all other 1 pt steps, so it cannot alone meet the scalable S3/Picco package requirement. Keep it identified as a legacy/shared bitmap resource where that renderer supports it; do not label it native S3/Picco-compatible or feed it through `S3NativeFontSource`.

### Flash and replacement implications

The accepted font decision estimates current embedded Noto Serif bitmap arrays at approximately 1,079,862 B from declarations and ESP32 struct sizes; this is not a linker measurement. The S3 map at source `49b9a363` previously attributed about 1,080,118 B of linked Noto Serif rodata. The 2.08 MB uncompressed four-static-TTF Noto pack is larger than that approximate bitmap payload. It may be a downloadable/manual SD pack, but it is not a flash-saving embedded replacement candidate on those numbers. Do not claim savings from source-file size or the CPFONT package's compressed size. Any future removal requires matched Pro and Classic source/toolchain/partition builds, linked ELF/MAP symbol attribution, BIN delta, runtime minimum/largest heap, PSRAM/stack, cold/warm latency, reading/layout/fallback tests, migration tests, and archive recovery. Keep the embedded Noto Serif and Arabic/Quran tables until those gates pass.

## Package contract for Website and Picco

- Publish no resource yet. Website's production catalog remains empty until the native style resolver and device-specific acceptance pass.
- Represent any future scalable asset separately from `cpfont`, with an explicit native TTF package type and exact compatible profiles (X4 Pro, X4 Classic, Picco only after each validates it); do not infer compatibility from generic `x4`.
- Package all required face files plus `OFL.txt`, copyright/source repository and immutable source commit, per-file SHA-256 and byte count, aggregate package SHA-256 and byte count, family ID from the shared contract, style mapping, supported 8–22 pt range/1 pt step, script/fallback limits, and minimum firmware/profile requirements.
- Preserve files unmodified when using this candidate. If subsetting or modifying later, review OFL attribution/Reserved Font Name requirements and record reproducible source/build provenance.
- Document manual installation through the existing SD font roots `/.fonts/<family>/` or `/fonts/<family>/`, preserving the resolver's exact four-face filenames and shared family ID. Do not advertise the candidate as an accepted replacement pack until device-specific acceptance passes.
- Keep the existing shared stable family preference and chooser. Do not create a Noto-specific settings model, catalog, parser, or CPFONT bridge.

## Reused evidence and acceptance gaps

- Existing Lexend/Bitter active-font, persistence, and memory evidence: [`S3_SHARED_BUILTIN_FONTS_2026-12-08.md`](S3_SHARED_BUILTIN_FONTS_2026-12-08.md). Actions `48004361162` and `48010780154` already cover exact Pro/Classic builds, 847/847 CTest, Classic SDL2, and Pro firmware-QEMU typography/per-book persistence. No duplicate build was run for this source/resource review.
- Existing S3 streamed adapter and one-stage budgets: [`S3_NATIVE_FACE_RENDER_ADAPTER_2026-12-08.md`](../integration/S3_NATIVE_FACE_RENDER_ADAPTER_2026-12-08.md). It retains one staged face, a 16 KiB glyph workspace and bounded 64 KiB PSRAM glyph cache; production publisher CSS activation remains gated on PR #30.
- The earlier single-selected-path limitation is resolved in the S3 source checkpoint above. It did not change embedded font data, shared settings, EPUB parser/call sites or publisher CSS activation.
- Exact-source Pro firmware-QEMU now rendered the four authentic faces from SD at 8/14/22 pt with mixed style runs; the 8–22 pt full range and authentic style metadata were covered by host adapter tests. Still required before calling a Noto downloadable pack accepted: malformed/missing-face recovery, broader Arabic/Quran fallback and mixed-script cases, cold-restart and cache/resource/SD/USB lifecycle, package checksums/catalog requirements, and Picco's own build/simulator acceptance. Physical display, PSRAM, heap and latency acceptance remains separate. Embedded Noto Serif stays until replacement gates pass.
