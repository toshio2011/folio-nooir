# X4 Pro and X4 Classic physical acceptance checklist

## Cloud evidence baseline — 2026-12-08

Latest scalable font source candidate `0681e407caca62675dedd27318ab40a128fbe945`; Actions `47982306291` passed Pro/Classic firmware compilation, CTest 840/840 and Classic SDL2. The private LFS checkpoint `2026-12-08-scalable-builtin-fonts-0681e407` at archive commit `c21bb35cbbb7f3517bb19619d82334ce6d39ffbe` contains exact firmware/map pairs and verified host/simulator evidence. Current linked application flash is Pro 5,687,698/6,553,600 B and Classic 5,684,575/6,553,600 B; Noto Serif remains, so no font replacement savings are claimed. The candidate adds flash-backed Lexend Deca/Bitter source assets, but shared chooser/default/settings migration and production Reader rendering remain pending C3. Do not treat these binaries as physical-test-approved; use only after owner approves safe matching candidates.

## Cloud evidence baseline — 2026-12-05

### Latest Pro/Classic candidate baseline

Source candidate `aecd8fb66503550cc8026b38dc94e9a9db9ad371`; exact Actions run `47513244324`; private LFS checkpoint `2026-12-05-reader-settings-pr6-aecd8fb` is freshly retrievable and includes matching Pro/Classic BIN/ELF/MAP, checksums, build/memory reports, CTest 834/834, Classic SDL2 evidence and Pro QEMU settings recovery evidence. Pro flash use is 86.7%, Classic is 86.7%; partitions were not changed. This candidate is app-only and not for flashing; it has no physical acceptance. Detailed hashes and scope are in [`S3_SETTINGS_PR6_ADOPTION_2026-12-05.md`](../validation/S3_SETTINGS_PR6_ADOPTION_2026-12-05.md).


This checklist remains a physical-device gate; the following Cloud evidence narrows what needs repeating later but does not check off hardware items:

- Pro/Classic firmware and map provenance: source `433440dcb361b14f43d4cbab79e7b7fef1e68751`, Actions `47479830906`; both target builds, CTest 826/826, Classic SDL2; exact pairs/maps are privately recoverable from archive commit `acba8e1`.
- Pro firmware-QEMU: OpenDyslexic CFF post-fix comparison against archived pre-fix frames, zero out-of-range draws, native CFF/cache/malformed-font paths, and an 11-open/exit memory workload. Separate evidence is in [`S3_PRO_NATIVE_FONT_QEMU_2026-12-05.md`](../validation/S3_PRO_NATIVE_FONT_QEMU_2026-12-05.md) and [`S3_PRO_QEMU_REPEAT_FRAGMENTATION_2026-12-05.md`](../validation/S3_PRO_QEMU_REPEAT_FRAGMENTATION_2026-12-05.md).
- SDK host/mock: SD/SDMMC, USB MSC, IMU sleep/wake, BLE HID, Nearby Wi-Fi/ESP-NOW and input suites passed; Pro display/UC8279 and RTC/PMIC suites also passed. Evidence is privately archived at `6711c0be9b30d10305a1c5b89030382c43dd7a17` and `ef2d309fbcfdb35cb1437d0b9c62e26467f7afd8`. These runs do not verify physical peripherals.
- Remaining physical scope: actual Pro touch/frontlight/charging/RTC/radio/storage/PSRAM/display/power; Classic physical buttons/tilt/radio/storage/RTC/display/power; external publisher-font SD/USB/sleep ownership; device-specific update/recovery acceptance. See the unchecked steps below.


This is a deferred acceptance plan for a sufficiently integrated S3 candidate. Host simulation and firmware QEMU do not satisfy any physical item below. No device has been flashed as part of this work. Firmware installation, OTA, SD update and recovery-write trials require separate authorization and independently reviewed safeguards.

## Candidate and safety preflight

- [ ] Identify the exact retail model, board revision, display/controller revision, storage and battery condition for each device.
- [ ] Match firmware package identity, embedded target marker, chip family, partition-layout hash and app-slot bound to that device; reject unknown or mismatched identity.
- [ ] Verify the candidate source commit, SDK gitlinks, build tools, BIN/ELF SHA-256, artifact sidecars, LFS recovery and regression evidence from a fresh Cloud checkout.
- [ ] Confirm OTA and SD firmware-write guards are enabled. Do not install or select a generic C3 `firmware.bin` on either S3 device.
- [ ] Record independent full-device backup and recovery availability before any separately approved write test.
- [ ] Check battery/charger state and use a stable power source; stop if device telemetry is stale or power state is uncertain.

## Display and reader

- [ ] Cold boot and repeated warm boot; verify display initialization, orientation, contrast, partial/full refresh and ghosting recovery.
- [ ] Record the detected Pro/Classic controller variant (SSD1677, UC8179 or UC8279). For UC8179/UC8279, compare partial grayscale-window refresh against a full refresh and inspect pixels outside the requested rectangle for waveform spill/ghosting; keep full refresh as the acceptance fallback until this passes on each panel variant.
- [ ] Open EPUB, TXT, XTC, XTCH and CBZ; turn pages forward/backward, change books, exit/reopen, and verify persisted reading position.
- [ ] Compare page content and layout against reviewed emulator/host screenshots for the same fixture and settings.
- [ ] Pro: validate GT911 tap/swipe coordinates, top-edge Reader menu, sliders, contextual actions, Reader drawers and lighting controls.
- [ ] Pro: measure frontlight and warm-light adjustment, sleep/wake behavior, touch after wake, refresh quality and power draw.
- [ ] Classic: validate every physical button, long press, repeat, menu/back/confirm behavior, and preservation of button-only navigation.
- [ ] Classic: measure tilt-page-turn sensor orientation, thresholds, false-trigger rate, sleep/wake and battery cost.

## Native typography and resource lifetime

- [ ] Discover, select and render installed TTF and static OTF/CFF families in Reader; confirm size changes at each supported point size and layout reflow.
- [ ] Validate publisher-embedded EPUB fonts, per-book preference application/persistence, family fallback, Unicode glyph ranges and missing-glyph fallback.
- [ ] Test malformed, oversized and unsupported fonts; confirm safe fallback, no hang/crash, no corrupted settings, and continued `.cpfont` compatibility.
- [ ] Check native UI font fallback and C3 cpfont behavior in menus, Reader settings, dialogs and sleep screens.
- [ ] Compare Dark Mode and Text Darkness rendering for built-in, TTF and CFF fonts; check single-pass antialiasing, cache hits, saturation, eviction and redraw.
- [ ] After shared family IDs/default and backward-compatible settings migration are integrated, exercise Lexend Deca (default) and Bitter at each 1 pt step from 8–22 pt in Regular, Bold, Italic and Bold Italic; verify line wrapping/reflow, mixed CSS styles, text clipping, reading-position preservation, and per-book family/size persistence after cold restart.
- [ ] Compare Arabic/Quran pages and mixed Latin/Arabic/CJK fixtures against the retained fallback baseline; verify missing glyph and malformed-font fallback without losing the selected family or corrupting preferences.
- [ ] On each device, record cold family open, warm selection, mixed-style page turn and reflow latency; record internal heap, largest free block, minimum heap, PSRAM/cache residency before/after Reader exit and after repeated family/size switching. Distinguish bounded retained cache from unreclaimed memory.
- [ ] Repeat Reader open/close, family/size changes, standby/wake and storage ownership transfers; inspect internal heap, largest block, PSRAM, cache reclamation and page-turn latency.
- [ ] Pro: verify font resources and glyph caches are quiesced/released across USB MSC ownership changes and restored on return.
- [ ] Classic: verify font access and cleanup across USB MSC and SD card removal/reinsertion.

## Storage, radios and coexistence

- [ ] Measure SDMMC directory scans, EPUB open, page reads, font discovery, removal/reinsert and error recovery using representative libraries.
- [ ] Pro: validate BLE HID lifecycle, Wi-Fi and Nearby transfer while preserving touch, rendering and storage responsiveness.
- [ ] Classic: validate BLE/Wi-Fi/Nearby only where its board/profile supports them; verify button input and Reader responsiveness throughout.
- [ ] Exercise USB connection/disconnection, charge indication, storage ownership and wake transitions without changing user data unexpectedly.
- [ ] Repeat book reading while radios/storage activity is active; record heap, largest block, PSRAM, stalls, watchdogs, resets and battery impact.

## Power, update compatibility and recovery gates

- [ ] Measure idle, reading, refresh, radio, frontlight (Pro), tilt sensing (Classic), sleep and wake current with a calibrated meter.
- [ ] Confirm sleep entry, wake source, display restoration, Reader position and peripheral resource release over repeated cycles.
- [ ] Before any future update-write authorization, review the C3-owned signed manifest contract and test Pro/Classic package selection with a non-writing mock; reject generic C3 and wrong-model assets.
- [ ] Verify exact partition compatibility, image integrity/authenticity, low-battery rejection, interrupted download behavior and active-slot preservation with mocked writes.
- [ ] Confirm bootloader rollback configuration and first-boot health confirmation before enabling any S3 update path; verify failure returns to the prior bootable slot.
- [ ] Test recovery only under a separately reviewed and explicitly authorized procedure; record a device-specific recovery route and preserve the original backup.

## Sign-off record

For each model, record the device/board revision, candidate package name and hashes, source/SDK provenance, test operator/date, fixture and settings hashes, raw sanitized logs, photos/screenshots, measured memory/timing/power values, failures and retest results. Keep emulator, host and physical evidence in separate sections. A failed or unmeasured item remains open; do not infer one device's result from the other.
