# Folio Nooir 1.6.8 cloud validation evidence

**Date:** 2026-12-02
**Source:** `45a9f2cb44059e44e075a058a75ed2241d22b3bc`
**Workflow:** [run 46844624822](https://github.com/toshio2011/folio-nooir/actions/runs/46844624822)

## Results

- Host regression job `143338631026`: completed successfully; CTest passed **859/859**. Host artifact `15587372335` (`nooir-1.6.8-host-regression-45a9f2cb44059e44e075a058a75ed2241d22b3bc`).
- Original X4 C3 job `143339976636`: completed successfully with `gh_release_nooir168_dev_x4`. Python `3.12.10`, pioarduino PlatformIO Core `6.1.19`, Espressif32 `55.03.37`, Arduino `3.3.7`, ESP-IDF `5.5.2`, C3 compiler `riscv32-esp-elf 14.2.0+20251107`, SCons `4.8.1`.
- Firmware artifact `15587382938`, 45,991,886 bytes, GitHub-reported archive SHA-256 `ec7c472bd81a2c6b32468fc098acd9a3c0f981623dd2eec717d96acc37dd60e1`. At the time this 2026-12-02 record was prepared, the ZIP members had not been independently rehashed; the no-rebuild recovery and verification are recorded in the 2026-12-03 addendum below.
- Build manifest/log report `firmware.bin`: 6,082,816 bytes; SHA-256 `461a93cb183bf25f290c5b8c71bc6c66796fa56d500ace2a99a9b9e56ce29b3a`.
- Build manifest/log report `firmware.elf`: 94,153,328 bytes; SHA-256 `97b8dc90a874c6e20dbff98e58cc17848fc19983886f8dc8739b3c597cb59cc0`.
- The final linker summary in `cloud-firmware.log` is 6,068,661 / 6,553,600 app bytes (92.6%) and 69,252 / 327,680 static RAM bytes (21.1%).

## Reporting correction

The uploaded `cloud-firmware-manifest.txt` used `grep -m1` and selected an earlier 12.4% RAM line and a first `Flash:` string-table line. The original final C3 build log contains the correct linker values above. The continuation workflow selector now strips ANSI formatting and retains the last RAM and linker Flash lines, failing if either is absent. This report-only correction does not overwrite or rebuild the successful candidate. At the time this 2026-12-02 record was prepared, the BIN/ELF hashes were only build-log reports. The 2026-12-03 recovery addendum records independent member verification.

## Evidence boundary

This 2026-12-02 source run itself established clean host regression and successful ESP32-C3 firmware compilation, not QEMU or physical-device validation. No device was flashed. The Actions artifact retention ends 2027-03-02. The 2026-12-03 addendum records later QEMU and simulator evidence separately.


## Continuation addendum (2026-12-03)

### Original candidate recovery

Recovery workflow [run 47067404103](https://github.com/toshio2011/folio-nooir/actions/runs/47067404103) processed run 46844624822's retained artifact without rebuilding the source candidate. Metadata artifact `15698854439` has outer ZIP SHA-256 `ba0932d671d9c848d24ecebb313f2c064c57685d4cc2fd9335e22ef211e2312f`. It contains the original build log, manifest, corrected memory report, and BIN. The ELF was reassembled from six bounded recovery artifacts and checked against its manifest.

- BIN: 6,082,816 bytes; SHA-256 `461a93cb183bf25f290c5b8c71bc6c66796fa56d500ace2a99a9b9e56ce29b3a`.
- ELF: 94,153,328 bytes; SHA-256 `97b8dc90a874c6e20dbff98e58cc17848fc19983886f8dc8739b3c597cb59cc0`.
- Original final build log: 700,344 bytes; SHA-256 `d3f6223e9986df67f80820dc7bd85440bb643b9cf8d85e8550fd54b596063d0f`.
- Correct final memory values from the final linker rows: flash 6,068,661 / 6,553,600 bytes (92.6%); static RAM 69,252 / 327,680 bytes (21.1%).

Recovery verified BIN/ELF payloads against the recovery manifest; the original 45 MB Actions ZIP itself was not directly downloaded. This candidate remains in Actions retention until private archive LFS recovery succeeds.

### C3 host, firmware, and QEMU validation

[Run 47061502034](https://github.com/toshio2011/folio-nooir/actions/runs/47061502034) tested source `66319727c7c215d737c169fe68b790d23cda20ad`: host regression **866/866**, Original X4 C3 firmware compile passed, and C3 QEMU boot reached `Hardware detect: X4`. The firmware artifact `15698276492` ZIP SHA-256 is `d38882505020e5ea1601da573b7d0ef2dc3112456c5c654f7c29931fd2e15dae`. Its BIN is 6,080,272 bytes, SHA-256 `ab2645cb609c512a96e5e523ff7bdab9938c6fc8b5c89e26002c56596c8421df`; ELF is 93,995,204 bytes, SHA-256 `804c31c84d9fe342bdf249d41ce7ddcadbff505b5610d673a6d2a23d686d7ae7`. Final flash use is 6,066,115 / 6,553,600 bytes (92.6%) and static RAM is 69,244 / 327,680 bytes (21.1%).

QEMU input artifact `15698331478` SHA-256 `b35dc7ea7998f3c84e09e7be83f109f2981de03a1f618812868bee2da047dac2`; QEMU report artifact `15699260844` SHA-256 `f0949039652f089d2acf522d3c2c9d9b28ca5f7c1fc462fa5e2744b0496274b1`. QEMU validates boot through hardware discovery only, not display, peripherals, BLE, Wi-Fi, or physical-device behavior.

### Native SDL2 simulator

[Run 47066853137](https://github.com/toshio2011/folio-nooir/actions/runs/47066853137) passed both host simulator profiles at source `5bd38ccc8dfe6572f2595c4003e49e8efc4b808d`. Artifact `15701331210` (1,237,893 bytes) SHA-256 `b4d54e7afa458f1febc69a0e2abfbbebdec671780a91252ac779d6024dcaf575` contains synthetic EPUB, TXT, CBZ, XTC, and XTCH fixtures plus screenshots, logs, assertions, and reports.

| Profile | Assertions | Screenshots | Navigation events | Screen-change comparisons | Startup | Sampled RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| X3 | 71 | 59 | 64 | 41 | 531 ms | 130,588 KiB |
| Original X4 | 68 | 57 | 62 | 39 | 1,599 ms | 136,460 KiB |

Coverage included Home, Library, Reader, Settings, all five formats, page turns/back navigation, font size, Dark Mode, separate top/bottom status bars, Bookish, and X3 tilt events. Screen comparisons check changes within a run; they are not stable cross-run golden baselines. Host RSS is not C3 heap evidence. Neither simulator nor QEMU result is physical-device validation.
