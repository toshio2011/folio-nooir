# Picco feature parity and validation roadmap

The comparison baselines are C3 1.6.8 at `eb60edac` and S3 at `b3abc55c`. “Shared source” means the Picco branch inherits the S3 implementation. A result counts only with its exact candidate and test layer recorded. Consult the [C3/S3 parity record](../S3_C3_FEATURE_PARITY.md) for baseline-specific maturity.

| Feature | C3 and S3 reference | Picco acceptance |
| --- | --- | --- |
| Main, Lite, Original Spine, Bookish | Shared theme work and branch-specific polish | Compare home, library, menus, reader chrome and hints at all rotations. |
| Library, collections, tags, ratings, favorites | Shared source | Use a synthetic populated catalog, exercise edits and restart. |
| Reader personalization, per-book settings | Shared source, S3 settings migration evidence | Verify exact legacy settings, save/readback, backup and cold restart. |
| Statistics, calendar, journal | Shared source | Record and reopen a reading session, verify date/RTC boundaries. |
| Dictionary, clippings, annotations, bookmarks | Shared source | Open dictionaries and annotations by touch and side buttons, verify restore. |
| Native fonts and multilingual resources | S3 TTF/OTF/CFF work, publisher EPUB fonts pending at baseline | Validate glyph and script coverage, EPUB embedded fonts and retained workspace ownership. |
| BLE page turners | C3 active, S3 opt-in experiment | Bring up only after isolated memory and BLE lifecycle checks. |
| CrossPoint-compatible sync | Shared source | Exercise matching book/progress and error recovery using synthetic accounts/fixtures. |
| Nearby transfer, Web UI and device file transfer | Shared source and S3 resource guards | Verify Wi-Fi concurrency, MSC/SD exclusivity and unplug/restart. |
| Plugin Hub and resource management | Shared source | Exercise install/rollback with test bundles and bounds. |
| Independent status bars, Dark Mode and Text Darkness | Shared source | Check portrait/landscape crop and full/partial transition output. |
| EPUB, TXT, XTC, XTCH, CBZ | Shared reader code | Picco firmware QEMU candidate passed Reader entry, button/touch page changes and reopen for all five. EPUB position and Reader settings survived cold QEMU reset; a 15-session switch stress run had no crash. CBZ tap correction is available on this branch and should be consumed by the shared application owner. Physical fixtures and panel behavior remain pending. |
| Picco-only switch, brightness and warmth | FreeInk SDK Picco adapters | GPIO6 now has persisted Off/Frontlight/Dark Mode/Touch Controls/Tilt assignments; Frontlight remains the default. The debounced SDK state and startup baseline are preserved. Dual-channel frontlight mock coverage is separate. QEMU has no switch GPIO property or frontlight channels. Electrical behavior, brightness/warmth retention and standby remain physical acceptance gates. |
| Tilt page turning and input coexistence | CrossInk gyro policy and common Reader input routing | Picco gyro lifetime is limited to enabled Reader sessions; accelerometer-only devices are rejected. Orientation-aware mapping, stabilization, cooldown, neutral rearm and one-shot consumption have deterministic mocked tests. Touch, buttons and tilt coalesce by direction in the shared Reader path. The QEMU IMU model only answers identity reads; it cannot inject gyro events. Physical direction, false-trigger and simultaneous-input checks remain deferred. |
| CrossInk touch and button interactions | CrossInk Picco hardware notes at `d53849e1` | Nooir supports page-zone taps, side/front button navigation, edge back/Home gestures and the top-edge Reader menu gesture. CrossInk additionally disables all Reader touch via its switch assignment, opens a frontlight panel on swipe-down anywhere, and opens the Reader menu on swipe-up anywhere. Nooir's switch currently toggles Reader touch controls only. This shared application gap is reported to the common application/S3 owner; it is software work, not a physical-only gate. |

## Order of work

1. Establish exact-source firmware and SDL2 startup. Record build logs, binary sizes, app identity, input scripts and screenshots.
2. Validate Nooir reading formats, navigation, rotation, theme matrix, settings and font lifecycle with synthetic fixtures. Keep screenshots, traces, timings and report checksums.
3. Reuse validated shared C3 1.6.8 application and S3 typography, publisher-font, UI fallback, PSRAM-cache and hardware improvements. Coordinate those changes with owners; do not duplicate BLE, UI or Metalio investigations. Preserve Picco switch/frontlight adapters.
4. QEMU firmware emulation exists and is recorded separately from SDL2 and FreeInk SDK host-mock evidence. QEMU heap, refresh, rotation and charger models do not establish physical behavior. Continue isolated mock tests only where they leave production hardware behavior unchanged.
5. Confirm BOOX-specific recovery and app-only installation evidence. Physical calibration, recovery, power and charging are deferred to one integrated acceptance session. Keep stable merge and release decisions outside this experiment.

## Generic build and static-check status

The artifact-copy helper preserves the legacy default destination and exact-file override, uses isolated per-profile output directories for multi-profile builds, and refuses differing-byte overwrites. Focused Python tests cover C3/default, Pro, Classic and Picco destinations (10/10). Generic run [47233964119](https://github.com/toshio2011/folio-nooir/actions/runs/47233964119) passed default/sticky builds, firmware artifact upload and 734/734 CTest cases with pinned host dependencies and generated localization headers. The uploaded generic default artifact keeps the name `firmware.bin`; it is not a Picco/S3 candidate. Strict cppcheck (1 high, 3 medium, 701 low) and repository-wide clang-format still fail on inherited shared-source findings; triage and owner actions are in [static-analysis triage](STATIC_ANALYSIS_2026-12-03.md). Dedicated Picco run [47238571350](https://github.com/toshio2011/folio-nooir/actions/runs/47238571350) passed firmware and five-format SDL2 jobs and exported BIN/ELF/MAP payloads. Firmware/QEMU/Actions identities remain separately recorded. The earlier 47233964142 firmware ZIP omitted those files; the workflow upload list was fixed in source commit cf9e304.
