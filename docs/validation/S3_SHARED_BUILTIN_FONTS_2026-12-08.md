# S3 shared built-in font contract — 2026-12-08

## Checkpoint and scope

- Firmware source: `49b9a3634f0fbb509b63021c29a1a4380505572b` on `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Shared contract: PR #32 merge `dc7447b0e2771eadcf644aae731f75b06ec6d110`.
- Exact-source Actions: [48004361162](https://github.com/toshio2011/folio-nooir/actions/runs/48004361162), all jobs passed: Pro and Classic firmware, CTest **847/847**, and Classic SDL2.
- Stable IDs and physical sizes use the shared `readerFontFamilyId` and `fontSizePt` contract and `ReaderPersonalizationStore`; S3 reuses FreeInk/FreeType and its existing native-font manager/source. No alternate settings model, font engine, or EPUB CSS parser was added.
- PRs #28 and #30 remain open. Publisher CSS face activation remains gated on those shared dependencies.

## Pro firmware-QEMU typography

The matching Pro BIN/ELF from Actions 48004361162 were run with QEMU 0.9.2 using isolated writable SD images. Seeded settings were accepted by firmware persistence (`settings_candidate=main ... validation=1`). Logs confirm native face activation for Lexend Deca at 8, 14 and 22 pt and Bitter at 14 pt. Each scenario opened the sample EPUB, rendered the cover and chapter text, turned pages, captured a screenshot, sampled memory and exited Reader. QEMU performed no device firmware writes.

| Native face | Cold first render | Warm render(s) | Internal free heap during Reader → exit | Largest internal block during Reader → exit | PSRAM free during Reader → exit |
|---|---:|---:|---:|---:|---:|
| Lexend Deca 8 pt | 5,424 ms | 2,444 / 1,667 ms | 185,936 → 195,844 B | 135,180 → 146,772 B | 7,449,500 → 7,669,516 B |
| Lexend Deca 14 pt | 5,424 ms | 2,325 / 1,526 ms | 185,740 → 195,844 B | 135,180 → 146,772 B | 7,449,304 → 7,669,516 B |
| Lexend Deca 22 pt | 5,424 ms | 2,922 / 1,466 ms | 167,392 → 195,844 B | 126,536 → 146,772 B | 7,448,900 → 7,669,516 B |
| Bitter 14 pt | 5,433 ms | 2,374 / 1,594 ms | 185,740 → 195,844 B | 135,184 → 146,776 B | 7,233,032 → 7,669,516 B |

The PSRAM largest free block ranged from 7,225,520 to 7,541,504 B across these runs; total free PSRAM and largest contiguous block are reported separately. The firmware's existing bounded cache and Reader cleanup paths remain in use. QEMU timings include the simulated display pipeline and are not physical-device latency measurements. These are cold-start selection cases, not in-session family switching or UI font-size changes.

The post-turn chapter screenshots show distinct Lexend/Bitter line breaks at 14 pt and distinct Lexend layouts at 8/22 pt. They are stored with the raw QEMU logs, heap snapshots and runner in the private evidence bundle.

## Linked resource impact

| Target | Linked app flash | App partition | Free app space | Static RAM |
|---|---:|---:|---:|---:|
| X4 Pro | 6,197,142 B (94.6%) | 6,553,600 B | 356,458 B | 101,556 / 327,680 B (31.0%) |
| X4 Classic | 6,194,103 B (94.5%) | 6,553,600 B | 359,497 B | 101,396 / 327,680 B (30.9%) |

Compared with the previously accepted stable-adapter build reports (Pro 5,688,014 B; Classic 5,684,855 B), this build is larger by 509,128 B and 509,248 B respectively. This comparison spans source changes and is not an isolated font-only delta. Current linker maps attribute 504,564 B of the increase to now-linked variable font resources: Bitter 328,636 B (`0x503bc`) and Lexend Deca 175,928 B (`0x2af38`). Static RAM increased 72 B per profile versus the prior reports. Noto Serif resources remain linked and the existing Arabic/Quran fallback path is unchanged; no Noto data was removed. Partition layouts are unchanged.

## Validation boundaries and next steps

- Firmware-compiled: Pro and Classic at exact source above.
- Host-tested: full Actions CTest 847/847, including shared family/size persistence and migration tests.
- Simulator-tested: Pro firmware QEMU for active Lexend Deca/Bitter at the sizes listed; Classic SDL2 and firmware builds passed. No Classic firmware Reader-QEMU model is available.
- Physical acceptance: not performed. Panel appearance, real PSRAM behavior, device latency, and sleep/USB/SD lifecycle remain deferred to safe internal BIN testing.
- Shared application ownership remains with C3/master. Use the shared chooser and per-book store; S3 only resolves supported stable IDs through the hardware font adapter. Do not enable CSS face activation until PRs #28/#30 are accepted.
- Before replacing any Noto Serif data, measure the resulting matched Pro/Classic link maps and verify Arabic/Quran and multilingual fallback packs are accepted.

Artifact archive and recovery reference: see the 2026-12-08 shared-font-contract entry in [`S3_ARTIFACT_ARCHIVE.md`](../S3_ARTIFACT_ARCHIVE.md).
