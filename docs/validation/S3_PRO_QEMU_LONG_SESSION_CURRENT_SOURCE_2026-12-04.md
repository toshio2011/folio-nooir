# Pro current-source native-font long-session QEMU validation — 2026-12-04

## Provenance

- Firmware checkout: `bf3f8f6d38c9118e0240c57d8668693606cbda15` (code baseline `4f40fb0193ed28bf2a5072ae0431168207ad90ad`).
- Profile: `nooir167_x4pro_ble_exp`; BIN SHA-256 `0f4b1d170f0bfda6467e0468b9e4cccfe6f567948a590dfd77c7ebb0f08906ec`; matching ELF SHA-256 `9acd1c3cc3822a889b894c4003ab2a3946a0da11b1d7b9482b7be3e70348fea0`.
- Runner: [`run_s3_pro_qemu_native_font_long_session.py`](../../scripts/run_s3_pro_qemu_native_font_long_session.py), source commit `12d6ddd69a189fad5f3504020d621a465218f5a1`. It now accepts an explicitly pinned source commit and expected BIN SHA-256 while preserving the old defaults. The test used that committed runner content with the current-source BIN hash.
- The run report records the prior checkout `baba717e7f4c277ebb9d5f94066b541f60529c96`; the runner was uncommitted at invocation but its SHA-256 is preserved in the report and the identical file content was committed at `12d6ddd` immediately afterward.
- Emulator: eink-qemu 0.9.2, `x4pro`, panel `uc8279-68`; one guest process and disposable SD image. The run did not cold restart the guest.

## Result

The session completed 33 Reader entries and 33 activity destructions, with 34 page turns and one UI font-size reflow. It alternated two EPUB fixtures (`001-archive.epub` and `002-typography.epub`) and persisted both in the recent-books list. The guest reported no crash or abort.

The native CFF glyph cache retained a fixed 65,536-byte arena with 64 slots. Maximum occupancy was 53 slots; no eviction occurred. Cache teardown reported bounded entries across all Reader lifecycles.

## Memory and rendering observations

| Metric | First sample | Last sample | Observed range |
|---|---:|---:|---:|
| Internal free heap at Reader exit | 198,276 B | 197,696 B | 197,696–198,276 B (580 B total spread) |
| Largest internal block at Reader exit | 147,444 B | 147,444 B | 147,444 B |
| Minimum internal free heap | 168,656 B | 168,288 B | 168,288–168,656 B |
| PSRAM free snapshots | 7,253,420 B | 7,320,552 B | 7,253,312–7,669,516 B |
| PSRAM largest-block snapshots | — | — | 7,241,592–7,435,500 B |
| PSRAM free-block count | 18 | 11 | 4–18 |
| Total page-render samples | — | — | 68; 1,434 ms min, 2,345 ms median, 5,439 ms max |

These emulator snapshots show no progressive loss in internal heap across the measured Reader exits. PSRAM snapshots fluctuate with allocation/reclamation and are not evidence of physical PSRAM fragmentation behavior. The guest-reported PSRAM minimum-free value remained 7,189,228 B in these snapshots. Timing includes the emulated display and is not a physical page-turn latency claim.

## Durable evidence

The private artifact archive stores a sanitized 3,353,718-byte bundle at `folio-nooir/s3/validation/2026-12-04-pro-native-font-current-source-long-session/evidence.zip`; outer SHA-256/LFS OID `562813f53f80ad9e828e2b9e81d3890bf7ad8f3fa94320ae969f421b69c91f01`. It contains the run report, runner, guest logs, heap snapshots, screenshots and 383 embedded SHA-256 entries. The disposable SD image is excluded. The exact BIN/ELF and linker maps remain in the current-source checkpoint bundle.

Validation is Pro firmware QEMU only. It covers one CFF family and two EPUB books; it does not cover publisher-embedded EPUB fonts, other document formats in the same process, cache saturation/eviction, cold restart, physical PSRAM, or BLE/USB/Wi-Fi/SDMMC coexistence. A separate accepted cache-saturation milestone remains the evidence for eviction behavior. No physical firmware write occurred.

Reproduce with the matching current firmware build directory and QEMU 0.9.2:

```sh
python scripts/run_s3_pro_qemu_native_font_long_session.py \
  --build-dir .pio/build/nooir167_x4pro_ble_exp \
  --cycles 16 \
  --firmware-source-commit bf3f8f6d38c9118e0240c57d8668693606cbda15 \
  --expected-bin-sha256 0f4b1d170f0bfda6467e0468b9e4cccfe6f567948a590dfd77c7ebb0f08906ec
```
