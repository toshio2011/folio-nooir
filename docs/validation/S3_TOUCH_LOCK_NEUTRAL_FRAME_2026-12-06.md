# S3 Reader touch lock neutral-frame correction — 2026-12-06

**Source:** `be2357a03fdd579af8dda2cdc37ea726fb1949d9`  
**Branch:** `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`

## Change

`MappedInputManager` now keeps the Reader touch transition gate closed while a contact remains held after lock or unlock changes. The SDK clears press/release edge events each frame, so edge-only gating could otherwise reclassify a still-held contact as a new tap or drag. The adapter samples the existing held-contact query; no SDK, shared gesture policy, or production gesture thresholds changed.

## Validation

- Host CTest: 7 touch gesture/transition cases passed.
- Host CTest: 4 tilt sensor orientation, cooldown, Reader-only wake, and sleep cases passed.
- Host CTest: 6 cache/resource cases passed, including PSRAM and no-PSRAM behavior, SD image persistence, external language boot integration, read-only flash, and hyphenation package validation.
- Firmware compilation succeeded independently for `nooir167_x4pro_ble_exp` and `nooir167_x4classic_ble_exp` using Python 3.12, PlatformIO Core `6.2.0.post1`, pinned pioarduino platform `55.03.37`, framework `3.3.7`, Xtensa toolchain `14.2.0+20251107`, esptool `5.1.2`; TLS verification used the system CA bundle.
- Pro image: 5,687,330 / 6,553,600 B app partition (86.8%); static RAM 101,484 / 327,680 B (31.0%); DIRAM 186,746 / 341,760 B (54.64%); dedicated IRAM 16,384 / 16,384 B (100%).
- Classic image: 5,684,191 / 6,553,600 B app partition (86.7%); static RAM 101,324 / 327,680 B (30.9%); DIRAM 186,111 / 341,760 B (54.46%); dedicated IRAM 16,384 / 16,384 B (100%).

No partition, firmware-write, or grayscale waveform behavior changed. The BIN/ELF/MAP, bootloader, and partition-table files remain under the local PlatformIO build outputs while their durable LFS checkpoint is prepared. Physical touch behavior is not validated by these host builds.

## Artifact hashes

| Artifact | SHA-256 |
|---|---|
| Pro firmware.bin | `870a05cb781482e8f62e0a7bc10cdff12a77d38c8f501c270c0bf6b3e828780f` |
| Pro firmware.elf | `07d6fd48734fc25b3094294995a6b703dca928d8b34518781e67d41f643a3cd5` |
| Pro firmware.map | `7280a5edc8d3a15f8a19e3400c26cc69c1670f318252268e2f99091c690c968f` |
| Classic firmware.bin | `52051eab84bbdcc5146dd8798530bf31358afeae21836f375e4669231a980a1f` |
| Classic firmware.elf | `51ab1923b7710896888854cf248d106fb5d8c147195ea076ebf3e56c04b22dea` |
| Classic firmware.map | `3823bda02ec244c86de850fe49c6789fc644cb12fd664085cd0afec2c01460ea` |
| Shared bootloader.bin | `09c6a477ac9b33721e9ea455fda1e29dc5b2f35c85d0b858b693defcab6f19fb` |
| Shared partitions.bin | `bd0f7954aca2ef7d925ee21aaa1f3dc8822d1d6ce5cbbd26a135e5886bfff6ce` |

