# Pro native-font repeated Reader and heap fragmentation probe — 2026-12-05

## Exact source and workload

- Firmware source: `433440dcb361b14f43d4cbab79e7b7fef1e68751`; Actions run `47479830906`.
- Pro BIN SHA-256: `edbda3fb771f2ba3b03d6926ae0d0e14fca529dfb060230b44dfda81fb680e47`.
- Pro ELF SHA-256: `28498de840e162525383b69a6b073b42d4c1274dd087d881edbace86aff5c5f5`.
- One Pro firmware-QEMU guest opened/exited Reader 11 times, turned 12 pages, changed UI font size with reflow, and alternated two EPUB paths persisted in Recent Books. The exact pair was checked before QEMU; no firmware was rebuilt or written.
- The 64 KiB CFF glyph cache used 22–53 of 64 slots per teardown and reported zero evictions. There were 24 page-render timing samples, 1,434–5,447 ms, median 2,363 ms. The spread includes initial open/reflow and different books; it is not a controlled throughput comparison.

## Heap and PSRAM recovery

| Measure | Result |
| --- | ---: |
| Internal free heap at first Reader exit | 195,736 B |
| Internal free heap for the next ten exits | 195,160–195,164 B (4 B spread) |
| Largest internal free block at all 11 exits | 139,252 B |
| Minimum-free watermark after third exit onward | 165,604 B (plateau) |
| PSRAM free at Reader exit | 7,669,516 B at each exit |
| PSRAM largest block across Reader exits | 7,241,592–7,433,892 B; no declining sequence |

After the first warm-up Reader teardown, repeated equivalent exits showed no progressive internal heap or largest-block loss. QEMU's PSRAM allocator showed a varying largest block but no monotonic decline. This is evidence against a leak/fragmentation trend in this test only; it does not qualify physical PSRAM or peripheral coexistence.

## Preservation and limitations

Private LFS payload: `folio-nooir/s3/validation/2026-12-05-pro-font-fragmentation-433440dc/evidence.zip`, 1,387,938 bytes, SHA-256 `7167efa4958596b876f3aa9411dfed350d6c14300b0ab5eab9e46de81fcca304`. It contains sanitized logs, screenshots/frames, heap snapshots, input steps, runner/generator and deterministic EPUBs. It excludes the reproducible SD image and font bytes. Fresh depth-one clone at archive commit `4dcc52a113919abb6b4bd7a0a20f6c8c7c92f204` retrieved the LFS object and verified the sidecar checksum, ZIP integrity and all 167 embedded hashes; index recovery record `ec95e62`.

This workload does not test publisher-embedded fonts, cache saturation, malformed-font fallback, USB/SD ownership, sleep/wake, BLE/Wi-Fi coexistence or physical hardware. Classic continues at firmware compile, host CTest and SDL2 validation; the current QEMU CLI does not offer an X4 Classic machine.
