# Picco foundation handoff

## Source and candidate

- Branch: `codex/nooir-picco-foundation-20261203`.
- Draft PR: [#4](https://github.com/toshio2011/folio-nooir/pull/4); keep it draft.
- Common pinned S3 firmware profile: `nooir167_picco_exp`; simulator profile: `simulator_nooir167_picco`.
- The Picco runtime identity correction is in progress: `NooirDeviceIdentity` now reports Picco and Device Info names BOOX Picco. The tested BIN was built from source head `d42b6ebc6a92d1dae8c15c2dbbac358d38d00526` plus this recorded working-tree change; see its manifest and source diff before treating the binary as a clean-commit artifact.
- Final identity-corrected app image is 5,939,104 bytes, SHA-256 `0da5102608fa9ef0c9d41085af5d6165dbeddc92812687589511c7323fafb834`; paired ELF is 97,027,344 bytes, SHA-256 `23dbfe3f992a397ccf4411c27a5fe03a4d71f5037b639a7199c768f362f4568d`. This is experimental, app-only, marked not for flashing. It uses the Picco partition table and leaves OTA/SD firmware update guards active. No flash was performed.
- The preceding CBZ-corrected candidate at `0fd524b0` is 5,939,168 bytes (SHA-256 `7d1c3d865e57b0d7cdfab015b2c93c0eac64b740814b6d4ebf6716497955d7cc`); the earlier 5,938,992-byte image at `0935d94c` (SHA-256 `a700f8d452c85cedf96138aa50ae2cb4844fd8a6291590c4609105b88bb4b6dc`) is a distinct older build. The validation report reconciles both and the exact ELF hashes.

## Validation status

- Picco build: 93,216 bytes static RAM; the app slot is 15,138,816 bytes. Build and guest outputs remain isolated from Pro and Classic.
- Corrected final image plus matching ELF passed QEMU boot with `Hardware detect: Picco`, five-format Reader entry, button and touch page turns with distinct captures, EPUB position restore across reset, settings save/reload across cold boot, modeled power sleep/wake, rotation persistence, and 15 Reader sessions (three passes through five formats) without crash or abort.
- QEMU memory, timing, refresh, charge and power data are modeled observations, not hardware measurements. See `VALIDATION_2026-12-03.md` for exact traces, render/heap figures, limitations and archive reconciliation.
- FreeInk SDK host-mocked tests previously passed for Picco switch, TMA525C touch initialization, dual-channel frontlight policy, battery/charger model, USB MSC and SD handoff/recovery, and RTC/PMIC fallback. They do not validate electrical or physical device behavior.
- Dedicated Picco Actions run [47082712861](https://github.com/toshio2011/folio-nooir/actions/runs/47082712861) passed. Generic PR run [47082724110](https://github.com/toshio2011/folio-nooir/actions/runs/47082724110) remains blocked by four shared checks (firmware artifact collision, strict cppcheck, clang-format and missing host-test dependency). Owner coordination is in PR comment 7383025865; do not bypass or weaken checks.

## Integration and acceptance gates

1. Coordinate shared S3 workflow/source CI corrections with the S3 owner. Consume shared C3 1.6.8 improvements and S3 typography, publisher-font, UI fallback and PSRAM-cache work only after their owner validates them. Keep Picco-specific switch/frontlight adapters. BLE HID stays disabled until shared BLE resource/coexistence validation is complete.
2. Have the shared application owner consume the CBZ normal-view touch correction when appropriate; retain the Picco regression tests and accepted-input/page-ready signals.
3. Treat OTA requirements in `OTA_RECOVERY_ACCEPTANCE.md` as a non-writing design checklist. C3 owns the shared updater and manifest contract. Wrong-device selection must fail closed; never choose the generic `firmware.bin` fallback for Picco.
4. Confirm BOOX-specific stock recovery and a verified app-only install path before any physical install. Preserve every protected stock partition. No update path is enabled.
5. Arrange one consolidated physical acceptance session from `PHYSICAL_ACCEPTANCE_CHECKLIST.md` only after the integrated Folio Nooir candidate is ready and physical testing is explicitly authorized.

No shared Cloud configuration changed. This handoff authorizes no physical flash, protected-partition write, OTA/SD firmware update, stable merge or public release.
