# S3 Pro native-font validation on chooser-forward-port — 2026-12-05

## Scope and exact source

Firmware source is `433440dcb361b14f43d4cbab79e7b7fef1e68751`, validated in Actions run `47479830906`. The app-only Pro BIN/ELF/MAP hashes are `edbda3fb771f2ba3b03d6926ae0d0e14fca529dfb060230b44dfda81fb680e47`, `28498de840e162525383b69a6b073b42d4c1274dd087d881edbace86aff5c5f5`, and `e954c55485ef6c5a957db5ae0320a766008e33f1818aab190aa5292e8737cf1f`. The base and S3 SDK gitlinks are `958720659ea289ae325e83db20049d0ea844800d` and `4d01f71ec5f322987cad4a309684ae2f6f6dc047`; the build used Python 3.12.14, pioarduino 6.2.0.post1, and semantic-version 2.10.0.

QEMU used the exact-source app BIN/ELF/MAP with bootloader and partition images from the prior complete `3faf4da1` package. SDK gitlinks match, and `platformio.ini`, `partitions.csv`, and `platformio_build.py` did not change from `3faf4da1` through `433440dc`. The hashes and provenance are recorded in the private bundle.

## Results

- **OpenDyslexic static CFF rendering:** the current `433440dc` page screenshot is pixel-identical to the accepted post-fix `4eae0d35` image (SHA-256 `30b9f5c109e616d2791c5d4c2d2c573eec243b3a21c39c547fc6e5f42ac333a4`). The original pre-fix screenshot differs at 43,427 of 384,000 pixels. Current firmware logs report zero out-of-range draw records both on initial render and cold restart, versus 1,336 in the preserved pre-fix run. The per-book CFF family was loaded and its staged file was removed on each Reader exit.
- **Bounded cache saturation:** one Pro QEMU guest opened one EPUB, rendered seven pages and turned six pages. The 64 KiB cache reached 64/64 slots and recorded 10,526 hits, 2,390 misses/inserts, and 2,326 evictions. Median page render was 2,431 ms. At Reader exit, internal free heap recovered to 195,796 B with a 146,672 B largest block; minimum internal free heap was 147,640 B. Reported PSRAM free ranged 7,255,264–7,669,516 B and largest block 7,246,716–7,429,292 B.
- **Mixed Arabic/Latin fallback:** an external OpenDyslexic CFF was used for a generated Arabic glyph survey. FontTools confirms the font lacks the probed Arabic letters U+0627, U+0633, and U+0645, while the Pro firmware screenshot shows Arabic glyphs rendered through the existing Arabic fallback binding. This was one first-page fallback check, not cache saturation or broad script qualification.
- **Malformed embedded CFF:** a 508-byte `OTTO`-signature resource reached native inspection and was rejected by FreeType. The Reader displayed a text page with the built-in fallback, the staged resource was removed, and the scenario passed again after a cold restart. The same selected family ID was seeded through the shared per-book record for each boot.
- **Classic boundary:** Actions run `47479830906` passed the Classic firmware compile, 826/826 host CTest cases, and Classic SDL2 native UI font/fallback plus static OTF/CFF coverage. Full Reader rendering on Classic firmware QEMU is not available; the generic X4 Pro QEMU probe establishes boot compatibility only.

## Evidence and recovery

Sanitized QEMU logs, screenshots, input steps, provenance, and 19 inner checksums are archived in the private LFS bundle `folio-nooir/s3/validation/2026-12-05-pro-native-fonts-433440dc/evidence.zip` (104,521 bytes; SHA-256 `8bfcf75ea0723dec8f75c5c63f8477124a807bdc6359981509c7993f3c8d2772`). Archive commit `f06845a` was freshly cloned; the outer checksum, ZIP integrity and all inner checksums passed. The exact-source BIN/ELF/MAP and Actions evidence remain in `folio-nooir/s3/validation/2026-12-05-actions-47479830906/evidence.zip`, recovered at archive commit `acba8e1`.

## Limits and next validation

These are Pro firmware-QEMU observations, not physical PSRAM, display, SD, USB, sleep/wake, BLE, Wi-Fi or power acceptance. Cache stress is a seven-page single-reader session; it does not repeat the older 33-entry long-session workload. Arabic coverage is narrow. C3 owns the chooser UI and application settings; no runtime weight/style chooser selection was exercised here. Classic firmware-level native-font rendering remains open. No firmware was written, no partition changed, and no physical device was tested.

Next, coordinate the exact current-source and archive references through integration PR #4, continue additional deterministic script/fallback and Reader lifecycle coverage, and consume C3 chooser wiring once reviewed. Keep the renderer/source/cache adapters reusable for Picco; do not add another preference model or chooser UI.

## Mixed-script and cache follow-up

A reusable script-set runner (`scripts/run_s3_pro_qemu_multiscript_font_probe.py`) was run against the same exact `433440dc` BIN/ELF. The generated Greek and Cyrillic EPUBs each reached 64/64 glyph-cache slots and recorded 760 and 954 evictions. On the tested first page, Greek logged 12 missing-glyph events for U+037B, U+037C, U+037D and U+037F; Cyrillic logged none for the common first-page subset. The mixed fixture interleaved Latin, Greek, Cyrillic and Arabic; it occupied 41 cache slots with no eviction and logged 15 events across the four Greek codepoints and Cyrillic U+0460. Tested Arabic letters used the existing Arabic fallback. One page is not broad language qualification.

All three Reader exits reported 195,776 B free internal heap and 139,252 B largest block. Minimum-free samples were 148,076 B (Greek), 147,676 B (Cyrillic) and 164,748 B (mixed). The QEMU PSRAM free range was 7,255,736–7,669,516 B; this is emulator telemetry only. The result identifies missing generic non-Arabic fallback coverage; no firmware behavior was changed to accommodate the fixture.

The current S3 publisher-font adapter still asks the catalog for weight 400 / normal style. Runtime mapping of EPUB requested weight/style to a selected face remains unimplemented pending the shared master/C3 chooser and catalog callback contract. Family identity and per-book storage remain C3-owned. Requirements and exact evidence references are submitted in master integration PR #5.

The supplemental sanitized evidence is private LFS payload `folio-nooir/s3/validation/2026-12-05-pro-font-multiscript-433440dc/evidence.zip`, SHA-256 `ea5288196f4852449296028f0b2bf67ac336c4c944794d93942b46fc7e3816c9`. It includes the deterministic EPUB fixtures, three logs/screenshots/cache+heap snapshots and the runner/generator sources; it excludes sparse SD images. Fresh depth-one clone at archive commit `16e56144ae745e746f9011430d6bba1f00dc401b` retrieved the LFS object, verified the outer SHA, passed ZIP integrity, and matched all 45 inner hashes; recovery record is `118eafc`.
