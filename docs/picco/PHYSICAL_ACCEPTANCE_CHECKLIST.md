# BOOX Picco consolidated physical acceptance checklist

This is a deferred one-session checklist for an integrated Folio Nooir candidate. No physical testing is being requested or performed here. Do not flash, update, write protected partitions or change stock state without explicit authorization for that session.

## Entry gates

- Confirm the candidate source commit, exact BIN/ELF hashes, Picco board identity, partition-table hash, experimental identity and app-only write guards.
- Obtain BOOX-specific evidence for stock recovery, official update path, and any verified app-only installation. If these are unresolved, perform read-only inspection only and do not install firmware.
- Record stock firmware/build, board revision, serial/model identity, battery state, storage state and a complete read-only partition map. Preserve all stock data and protected ranges.
- Agree stop criteria, recovery operator, power supply, known-good stock recovery media and a backup location before the session.

## Integrated acceptance sequence

1. **Identity and boot** — Verify Picco is reported accurately in Device Info and logs; cold boot to Library; repeat normal restart and controlled power cycle. Confirm firmware identity rejection and update controls remain disabled.
2. **Reader and touch** — With distinct EPUB, TXT, XTC, XTCH and multi-page CBZ fixtures, enter/exit/reopen each format, turn pages by hardware buttons and touch, verify CBZ normal-view taps, bookmarks and reading-position restore. On two EPUBs, select different embedded publisher families, reset one to Reader Default (family ID 0), and verify per-book choices survive reopen and cold restart. Exercise native TTF/CFF, SD fonts, unavailable saved families, touch lock/unlock and shared gestures. Record event diagnostics and screenshots/photos.
3. **Rotation and calibration** — Exercise portrait and both supported landscape orientations. Check touch coordinates at corners/edges and center after rotation, calibration retention after restart, clipping, ghosting, full refresh and partial refresh policy. Verify tilt direction and polarity in each orientation, neutral rearm, and no repeated turn while held.
4. **Display and performance** — Capture refresh latency by mode, ghosting after repeated turns, cold/warm panel behavior, full-screen updates and UI responsiveness. Measure application render time separately from panel refresh. Record temperature and power state; do not compare QEMU timings as physical baselines.
5. **Frontlight** — Test both LED channels independently and together across off/low/high levels and warm/cool mixtures. Check saved brightness/warmth after normal restart, power-off, sleep/wake and battery removal only if BOOX procedure permits. Watch for flicker, unexpected current draw and startup flash.
6. **GPIO6 function switch** — Test Off, Frontlight, Dark Mode, Touch Reader Controls and Tilt Page Turn assignments in both switch directions. Exercise transition debounce and bounce, confirm one logical event per transition, and verify a switch movement during sleep is ignored after wake. Change the assignment while stationary, then restart and confirm the saved setting remains; test frontlight and tilt state independently.
7. **Storage and USB arbitration** — Exercise SD reads/writes, safe eject, USB MSC attach/detach, simultaneous ownership attempts and interrupted transfers. Verify only one owner accesses the card, dirty buffers flush before handoff and recovery follows unplug or timeout.
8. **Charging and battery** — Record idle/charging/full/USB-present transitions, battery percentages and charger state against a calibrated reference. Check charge detection while awake and asleep, cable removal, low-battery warning and power-off threshold. QEMU charger behavior is simplified and is not acceptance evidence.
9. **Sleep and wake** — Check short/long power press, auto-sleep, wake by power/button/touch where supported, charger connection, USB and SD activity. Record wake success over repeated cycles, resume position/settings, frontlight state and measured sleep/awake current.
10. **Long session and resources** — Run repeated Reader entries, book switching and page turns across all five formats, including multi-family native-font EPUBs; sample internal free/largest blocks, PSRAM free, fragmentation, task/watchdog health, rendering latency and temperature at fixed intervals. Confirm no monotonic memory decline, resets, stale resource handles or corrupted settings.
11. **BLE readiness** — Only after the S3 owner completes shared BLE resource and coexistence validation, measure memory/resource margins and Wi-Fi/USB/SD coexistence. Do not enable BLE HID for this acceptance pass unless it is included in an explicitly validated integrated candidate.

## Closeout

- Save raw logs, exact fixtures and hashes, screenshots/photos, board/revision, ambient conditions, power instrumentation and operator notes in a private evidence bundle with checksums.
- Report physical measurements separately from QEMU and host-mock results. Record every failure, retry and recovery action.
- If any recovery procedure is unverified, any protected partition changes, identity mismatch, unsafe battery state or unexplained reset occurs, stop without further writes and follow the agreed stock recovery process.


## Read-only stock partition inspection and recovery checks

- Before any authorized installation session, record board revision and capture the on-device partition table using a read-only query. Compare it with the retail-derived reference map and label that map as unverified for this unit until measured.
- Record read-only hashes/identities for the vendor bootloader, OTA metadata (`otadata`), NVS, `safeboot`, application slots, SPIFFS and other vendor-owned regions. Compare the protected-region identities before and after app-only validation. Do not erase, resize, repartition, or write these regions.
- Verify the BOOX Picco stock recovery entry path and its documented return-to-stock sequence from official/vendor evidence. Keep the stock recovery path available throughout. Do not test recovery by flashing or modifying a protected partition.
- Verify the app-only installation package and device identity against the integrated candidate, but defer execution until physical testing is authorized. If the recovery route or partition map is uncertain, stop before writing any bytes.
