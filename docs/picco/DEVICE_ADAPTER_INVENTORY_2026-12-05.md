# BOOX Picco device-adapter inventory

This inventory records the Picco boundary for Folio Nooir 1.6.8 integration.
It separates common Reader and renderer behavior from board, storage, power,
and display behavior owned by this port. The source review is against the
Picco profile in this branch and the shared publisher-font discovery contract
on `codex/nooir-1.6.8-unified-integration`. It is not physical-unit
verification.

## Build identity and protected layout

The firmware target is `nooir167_picco_exp`; the SDL2 application target is
`simulator_nooir167_picco`. Each has its own PlatformIO output directory.
Picco extends the common S3 profile and adds `FREEINK_DEVICE_PICCO=1`,
touch, frontlight and warm-light capabilities, USB MSC, the Picco device ID,
GPIO6 switch support, charger USB detection and the shared peripheral-rail
capability. It explicitly clears the X3/X4 identity flags. The inherited S3
profile supplies ESP32-S3 DIO flash with OPI PSRAM, the PSRAM framebuffer,
native TTF/CFF support, and the experimental-build and firmware-write guards.
BLE HID remains disabled in the baseline.

The profile links with `partitions_picco.csv` and app offset `0xE0000`.
That retail-derived table places NVS at `0x9000/0xC000`, OTA metadata at
`0x15000/0x2000`, factory safeboot at `0x20000/0xC0000`, app/ota_0 at
`0xE0000/0xE70000`, SPIFFS at `0xF50000/0x80000`, and coredump at
`0xFD0000/0x10000`. The 14.44 MiB app bound is a source-table value; it has
not been independently measured on the project unit.

Only the app image is an eventual candidate for an explicitly approved
app-only installation. The vendor bootloader, partition table, NVS,
`otadata`, `safeboot`, SPIFFS, coredump, and every other stock range remain
protected. Experimental identity checks, upload guards, OTA restrictions and
SD firmware-update restrictions stay enabled. The profile is not authorization
to install or flash an image.

## Capability ownership

| Area | Reusable S3 or shared application behavior | Picco adapter and limits |
| --- | --- | --- |
| Reader and settings | Common Reader activities, C3 touch policy and common settings schema. | Retain Picco controls through capabilities and GPIO6 adapter; do not add a second Reader, gesture policy, or settings model. |
| Native fonts | S3 TTF/CFF renderer, bounded glyph cache and PSRAM allocator; common C3 EPUB publisher-font catalog/provider contract. | SD-backed `S3PublisherFontStaging` streams bounded chunks through `HalStorage`, validates signature/size/CRC and generation, then gives the renderer a random-access `S3NativeFontSource`. Reader cache is released before SD/USB ownership handoff. Integrate the shared family chooser and per-book family ID when the unified branch lands; keep the current global SD-font setting only where the common contract does not yet replace it. |
| Flash and memory | S3 startup, allocator, heap diagnostics and common rendering infrastructure. | ESP32-S3 with 8 MiB OPI PSRAM; framebuffer and native-font cache use PSRAM where configured. Do not copy an entire external font into RAM. Report measured QEMU and static build values separately from physical RAM/PSRAM measurements. |
| SD and USB | Common `HalStorage`, `HalFile`, USB MSC service and resource-store interfaces. | Picco is native 4-bit SDMMC: CLK41, CMD42, D0=40, D1=39, D2=44, D3=43. GPIO0 is the active-low shared peripheral rail. Preserve single-owner access: flush/close reader or staged-resource files before raw-card MSC ownership; remount and invalidate generation-bound resources after return. SDL2 does not emulate this arbitration. |
| Display | Shared S3 display and partial/full refresh policy. | 800x480 SSD1677/SSD2677 family, 48,000-byte monochrome framebuffer, portrait/landscape through application orientation. The QEMU panel waveform is simplified; physical ghosting, clipping, waveform choice and refresh timing remain open. |
| Touch | Common orientation-aware Reader lock, gestures, overlays and duplicate-input coalescing. | TMA525C on I2C 0x24, SDA7/SCL8, reset10, active-low IRQ11; profile swaps axes and flips Y. Keep calibration and coordinate transforms in the board adapter. SDL2 touch is logical input only. |
| Tilt | Reuse the common tilt event contract and orientation mapping. | Picco QMI8658 gyro is held asleep outside enabled Reader sessions; accelerometer-only detection is rejected. Existing policy applies startup stabilization, cooldown and neutral rearm. Host mocks cover orientation and one-shot behavior; current QEMU cannot inject controlled gyro samples. |
| GPIO6 switch | Common settings persistence and action dispatch remain in the application. | Active-low pulled-up hardware switch; debounced edge is assigned to Off, Frontlight, Dark Mode, Touch Reader Controls, or Tilt Page Turn. The initial post-boot/wake position establishes a baseline. Persist the selected assignment; avoid changing the switch's electrical meaning to satisfy a simulator. |
| Frontlight | Shared frontlight panel and S3 `FrontlightManager`. | Picco dual warm/cool I2C driver at 0x38 shares the touch bus. Persist brightness/warmth and restore them through the adapter. Current QEMU can validate UI and mocked state only; it does not model dual-channel brightness or physical sleep recovery. |
| RTC, battery and charging | Common RTC and power-manager interfaces. | Picco uses its RTC and SGM41562 charger/battery monitor; GPIO1 supplies the divided battery ADC. Charger USB presence and measured battery capacity are separate signals. Validate charge transitions, ADC calibration and standby current on hardware. |
| Sleep and wake | Shared S3 sleep manager and Reader lifecycle. | Preserve Picco peripheral-rail sequencing, power-button wake GPIO2, switch baseline reset and IMU standby. USB-powered standby/light behavior and touch/charger wake need board-level validation. Do not infer physical behavior from QEMU timing. |
| Wi-Fi and BLE | Shared S3 network and BLE transport implementation. | Wi-Fi remains governed by the shared radio policy. BLE HID is not enabled until S3 resource and Wi-Fi/USB/SD coexistence evidence is accepted; do not duplicate BLE implementation here. |
| Installation and recovery | Shared updater identity/manifest contract is owned by C3. | A future package must match trusted Picco board identity and Picco partition compatibility exactly. Never use generic `firmware.bin` fallback. Wrong-device and integrity failure must be non-writing. Stock recovery/app-only restoration remains unverified; keep OTA and SD writes disabled. |

## Integration rules and validation boundary

- Keep the Picco-specific pins, panel, touch transform, IMU presence, switch,
  light channels, charger, shared-rail sequencing and partition bounds behind
  S3 SDK device/capability interfaces. Common Reader behavior must not branch
  on Picco identity where a capability adapter suffices.
- Reuse C3's publisher-font family ID contract: normalized CSS family IDs are
  per-book preferences, while face IDs and cache entries are transient.
  Persist a confirmed selection before reflow; preserve an unavailable saved
  family. Reuse the common provider and S3 staged-resource sink; do not add a
  Picco EPUB parser or font chooser.
- Keep `HalFile` ownership explicit. A resource provider owns the EPUB read
  during streaming; the staging sink owns its temporary file until validated
  commit/abort; the renderer's source owns the staged read handle until font
  teardown. Close the writer before reopen/verify, and release renderer sources
  before SD unmount or USB MSC handoff. Do not retain an EPUB handle across an
  unrelated owner transition.
- Host mocks and QEMU prove software state transitions only. They do not prove
  touch calibration, physical switch bounce, light current, battery accuracy,
  USB electrical enumeration, SDMMC arbitration, sleep current, display
  waveforms or stock recovery. Keep these as one consolidated physical
  acceptance session after the integrated candidate and recovery procedures
  are reviewed.

Primary source references: `platformio.ini`, `partitions_picco.csv`,
`lib/hal/HalFrontlight.*`, `lib/hal/HalTiltSensor.*`,
`src/main.cpp`, `src/MappedInputManager.cpp`,
`src/util/S3PublisherFontStaging.*`, and
`docs/picco/OTA_RECOVERY_ACCEPTANCE.md`.
