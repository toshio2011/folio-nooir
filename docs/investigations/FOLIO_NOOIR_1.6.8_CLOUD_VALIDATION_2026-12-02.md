# Folio Nooir 1.6.8 cloud validation evidence

**Date:** 2026-12-02
**Source:** `45a9f2cb44059e44e075a058a75ed2241d22b3bc`
**Workflow:** [run 46844624822](https://github.com/toshio2011/folio-nooir/actions/runs/46844624822)

## Results

- Host regression job `143338631026`: completed successfully; CTest passed **859/859**. Host artifact `15587372335` (`nooir-1.6.8-host-regression-45a9f2cb44059e44e075a058a75ed2241d22b3bc`).
- Original X4 C3 job `143339976636`: completed successfully with `gh_release_nooir168_dev_x4`. Python `3.12.10`, pioarduino PlatformIO Core `6.1.19`, Espressif32 `55.03.37`, Arduino `3.3.7`, ESP-IDF `5.5.2`, C3 compiler `riscv32-esp-elf 14.2.0+20251107`, SCons `4.8.1`.
- Firmware artifact `15587382938`, 45,991,886 bytes, GitHub-reported archive SHA-256 `ec7c472bd81a2c6b32468fc098acd9a3c0f981623dd2eec717d96acc37dd60e1`. The original firmware ZIP and its BIN/ELF members have not yet been independently rehashed from recovered bytes in this Cloud continuation.
- Build manifest/log report `firmware.bin`: 6,082,816 bytes; SHA-256 `461a93cb183bf25f290c5b8c71bc6c66796fa56d500ace2a99a9b9e56ce29b3a`.
- Build manifest/log report `firmware.elf`: 94,153,328 bytes; SHA-256 `97b8dc90a874c6e20dbff98e58cc17848fc19983886f8dc8739b3c597cb59cc0`.
- The final linker summary in `cloud-firmware.log` is 6,068,661 / 6,553,600 app bytes (92.6%) and 69,252 / 327,680 static RAM bytes (21.1%).

## Reporting correction

The uploaded `cloud-firmware-manifest.txt` used `grep -m1` and selected an earlier 12.4% RAM line and a first `Flash:` string-table line. The original final C3 build log contains the correct linker values above. The continuation workflow selector now strips ANSI formatting and retains the last RAM and linker Flash lines, failing if either is absent. This report-only correction does not overwrite or rebuild the successful candidate. The BIN/ELF hashes remain the build-log's SHA-256 reports until independently compared against the artifact members.

## Evidence boundary

This is clean host regression and a successful ESP32-C3 firmware compile. It is not actual firmware emulation or physical-device validation. No device was flashed. The Actions artifact retention ends 2027-03-02. Local BIN/ELF pairs, logs, SDK caches, simulator cards/books, and reference images were not accessed or changed.
