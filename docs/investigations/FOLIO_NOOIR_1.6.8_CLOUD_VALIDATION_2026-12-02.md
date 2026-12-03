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

## 2026-12-03 integrated Reader settings milestone

- Source commit: `cb3a9d359a28e0a9a227e105de6e5dac5e9bd7ce` (EPUB/TXT reader setting coalescer).
- Host regression Actions `47075546583`: **869/869 passed**. Three added timer tests cover quiet-period rescheduling, consuming a pending save once, and uint32 millisecond wraparound.
- Original X4 C3 compile and QEMU boot smoke passed in the same run. QEMU reached the app's X4 hardware-discovery marker; this is not display/Reader UI or physical validation.
- Final PlatformIO values for the dev X4 profile: flash `6,066,633 / 6,553,600` (92.6%); static RAM `69,244 / 327,680` (21.1%). Firmware BIN: `6,080,784` bytes, SHA-256 `9ba080cbee1c32ba6c25170eda57d93e1017ed08945c8ef585de28a037c8a493`. ELF: `94,008,032` bytes, SHA-256 `35740dbec3e8f41e6484a7eb51f430cbb9768362b3f2153d677b021c91b60bfe`. Dev-only artifact `15704812866`, ZIP digest `a21c32032b8d0c6c5cf4d4f0f38c91aa1fb827251086399a71f13f975fab607a`.
- SDL2 Actions `47075545797` on the same source passed both X3/Original X4 native simulator builds and headless smoke; artifact `15703034568`, ZIP digest `06537b46d2b8cd6c5cf4d4f0f38c91aa1fb827251086399a71f13f975fab607a`. Existing detailed five-format screenshot/assertion counts are from run `47066853137`, not this newer artifact.
- The change adds fixed-size EPUB/TXT relayout coalescing at 180 ms and save coalescing at 300 ms, defers selected SD font loading until relayout, and flushes pending work at relevant close/child/activity transitions. Actual page-anchor screenshots, target page-turn latency, and physical refresh remain acceptance work.


## 2026-12-03 status-bar option and simulator evidence milestone

- Shared-app source commit: `17bc01b2855987d81bf96f304e2faef5424afd50`. The settings activity now normalizes persisted status-bar style, progress thickness, and title option values before using them as UI indices. The focused status-bar edge tests cover valid options and out-of-range fallbacks.
- Cloud validation run [47084609396](https://github.com/toshio2011/folio-nooir/actions/runs/47084609396): host regression **871/871**, Original X4 C3 production compile, and actual firmware QEMU boot to the X4 hardware-discovery marker all passed.
- The corrected production manifest selected the final linker summary: flash `6,066,641 / 6,553,600` bytes (92.6%); static RAM `69,244 / 327,680` bytes (21.1%). Firmware BIN: `6,080,800` bytes, SHA-256 `85a7f576a4cf78b5eca6fcd4a5b487498a9677ab4235cd7c6b39fa38d6b67dae`. ELF: `94,008,596` bytes, SHA-256 `8fcd803b5a3a330a2112d399702b0a79f6af27772e4a932d9408aa7052be58df`. Actions artifact `15708444852` is 45,938,868 bytes; GitHub reports ZIP SHA-256 `5f77581e170c852f613ce46f44405c2a42a4d3767403d3f64e6d0ae5eccd0060`. The BIN/ELF hashes are recorded by the build manifest and final job log. The production ZIP exceeded this task's 32 MiB direct-transfer limit, so its members were not re-extracted here; it remains in Actions retention.
- QEMU input artifact `15710055275` is 8,318,387 bytes, ZIP SHA-256 `14b446d85eefc5128754715defd785204aea5f0667770f7a60b0e05787c32809`. Downloaded input verification matched the 16 MiB merged flash image to `204f7499910d61b880696005609c8d623649b9a9d4689e60072fe9289d1694ec`. QEMU boot report artifact `15708059430` is 3,418 bytes, ZIP SHA-256 `599114f938fdf5623466ff02150d7fd84b06f0fc3ce43ce3eb8e5ed48b4d8520`; it records QEMU exit code 0, marker reached, and 1.010 seconds elapsed. Timer-group watchdogs were disabled for the boot-only diagnostic. This does not test watchdog behavior, e-ink UI/display, wireless features, or a physical device.

### QEMU report hash interpretation and continuation

The downloaded boot report records `flash_sha256=e3d223...`, while the input artifact manifest records the pre-boot merged-image hash `204f749...`. Inspection of `scripts/cloud/run_c3_qemu_boot.py` showed that the old runner passed the source image directly as QEMU's writable flash drive and hashed that file after QEMU stopped. Therefore the report's hash describes the post-boot image, not the archived pre-boot input; the input artifact's manifest/hash verification remains correct. The continuation runner now copies the input to a unique temporary drive and records separate `input_flash_sha256` and `post_boot_flash_sha256` values. A host fake-QEMU smoke confirms the original input remains byte-identical. This change has not yet been validated by GitHub Actions.

The C3 archival workflow/script were also parameterized locally for exact source/tooling commits and the retained firmware, host, QEMU-input, QEMU-boot and separate SDL2 run artifacts. The downloaded QEMU and simulator artifacts passed outer GitHub ZIP hashes and embedded QEMU/screenshot checksum validation. The Cloud environment currently reports no archive secret binding; its Git HTTPS probe stops at the unavailable proxy, so no Git/LFS write or private archive commit is verified.
- Simulator packaging fix: commit `89d9ecb51a6153ac459c35161467117b1646dd27` changed screenshot checksum lists to portable relative paths and verifies them before upload. Follow-up simulator run [47086844035](https://github.com/toshio2011/folio-nooir/actions/runs/47086844035) passed both X3/X4 profiles, all five synthetic formats, and the screenshot verification. Artifact `15710196317` is 1,286,510 bytes, ZIP SHA-256 `a2ea474d8a4224b7105e7c845b863ddd5729e23b276c61e2f7fbb2ec9337314b`; its checksum matches GitHub and each downloaded profile screenshot list passed `sha256sum --check`.
- X3 report: 71 assertions, 59 screenshots, 64 navigation events, startup 545 ms, peak host RSS 129,192 KiB. Original X4 report: 68 assertions, 57 screenshots, 62 navigation events, startup 1,846 ms, peak host RSS 136,572 KiB. Coverage includes Home, Library, Reader, settings, EPUB/TXT/CBZ/XTC/XTCH, page-back restoration, font size, Dark Mode, independent top/bottom bars, Bookish, and X3 tilt. These are native SDL2 host metrics; no C3 RAM, physical refresh, cross-run golden-image, or physical-device result is implied.
