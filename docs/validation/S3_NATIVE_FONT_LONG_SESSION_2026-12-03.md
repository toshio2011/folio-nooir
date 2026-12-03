# Pro native CFF Reader multi-book long-session QEMU — 2026-12-03

## Exact source and method

- Runner commit: `c3bb4b9b61f1f669c28f635d3b065aa63a494f4d`; runner SHA-256 `494324d9e92c420af199e761793fe2b5e8c7bc6c5805efbb297a27bc2e86341a`.
- Firmware source: `2756113f2ebd9e8c05cf33e817655f1883fa338f`, using `nooir167_x4pro_ble_exp_cffroadmap` and `-DFREEINK_FONT_ENABLE_CFF=1`. Preserved Pro BIN SHA-256 `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08`; matching ELF SHA-256 `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445`.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, eink-qemu 0.9.2.
- One X4 Pro / UC8279-68 firmware-QEMU process used a disposable FAT32 SD image and two EPUB paths. It exercised a UI 16→18 pt font change and reflow, three repeated switches between books, page turns, Reader exits/reopens and persistent Recent Books paths. It did not rebuild or write firmware.

## Results

- The guest passed with **7 Reader entries and destructions**, **8 page turns**, both EPUB paths present in persisted `/.crosspoint/recent.json`, and no Guru Meditation or abort. UI reflow changed page pixels; each opened/reopened state was captured.
- Internal heap after Reader destruction ranged **197,744–198,320 B**; the largest internal block stayed **147,444 B**. Session minimum internal free was **168,484 B**. After the first exit, all six later teardown samples repeated the same free/largest values; no monotonic loss was observed in this workload.
- PSRAM free was **7,253,804–7,670,028 B** across captured active and exited states; session minimum was **7,189,724 B**. Free blocks peaked at **17** during active work and returned to four on exit. Largest PSRAM blocks were 7,242,360–7,434,304 B.
- Each Reader lifecycle emitted native-cache teardown telemetry for a **65,536 B / 64-slot** bounded arena. Occupancy ranged **21–53**, with **zero evictions**. Cache release and subsequent allocation are logged separately; this distinguishes intentionally active cache storage from monotonic growth for this test, but does not establish saturation/eviction correctness.
- 16 render samples ranged 1,248–5,183 ms (median 2,171 ms), including cold opens, cached turns, reflow and reopen. Panel refresh time is included; this is not a controlled performance comparison.

## Limits and next validation

This is firmware-QEMU evidence, not physical PSRAM/display qualification. The run uses two EPUB files and one external static OTF/CFF font. It does not validate publisher-embedded EPUB fonts, malformed/missing glyph fallback, native UI fallback, Classic SDL2 CFF, cache saturation/eviction, Dark Mode/Text Darkness, sleep, USB ownership, or BLE/Wi-Fi/Nearby/SDMMC coexistence. Long-run page timing and fragmentation should be compared across varied content and repeated font changes. Preserve `.cpfont` and built-in fallback behavior; shared font settings and menu ownership remain with C3/1.6.8.

Evidence is preserved in the private LFS archive at `folio-nooir/s3/validation/2026-12-03-pro-native-font-multibook/evidence.zip`; source provenance, logs, heap snapshots, screenshots and inner checksums are included. Archive payload commit `073b2f294cd9f0f97221c46af6e8479847abfe49`; fresh-clone recovery/index commit `994de4754530a29b9c00edeebc81b374d6f0bd40`. The 275,914-byte payload has SHA-256/LFS OID `5c501d768c7da87f045410bd774e9773b0f3249ea700a8c85c44b191e3cf9b6b`; fresh clone verified sidecar, ZIP and 54 embedded file hashes.
