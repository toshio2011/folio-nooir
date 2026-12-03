# Pro native CFF glyph-cache saturation — 2026-12-03

## Provenance and scope

- Documentation checkout: `f6526398ded1a61504f444e6be38075dd563e331`, branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Firmware source: preserved CFF candidate built from `2756113f2ebd9e8c05cf33e817655f1883fa338f`; Pro BIN SHA-256 `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08`; ELF SHA-256 `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445`.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Emulator: eink-qemu 0.9.2, X4 Pro / UC8279-68. The runner checked both firmware hashes, generated a disposable FAT32 SD image and isolated XDG state. No build or firmware write occurred.
- Runner: [`run_s3_pro_qemu_native_font_cache_stress.py`](../../scripts/run_s3_pro_qemu_native_font_cache_stress.py), SHA-256 `fc82404c3ae633580bffc272f2f44815490c83f944a42f66314e4e67b8cd7bfc`.
- Deterministic EPUB generator: [`generate_s3_native_font_stress_epub.py`](../../scripts/generate_s3_native_font_stress_epub.py), SHA-256 `c93744ec1db3947e82a0b03620b815d37ca7941aa2fad248727de1b3d6ad0559`.

## Result

The single guest session opened one 12-chapter EPUB and rendered seven pages over six page turns. The external OpenDyslexic static OTF/CFF fixture exercised 94 distinct Latin-1 codepoints (U+00A1–U+00FF), repeated 96 times in the text. The 8,813-byte EPUB SHA-256 is `7b9b12635b1f42f46a57b1254af9009b2c1d0f2ee3d33ce023541c4a6a49ae65`; the font SHA-256 is `215f0b29780dbafa8c02f2f22118fb9e2ab6b27b6686e3f13c8754041a035f64`.

The complete 64-slot cache reached capacity and evicted 2,326 entries while sustaining 10,526 hits, 2,390 misses and 2,390 inserts. No missing-glyph log was emitted for this fixture's supported glyphs, the guest passed crash checks, and Reader exit returned memory near its pre-Reader level.

| Metric | Observed |
| --- | ---: |
| Guest duration | 43.3 s |
| Page renders / turns | 7 / 6 |
| Page-render time | 2,155–2,923 ms; median 2,240 ms |
| CFF cache arena / slots | 65,536 B / 64 |
| Cache occupancy / evictions | 64 / 2,326 |
| Internal free heap while Reader active | 188,548 B |
| Internal largest free block while active | 142,952 B |
| Minimum internal free heap | 150,348 B |
| Internal free heap after Reader exit | 198,416 B |
| Largest internal block after Reader exit | 143,236 B |
| PSRAM free range | 7,255,744–7,670,028 B |
| Largest PSRAM block range | 7,247,484–7,429,800 B |

This confirms firmware-QEMU cache saturation and continued rendering after LRU evictions for the supported Latin-1 fixture. Memory recovered after Reader exit in this short stress case. The observations do not establish long-duration allocator stability, physical PSRAM behavior, embedded EPUB font discovery, missing-glyph fallback, malformed-font recovery, font switching, UI fallback, Dark Mode/Text Darkness, or resource ownership across sleep and USB/SD transitions. The older firmware candidate also logs an unrelated startup settings migration failure with the minimal QEMU fixture; this run did not exercise settings save/restart.

An exploratory broader fixture used Latin Extended, Greek and Cyrillic ranges. Its chosen font covered 645 of 814 requested codepoints; firmware correctly logged unavailable glyphs, so it cannot be counted as a fallback pass. That trial saturated the cache but was not a clean validation. Do not infer missing-glyph fallback behavior from either the supported Latin-1 pass or this unsupported-range diagnostic.

## Evidence and retrieval

The full sanitized report, guest logs, heap snapshots, selected screenshot, exact stress EPUB, runner/generator source, step script and embedded checksums are archived privately at `folio-nooir/s3/validation/2026-12-03-pro-qemu-native-font-cache-stress/evidence.zip`. The bundle excludes the 2,050 MiB disposable SD image and firmware BIN/ELF already preserved in the checkpoint archive. See [`S3_ARTIFACT_ARCHIVE.md`](../S3_ARTIFACT_ARCHIVE.md) for the payload SHA, archive commits and fresh-clone recovery result.

## Next validation

Repeat with multiple supported native font families, larger books and longer single-process reading sessions; record cache occupancy, eviction/reload, heap slope and largest-block recovery. Add per-book font/size changes and reflow only after a current-source firmware build is available. Validate embedded EPUB fonts, UI fallback, malformed/missing glyph recovery, sleep and USB/SD ownership separately. Classic CFF remains SDL2 host evidence because eink-qemu 0.9.2 has no X4 Classic machine; its generic X4 Pro compatibility probe does not provide Classic display/input validation.
