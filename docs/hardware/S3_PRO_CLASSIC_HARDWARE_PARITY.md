# X4 Pro and X4 Classic hardware feature parity

Status: adapter and evidence inventory, not physical acceptance. Refreshed
2026-12-06 against S3 source `3e1181254cd303731ecba682eb79f4f449a0ae5b`
(Actions `47595787321`), the IMU retry source `a17309e006d7ed18e8675bfc78474fe57da294d7`,
and board profiles in the pinned `freeink-sdk-s3` revision
`4d01f71ec5f322987cad4a309684ae2f6f6dc047`.

Validation labels are literal: **build** means target firmware compilation;
**host** means SDK/mock or host regression; **SDL2** and **QEMU** mean those
simulators only; **physical** means tested on the named retail device. No
physical acceptance is claimed here. The exact consolidated device procedure
is [`S3_CONSOLIDATED_PHYSICAL_ACCEPTANCE.md`](S3_CONSOLIDATED_PHYSICAL_ACCEPTANCE.md).

## Device capability and validation matrix

| Capability | X4 Pro | X4 Classic | Current evidence and remaining acceptance |
| --- | --- | --- | --- |
| Board identity and firmware profile | ESP32-S3, 16 MiB flash / 8 MiB OPI PSRAM build profile; dedicated Pro target | ESP32-S3, same memory class; separate Classic target | **Build:** both exact targets passed in Actions `47595787321`. Keep board IDs, capability flags, partition map and output artifacts separate. Physical revision/identity match remains open. |
| E-paper panel | 800×480; SSD1677 default with UC8179/UC8279 profile selection | 800×480; same controller family, distinct reset/busy/power wiring and panel profile | **Host:** Pro display/UC8279 SDK mocks passed in archived evidence. SDL2/QEMU do not validate the physical waveform, ghosting or refresh. Record each retail controller and validate partial/full refresh on each panel. |
| Touch and Reader gestures | GT911 touch and capacitive Home input; orientation transform and shared C3 touch policy adapter | No touch hardware; menus, Reader and recovery remain button-only | **Host/QEMU:** shared policy and Pro Reader behavior have prior accepted simulator coverage. **Physical:** Pro coordinate corners, wake, gestures, overlays/drawers and lock/unlock remain open. Classic must not gain a touch dependency. |
| Discrete controls | Left/right page keys plus power; Home/back/confirm routes include touch | Six navigation keys plus power; side page pair and four lower confirm/back/left/right keys | **Host:** button mapping suite passed; **SDL2:** Classic button-driven Reader/settings coverage accepted. **Physical:** every key, repeat/long press and recovery route remains open. |
| Tilt / IMU | No IMU in the Pro profile | QMI8658 at I²C 0x6B; tilt page-turn capability | **Host:** pinned SDK sleep/wake mock and S3 fault-injection retry tests passed; new bounded retry candidate has focused tests 2/2 but PR #10 aggregate CI is red for unrelated baseline/tooling failures. No physical tilt calibration or false-trigger results. |
| Frontlight | Dual warm/cool PWM channels, independently capability-gated | No frontlight; the corresponding board pins provide physical keys | **Build:** correct per-profile capability flags. Shared frontlight panel/action remains Master/C3-owned. **Physical:** brightness, temperature, PWM behavior, sleep and power draw on Pro remain open; Classic must expose no light control. |
| SD storage | Native 1-bit SDMMC; active-low GPIO5 enable | Native 1-bit SDMMC; active-low GPIO6 enable | **Host:** SD/SDMMC mount, recovery and ownership mocks passed. SDL2 does not exercise the card bus. **Physical:** throughput, removal/reinsert, rail timing, corruption/error handling and simultaneous Reader/font use remain open. |
| USB mass storage | USB MSC-capable profile | USB MSC-capable profile | **Build/host:** both profiles compile the capability; suspend/write/teardown ownership tests passed. **Physical:** VBUS/cable behavior, ownership handoff, disconnect/reconnect and Reader/font cache restoration remain open. |
| BLE HID page turner | BLE HID central/client profile | BLE HID central/client profile | **Build/host:** BLE HID mapping/lifecycle mocks passed. **Physical:** pairing, reconnect, latency, battery impact and coexistence with reading/storage/Wi-Fi remain open per device. |
| Wi-Fi and Nearby | Shared Wi-Fi/Nearby services and radio admission policy | Same shared services, with button-only UI | **Host:** Nearby Wi-Fi/ESP-NOW and policy mocks passed. **Physical:** transfer throughput, reconnect, radio coexistence, Reader responsiveness and power remain open. No device-specific protocol fork is indicated. |
| RTC, battery and charging | BM8563-compatible RTC, CW2017 gauge, GPIO21 charge status; no confirmed battery ADC pin | BM8563-compatible RTC, CW2017 gauge and GPIO21 status in the recovered profile | **Host:** Pro RTC/PMIC mocks passed. **Physical:** time/clock behavior, gauge accuracy, charge polarity/state, cold boot and sleep retention need per-device confirmation. Classic's inherited charge-status assumptions require explicit confirmation. |
| Sleep, wake and resource lifecycle | Shared power manager; touch/frontlight and SD rails are Pro-specific | Shared power manager; tilt and SD rails are Classic-specific | **Host:** sleep/wake and resource ownership mocks passed. **QEMU:** Pro Reader/font lifecycle has measured runs. **Physical:** wake sources, repeated cycles, cache/resource reclamation and current draw remain open on both devices. |
| Native fonts and external resources | Native streamed TTF/static OTF-CFF, bounded glyph cache and PSRAM policy | Same reusable renderer/cache with separate board/storage capabilities | **Build/host:** renderer/staging suites passed; **QEMU:** Pro CFF, recovery, persistence and long-session coverage; **SDL2:** Classic CFF/UI font coverage. **Physical:** quality, memory pressure, SD/USB transfer and sleep transitions remain open on both. |
| Update identity and recovery | Must select Pro-specific package and reject C3/Classic images | Must select Classic-specific package and reject C3/Pro images | Shared updater/manifest is Master/C3-owned. **Non-writing/mock only**; boot rollback, health confirmation, battery checks, partition matching and recovery remain acceptance gates. Firmware writes remain disabled. |

## Integration boundaries

- Master/C3 owns shared Reader models, chooser, settings persistence, gesture
  policy, menus, language/hyphenation catalog and updater/manifest contract.
- S3 owns the Pro/Classic board capability profiles and their touch, button,
  IMU, display, frontlight, storage, power, USB and native-font adapters.
- Reusable S3 code includes the native font source/cache, PSRAM admission
  policy, common input arbitration, storage ownership state transitions and
  tilt lifecycle behind capability checks. GPIOs, panel waveform/controller,
  rails, touch transforms and sensor availability remain profile-specific.
- Picco can consume reviewed generic S3 interfaces; it must supply its own
  board profile and electrical adapters. No Picco pin maps are implied here.
- Do not change partition layouts, merge an unreviewed candidate, enable
  firmware writes, or infer physical behavior from host/simulator results.

## Relevant upstream hardware review

The pinned S3 SDK already contains upstream commit `95edf0c` (compile only the
touch controller drivers used by selected board profiles) and `8eb982d` (X4
Classic support). The first retains GT911 for Pro and compiles no touch driver
for touchless Classic; its upstream report cites a 5,192-byte X4 Pro SDK
firmware reduction, not a measured Nooir application delta. These changes are
already in gitlink `4d01f71`; no separate cherry-pick or competing input
implementation is needed. Later commits in this pin's board-config history
address other products, not a new Pro/Classic capability. Keep the exact SDK
pin until a separately reviewed update demonstrates a relevant S3 benefit.

## Independently actionable S3 items

1. Submit the bounded `HalTiltSensor` failed-standby retry adapter candidate in
   PR #10 for owner review. Exact-base focused tests passed 2/2. Full aggregate
   CI is currently blocked by unchanged whole-tree formatting findings,
   GCC-15 `LanguageCacheTest.cpp:373` `-Werror=array-bounds`, existing
   cppcheck findings, and a Master CI artifact collision when `default` and
   `sticky` both copy to `firmware.bin` in one job. Do not mask these failures
   or change shared production code in the S3 candidate.
2. Continue only new S3 adapter tests or source fixes supported by a concrete
   gap; existing host, SDL2 and QEMU evidence should be reused unless source
   changes justify rerunning it.
3. Keep all remaining electrical, panel, radio, touch, tilt, charger, storage,
   PSRAM and power measurements in the consolidated physical acceptance list.

