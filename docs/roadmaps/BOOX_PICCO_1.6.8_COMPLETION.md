# BOOX Picco 1.6.8 completion and acceptance

This Picco-owned checklist supplements the shared [integration queue](../integration/QUEUE.md) and [firmware parity acceptance](../integration/FIRMWARE_PARITY_AUDIT_ACCEPTANCE.md). It records software evidence separately from physical-device acceptance.

Status meanings: **COMPLETE** = implemented and validated; **PARTIAL** = implementation is missing functionality or coverage; **PENDING** = not implemented; **VALIDATION** = implemented but acceptance is outstanding; **BLOCKED** = external evidence or an owner decision is required.

## Feature checklist

| Feature | Status | Evidence and remaining work |
| --- | --- | --- |
| Five Reader formats, page navigation, reading position, and settings migration | COMPLETE (software) | Accepted five-format lifecycle and restart regressions remain reusable. Physical file/position behavior is part of the consolidated device session. |
| Shared native publisher-font CSS renderer, SD staging, selected-family persistence, cold restart, and Arabic fallback | VALIDATION | Exact unified source `2f4e04d73f6b57570d4f39df7ee1e2982f73fb6d` passed Actions [49416550748](https://github.com/toshio2011/folio-nooir/actions/runs/49416550748), including 8/14/22 pt regular-face activation, distinct page captures, per-book persistence, cold restart, and Arabic/Qur'anic fallback. Latest PR #63 QEMU job [152254518193](https://github.com/toshio2011/folio-nooir/actions/runs/152254518193) selected the 14 pt face but stalled before page rendering; logs show repeated per-face FreeType/cache initialization. The current unpublished fix reuses S3's four-style `S3NativeFontFamily::loadStyleSet`, bounded to 4 MiB of staged SD resources and one active HalFile, retaining one shared glyph cache; exact-source QEMU validation is pending. Full font family/size and physical mixed-script acceptance remain outstanding; preserve bitmap Arabic fallback. |
| Reader touch routes and Picco button/switch/tilt coexistence | PARTIAL | Shared touch policy is integrated; the Picco Home-edge gesture reaches its existing action menu and Settings route. Latest SDL2 job [152254517996](https://github.com/toshio2011/folio-nooir/actions/runs/152254517996) timed out waiting for a `reader_quiescent` marker even though the guest later logged completed page renders. The current unpublished harness waits for the production `Rendered page in` signal, extends the bounded wait to 10 seconds, and retains pixel-difference assertions. Updated SDL2 result is pending; app-wide touch coverage, orientation/lock recovery, and physical input remain incomplete. |
| GPIO6 function-switch assignments, tilt direction/debounce, and button recovery | VALIDATION | Existing deterministic Picco sensor/switch mocks and accepted QEMU behavior are reusable. Exact-board switch polarity, debounce, orientation and wake behavior require physical acceptance. |
| BLE HID and Wi-Fi/BLE radio coexistence | BLOCKED | Picco inherits `FREEINK_CAP_BLE_HID_HOST=0` from the shared S3 profile. S3/Master have been asked to close a concrete shared acceptance set: linked flash delta, minimum free heap/largest block and PSRAM with Reader/native fonts/SD cache active, Wi-Fi plus USB/SD coexistence, reconnect, and sleep/wake recovery. Picco will reuse shared mapping/lifecycle and add board measurements only; no profile enablement until the shared gate passes. Physical HID/reconnect/radio-coexistence acceptance remains required. |
| Dual-channel frontlight, brightness persistence, partial refresh, and sleep/wake | VALIDATION | Shared frontlight panel and Picco adapter are integrated; mock/QEMU evidence is reusable. Actual panel channels, retained brightness, refresh artifacts, and wake behavior are hardware gates. |
| SD resource install/migration/offline fallback, HalFile ownership, PSRAM limits, and USB/SD arbitration | VALIDATION | Existing host/mock ownership and resource lifecycle evidence plus current QEMU font staging/restart are reusable. Physical card removal, USB MSC ownership transfer, and repeated mount recovery remain unverified. |
| Device-aware OTA, stock recovery, rollback, and installation | BLOCKED | Picco identity resolves to its own asset; the updater rejects Picco before network access and cannot fall back to generic `firmware.bin`. Signed-manifest trust, exact board/partition compatibility, stock recovery and rollback proof are outstanding. PR [#61](https://github.com/toshio2011/folio-nooir/pull/61) merged at `b18c198d`; compile-time S3/Picco write guards remain in force. OTA and SD firmware writes stay disabled. |
| Unified application compatibility and release candidate | VALIDATION | Shared CSS, chooser, per-book preference, and staging contracts are consumed. Physical test BIN offer, release signing, and hardware acceptance are not authorized by this checklist. |

## Consolidated physical acceptance session

Do not install a test image until the owner has approved a board-specific app-only installation path and verified a stock recovery procedure. Before that gate, perform only read-only identification and inspection.

### Preflight: read-only

- [ ] Record exact Picco model/revision, stock firmware version, board/HAL identity, source SHA, BIN/ELF hashes, SDK pins, and candidate profile. Do not infer compatibility from another BOOX model.
- [ ] Confirm a verified, restorable stock image and independently verify its checksum. Inspect the partition table read-only; record labels, offsets, sizes, and protected factory/calibration/configuration regions. Do not write or alter bootloader, partition table, OTA metadata, safeboot, or protected regions.
- [ ] Confirm the approved app-only installation and recovery instructions, the signed candidate/identity contract, battery threshold, and rollback owner. If any item is missing, stop before installing and keep all device writes disabled.
- [ ] Start from a charged device with no personal books or credentials on the test card. Use synthetic fixtures and an isolated SD card. Record a stock boot/log baseline.

### Functional checks: only after installation is separately approved

- [ ] Open EPUB, TXT, XTC, XTCH, and CBZ; turn pages with touch, physical buttons, tilt, and the GPIO6 switch assignment. Confirm one page turn per gesture, orientation-aware direction, overlay priority, and button/switch recovery when Reader touch is locked.
- [ ] Exercise touch taps, long-press, edge gestures, configured swipe shortcuts, drawers, dialogs, rotation, sleep and wake. Check that no held-touch release triggers a second action.
- [ ] From the home shelf, use the bottom-edge up-swipe to open the existing action menu, then touch Settings; verify the route in portrait and landscape and confirm physical-button menu access still works.
- [ ] Test EPUB system fonts and publisher CSS at representative 8/14/22 pt settings, all four face styles where present, family switching, saved per-book choice, and cold restart. Include mixed Arabic/English/Malay text, Quranic marks, verse symbols, and a publisher face without Arabic coverage; confirm fallback remains legible.
- [ ] Test frontlight cool/warm channels at low, middle, and high levels; verify retention after Reader exit, sleep/wake, and cold restart. Inspect partial refresh for ghosting and ensure touch overlays retain priority.
- [ ] Exercise SD-backed resource installation, restart migration, missing/corrupt-resource fallback, offline reads, cache saturation/reclamation, and repeated book switching. Verify file handles close on Reader exit and the SD card remains readable afterward.
- [ ] Connect and disconnect USB MSC before and during Reader/resource access. Confirm one storage owner at a time, safe handoff, no concurrent mount, and recovery after disconnect. Test charging/battery state transitions with USB present, then sleep/wake and RTC/clock retention.
- [ ] Reopen all five formats after repeated navigation and sleep/wake cycles. Record page latency, heap/PSRAM snapshots, unexpected restart/timeout logs, and any visible rendering defect.

### Closeout

- [ ] Save sanitized photos/screenshots, serial logs, event sequence, card/USB state, exact candidate hashes, and test results. Keep physical observations separate from SDL2/QEMU/mock evidence.
- [ ] Verify stock recovery remains available and protected partitions are unchanged using read-only inspection. If recovery or partition preservation cannot be proven, stop and leave firmware-write features disabled.
- [ ] Report each row as pass, fail, or not tested. Do not claim physical acceptance from compilation, host tests, SDL2, or QEMU alone.

## Immediate follow-up

1. Close the Picco all-screen touch coverage gaps using the shared UI and profile harness; do not fork the shared touch policy. PR #63 adds five-format Reader route coverage and is awaiting SDL2 validation.
2. Verify the expanded four-style publisher-font smoke on the exact Picco QEMU candidate.
3. Complete one consolidated physical session only after the read-only preflight and recovery gates above are satisfied.
