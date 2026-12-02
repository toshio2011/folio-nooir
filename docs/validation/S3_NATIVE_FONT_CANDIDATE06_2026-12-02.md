# Candidate-06 — Pro native TTF and glyph-cache evidence

Date: 2026-12-02. Scope: experimental S3 source only. No physical device was flashed.

## Build identity

- Profile: nooir167_x4pro_ble_exp; device identity X4PRO; target ESP32-S3; board esp32-s3-devkitc1-n16r8.
- Firmware identity: Folio Nooir 1.6.7 BLE-enabled experimental app-only image.
- Flash: 16 MiB DIO at 80 MHz; PSRAM: 8 MiB OPI; partition-table SHA-256 98e02c50532c388d85cc3b7c96d004142dc713b23368d293c881ecdcb419e44e; application slot 6,553,600 bytes.
- BIN: 6,145,936 bytes; SHA-256 22e69b1230a8cffcf00c3f44e2ff3943ba07d3de0b76d22ca6b172c9630227f3.
- Matching ELF: 102,923,492 bytes; SHA-256 73e1130444217ec63939e72b71bdfc98b0503fef053526010649ac573a6dba1e.
- Build: SUCCESS in 116.36 seconds. Static report: RAM 99,164/327,680 (30.3%); app flash 6,145,402/6,553,600 (93.8%); DIRAM 184,426/341,760 (53.96%); IRAM 16,384/16,384 (100%). IRAM remains fully allocated.
- Build log SHA-256: 1ff2215afbe1ad976a2dc560cb32c8c423dc34c5ba9e64f23b9c4ea46e368600.
- Build sidecar: candidate06-pro-build.manifest.json; SHA-256 87e9dca7ab48ca54feb66aa6a488846055fd8cae6cc264da7ea896ac9d5839eb. It records source commit a813188726288d2efb28e78e099cd5c49eae55aa, dirty source state, source-delta manifest SHA-256 d6340f27a7ce52882404dbb2364c50c9d8687bace54ba2e66f1f173232a5fcc1, and flash_performed=false / is_for_flashing=false.
- Local BIN and ELF paths: D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\milestones\s3-font-psram-20261202\candidate-06\.

## Pro firmware-in-QEMU Reader run

- eink-qemu 0.9.2; machine x4pro,panel=uc8279-68; matching candidate-06 build bootloader, partitions.bin, and application composed into a 16 MiB virtual flash; 50,000 ms virtual Power hold.
- Emulator-only full-flash image SHA-256 e57b1c2d3c8c7caec0cf472c4265683191f176755cd8512e5a5052d21d8330ff. It is explicitly named NOT-FOR-PHYSICAL-FLASHING and must never be used on hardware.
- Existing licensed DejaVu Sans TTF fixture and multipage EPUB were placed on a disposable virtual SD. The run passed 18/18 scripted steps: X4 Pro profile detection, SD mount, font-family discovery and load, first Reader page, next-page navigation, and exit to RecentBooks. No panic occurred.
- Page render 1: 2,247 ms total; BW render 87 ms; display/refresh 1,494 ms; grayscale work 605 ms; restore 57 ms.
- Page render 2: 1,447 ms total; BW render 89 ms; display/refresh 676 ms; grayscale work 620 ms; restore 59 ms.
- Two-render median: 1,847 ms. These are emulator measurements; they do not represent physical device latency. The panel refresh dominates measured page time.
- Cache: 65,536 bytes in PSRAM, 64 slots; 55 occupied; 13,698 hits; 55 misses/inserts; zero evictions.
- Reader render task stack high-water: 7,624 bytes remaining from the 16 KiB S3 Reader stack.
- QEMU heap snapshot: PSRAM free 7,297,436 bytes, largest PSRAM block 7,295,796 bytes, minimum free 7,249,028 bytes; DRAM free 181,160 bytes, largest DRAM block 145,184 bytes. These are emulator-reported heap regions and are not physical PSRAM qualification.

The harness passed, while the serial stream retained environment/test-fixture messages: the QEMU board has no IMU, the minimal settings fixture hit a format-migration/save failure, and the sample EPUB emitted a missing-TOC warning. These should not be hidden; the run did not test reopen-at-progress or persistence after a restart.

The screenshot below is a Pro QEMU capture. Its title text comes from a shared synthetic EPUB fixture and says “Classic simulator reading check”; that title does not describe the emulator used for this run.

![Candidate-06 Pro QEMU native-font Reader page](S3-native-font-candidate06-first-page.png)

## Published evidence files and local originals

This folder includes the matching application sidecar, the first-page screenshot, the QEMU script, and a sanitized copy of the serial log. The serial copy replaces the local D:\fatiha\side prefix with $NOOIR_D_ROOT; the full original remains in the D: run folder.

- Original Pro build log: D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\logs\native-font-20261202\x4pro-ble-native-glyphcache-build-01.log; SHA-256 1ff2215afbe1ad976a2dc560cb32c8c423dc34c5ba9e64f23b9c4ea46e368600.
- Original host cache test log: D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\logs\native-font-20261202\font-glyph-cache-host-02.log; 7/7 passed; SHA-256 a1d310bca4184576937b5b8199954de42d4990cf0baec43611b1fb6cbb666c8f.
- Original QEMU serial log: D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\milestones\s3-font-psram-20261202\candidate-06\qemu-only\pro-native-font-reader-glyphcache-run01\log.txt; SHA-256 f9b148f26fa1e766c6c21c0cc774ebb01a64cee423eafc9bed66595eb44b1c57.
- Original QEMU report: D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\milestones\s3-font-psram-20261202\candidate-06\qemu-only\pro-native-font-reader-glyphcache-run01\report.html; SHA-256 5787c7e804bceeefb6d94608fccb700399b0ec835bf654d8d1d18343d71e0db.
- The Classic candidate-06 build stopped at a temporary assembly write with “No space left on device” before producing a firmware pair. Its local failed-build log SHA-256 is 1374520749c2b5c8dd1a4514c38fb484ce1f4b9930c10ee029d9d45b57a094d5. D: later recovered about 5.42 GB; no local rebuild followed.

## Next validation

Use Codex Cloud to build Pro and Classic from the exact committed source and SDK pins. Keep the previous Pro candidate unchanged. Verify the Classic profile, BIN/ELF hashes, flash/partition identity and safeguards. Avoid repeating the successful Pro QEMU run unless source changes affect it. Continue OTF, embedded EPUB fonts, UI fallback, memory/performance coverage, and hardware-only requirements as separate unverified items.