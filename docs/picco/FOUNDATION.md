# BOOX Picco hardware foundation

## Source and ownership

The experimental branch starts at published S3 checkpoint [b3abc55c](https://github.com/toshio2011/folio-nooir/commit/b3abc55c796ed64bd7efa778b4e445eb3aa4b869). Its handoff records the earlier S3 review and private evidence. The exact head's applicable CTest check passed when inspected. Its Classic check had no conclusion at that point. The separately published C3 1.6.8 reference was `eb60edac8e2b511074b95535227d0e2e3bb43749`.

Both Nooir gitlinks were fetched and checked out from the published user fork. C3 uses `958720659ea289ae325e83db20049d0ea844800d` and S3 uses `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. The latter already contains a Picco profile. Keep the Nooir SDK pins and existing hash-verified build hooks. Prefer individually reviewed forward ports into the shared S3 SDK after comparing against those pins.

| Reference | Pinned evidence |
| --- | --- |
| CrossPoint initial port | [PR 3947 and merge 261726f6](https://github.com/crosspoint-reader/crosspoint-reader/pull/3947) |
| CrossPoint current source | [1f641315 with SDK ffbb9a24](https://github.com/crosspoint-reader/crosspoint-reader/tree/1f641315ac081adeac52fa1d48cc042af2e5135b) |
| CrossPoint follow-up | App-only uploader strips already-expanded extra flags, dictionary honors side buttons, About recognizes touch, and EPUB image rendering uses full tone. [Upload fix](https://github.com/crosspoint-reader/crosspoint-reader/commit/b6b7a6c1f947ce09ad659cd179da305cce828aa2) |
| FreeInk later reference | [5cc4da3c](https://github.com/Free-Ink/freeink-sdk/tree/5cc4da3c22e5f94eb8735c080112938306694c77). Compare AW32001 fallback, touch wake and peripheral hold sequencing before considering any SDK changes. |
| CrossInk | [d53849e1 with SDK f7fa9b68](https://github.com/uxjulia/CrossInk/tree/d53849e1c620b7d600d9fe02b544fdf1534d4f51). Reference for switch edges, touch navigation and USB-powered standby. |
| SDL2 | [20ded4de with Picco profile and native stubs](https://github.com/crosspoint-reader/crosspoint-simulator/tree/20ded4de6e6573f03b53f60b88e08b4c1059ce4d) |

All four reference repositories carry MIT licenses. Retain applicable notices when adapting code. CrossInk and CrossPoint remain reference implementations. Shared Nooir application features and Metalio investigation stay on the C3 workstream. Route native font, publisher EPUB fonts, PSRAM/internal heap, BLE lifecycle, USB/SD arbitration, renderer, waveform and power proposals through the existing S3 owner. No owner sign-off is recorded for this checkpoint.

## Hardware and compatibility

The strongest available hardware evidence here is FreeInk's retail-firmware-derived profile and the CrossPoint stock table read from a retail unit. Treat unit and batch coverage as open. [Board profile](https://github.com/Free-Ink/freeink-sdk/blob/5cc4da3c22e5f94eb8735c080112938306694c77/libs/hardware/BoardConfig/include/BoardConfig.h#L1806) · [CrossInk hardware notes](https://github.com/uxjulia/CrossInk/blob/d53849e1c620b7d600d9fe02b544fdf1534d4f51/docs/development/picco-hardware.md)

| Capability | Evidence and integration status |
| --- | --- |
| SoC, flash, PSRAM | ESP32-S3, 16 MiB DIO flash, 8 MiB OPI PSRAM. The build uses the shared S3 board/toolchain and PSRAM framebuffer. |
| Stock layout | NVS `0x9000/0xC000`, OTA metadata `0x15000/0x2000`, factory safeboot `0x20000/0xC0000`, app ota_0 `0xE0000/0xE70000`, SPIFFS `0xF50000/0x80000`, coredump `0xFD0000/0x10000`. Offsets and sizes are from [CrossPoint's table](https://github.com/crosspoint-reader/crosspoint-reader/blob/1f641315ac081adeac52fa1d48cc042af2e5135b/partitions_picco.csv). |
| Panel | SSD1677/SSD2677 auto-detection, 800×480 native, portrait via application rotation. 48,000-byte monochrome framebuffer, zero configured insets with physical insets unmeasured. SDK includes full, differential and grayscale paths. Validate panel probe, transitions, ghosting and clipping on each revision. |
| Touch | Parade TMA525C at I²C 0x24, SDA7/SCL8, reset 10, active-low interrupt 11, swapped X/Y and flipped Y in the profile. Validate all corners, rotations and contact limit. |
| Buttons | Power GPIO2 active-low and wake source, side up/down GPIO21/GPIO9, GPIO5 confirm assignment provisional. |
| Switch | GPIO6, pull-up and active-low. CrossInk interprets debounced movement in either direction as an event and discards the initial position on startup/wake. |
| Frontlight | Warm/cool I²C driver at 0x38 on the touch bus. SDK supplies a dual-channel backend. Verify standby recovery and light restore across boot/sleep. |
| Battery/charge | GPIO1 ADC, 2× divider, SGM41562 at 0x03. Later SDK adds AW32001 fallback at 0x49. Validate charge-state and VBUS reporting separately from ADC capacity. |
| SD | Native 4-bit SDMMC, CLK41/CMD42/D0 40/D1 39/D2 44/D3 43. GPIO0 is the shared active-low peripheral rail. Validate mount, MSC unmount/remount and power sequencing. |
| USB | Native S3 MSC and USB serial support upstream. Exercise disconnect, eject and restart while verifying exclusive raw-card ownership. Serial transport and USB descriptors need physical enumeration checks. |
| Wi-Fi/BLE | SoC supports Wi-Fi and BLE. Picco compiles against shared S3 networking, with BLE HID disabled for the baseline pending resource and radio coexistence tests. |
| Standby/wake | SDK rail sequencing and power-button wake are the baseline. CrossInk additionally uses USB-powered light sleep and enters deep sleep after disconnect. Validate GPIO4 latch hold, GPIO0 rail, touch wake init, charger/USB behavior and current with hardware. |
| Installation/recovery | CrossPoint uses external app-only installation. The vendor bootloader, partition table, NVS, OTA data, safeboot, SPIFFS, coredump and all other ranges are protected. Official stock recovery procedure and image availability remain unverified. All Nooir firmware-write paths are disabled. |

## Touch, button, switch and tilt behavior

CrossInk's pinned Picco implementation confirms gyro-based tilt page turning, switch assignments for frontlight/night mode/touch/tilt, and touch-oriented navigation. Its tilt handler wakes the gyro only while tilt is enabled in a Reader, rejects accelerometer-only sensors, maps axes by orientation, ignores the first 300 ms after wake, rearms only near neutral, and applies a 600 ms cooldown. Nooir now keeps the IMU asleep outside enabled Reader sessions and rejects accelerometer-only IMUs. Deterministic mocked tests cover all four orientations, normal/inverted polarity, stabilization, cooldown, one-shot delivery, neutral rearm, and sleep/wake; host CTest passed in run 47251865956.

GPIO6 is debounced in the pinned FreeInk SDK. Picco's persisted **Function Switch Action** setting selects Off, Frontlight, Dark Mode, Touch Reader Controls, or Tilt Page Turn; Frontlight remains the default. The first observed switch position after boot establishes a baseline, and later edges save the selected global setting. Touch Reader Controls disables page-zone turns and the Reader menu gesture; it is narrower than CrossInk's Reader-wide touchscreen lock. Tilt has a separate enable and normal/inverted setting. Reader input merging ORs identical-direction sources, so touch, physical buttons and tilt do not queue multiple same-direction turns in one loop iteration.

CrossInk's Picco notes add a Reader-wide touchscreen lock and two in-book shortcuts: swipe down anywhere for the frontlight panel, and swipe up anywhere for the Reader menu. Nooir currently has tap zones, top-edge downward menu, edge back/Home gestures, and touch paths through Home/library; five-format SDL2 evidence covers button and touch page changes. The broader lock and quick-frontlight panel are open shared-application gaps, reported to the shared application/S3 owner for one common implementation rather than a Picco fork. CrossInk also offers selectable tilt axis and sensitivity presets; route those policy choices through the S3 owner so Classic and Picco share the behavior.

The existing Picco QEMU model identifies the QMI8658 over I2C, but exposes no controllable gyro sample stream or GPIO6 switch property through the supported runner. QEMU therefore does not validate page-turn impulses or switch edges. Host-mocked sensor and FreeInk SDK switch tests cover deterministic policy; physical axis calibration, repeated physical gestures, switch debounce, touch/button/tilt simultaneity and sleep/wake remain deferred to the consolidated acceptance session.

## Safety and handoff

The Picco target uses the upstream table for link and size bounds. The app contains the PICCO identity marker, and the export requires its exact terminated value. PlatformIO upload and erase guards apply. Keep OTA, SD update and recovery writes disabled. Preserve the experimental label and the explicit flash/physical-validation fields. A successful build does not authorize installation.

Use [the S3 Cloud setup](../S3_CLOUD_BUILD.md) for this profile. The existing Cloud checkout has Python 3.12.14, GCC and Git LFS 3.6.1. No PlatformIO module, Xtensa toolchain, CMake, SDL2 development metadata or Xvfb was found at inspection. GitHub and both PlatformIO registry endpoints returned HTTP 200 with TLS verification result 0. CI installs the shared pins plus SDL2/Xvfb on Ubuntu 24.04. For owner review, use the same dependencies in the common S3 environment if publishing an updated Cloud image. No shared environment config update is required for CI.

- Firmware target `nooir167_picco_exp` and host target `simulator_nooir167_picco` use separate PlatformIO build directories.
- Archive approved and sanitized evidence at `folio-nooir/s3/checkpoints/YYYY-MM-DD-<source-short-sha>/` under a Picco profile in the existing private archive. Use the current archive policy, staged LFS pointer verifier, fresh authenticated checkout and outer plus inner checksum verification. Publish no firmware bundle to public Actions artifacts.
- Host SDL2 checks application UI and logical input only. The existing Nooir S3 QEMU evidence uses the X4 Pro machine. The checksum-verified eink-qemu 0.9.3 release exposes a dedicated Picco machine. It models SSD1677, keys, TMA525C, SGM41562, RTC, IMU and SDMMC with simplified waveforms and charging. Frontlight brightness and multitouch are unmodeled. Nooir guest boot remains a separate gate. [QEMU release](https://github.com/serialx/eink-qemu/releases/tag/0.9.3) Physical validation needs separately authorized access.
- Eventual packaging under one common version uses `folio-nooir-{version}-x3-x4.bin`, `folio-nooir-{version}-x4pro.bin`, `folio-nooir-{version}-x4c.bin`, and `folio-nooir-{version}-picco.bin`. Preserve legacy combined C3 naming compatibility.

BOOX publishes [device-specific firmware guidance](https://help.boox.com/41d97/bc731/2291e) and a [firmware download directory](https://downloads.boox.com/). These sources do not establish a Picco app-only stock restoration procedure. The vendor safeboot slot in the retail partition table alone is insufficient evidence of recoverability. [BOOX Picco product information](https://shop.boox.com/products/picco)

BookOrbit's [MIT-licensed source at 3c4c1061](https://github.com/ib0es/bookorbit-firmware/tree/3c4c10619430cdffc9ed78b6e83e7a1703876b74) is an additional Picco compatibility reference. The implementation uses Nooir and the pinned FreeInk hardware layer.

Cloud continuation installed the pinned pioarduino packages in a task-local virtual environment. pioarduino 55.03.37 replaces CA environment variables with its managed environment's certifi path. On this Cloud instance that CA list failed against the GitHub proxy. Pointing that task-local certifi bundle at the system trust store restored verified downloads. Keep strict TLS enabled. The Cloud-only SDL2 cross-check uses the installed SDL2 runtime and task-local SDL2 headers. CI uses packaged development headers.
