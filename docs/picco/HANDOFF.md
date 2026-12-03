# Picco foundation handoff

## Source and candidate

- Branch: `codex/nooir-picco-foundation-20261203`.
- Draft PR: [#4](https://github.com/toshio2011/folio-nooir/pull/4); keep it draft.
- Common pinned S3 firmware profile: `nooir167_picco_exp`; simulator profile: `simulator_nooir167_picco`.
- `NooirDeviceIdentity` now reports Picco and Device Info names BOOX Picco. Source change is committed at `0b3571f61f4665f13ce646b29d95baad1d262721`. The tested BIN was emitted before commit from base `d42b6ebc6a92d1dae8c15c2dbbac358d38d00526` plus the exact production-source patch later committed; the manifest records this dirty working tree. The exact patch and build record are preserved in the QEMU evidence bundle.
- Final identity-corrected app image is 5,939,104 bytes, SHA-256 `0da5102608fa9ef0c9d41085af5d6165dbeddc92812687589511c7323fafb834`; paired ELF is 97,027,344 bytes, SHA-256 `23dbfe3f992a397ccf4411c27a5fe03a4d71f5037b639a7199c768f362f4568d`. This is experimental, app-only, marked not for flashing. It uses the Picco partition table and leaves OTA/SD firmware update guards active. No flash was performed.
- The preceding CBZ-corrected candidate at `0fd524b0` is 5,939,168 bytes (SHA-256 `7d1c3d865e57b0d7cdfab015b2c93c0eac64b740814b6d4ebf6716497955d7cc`); the earlier 5,938,992-byte image at `0935d94c` (SHA-256 `a700f8d452c85cedf96138aa50ae2cb4844fd8a6291590c4609105b88bb4b6dc`) is a distinct older build. The validation report reconciles both and the exact ELF hashes.

## Validation status

- Picco build: 93,216 bytes static RAM; the app slot is 15,138,816 bytes. Build and guest outputs remain isolated from Pro and Classic.
- Corrected final image plus matching ELF passed QEMU boot with `Hardware detect: Picco`, five-format Reader entry, button and touch page turns with distinct captures, EPUB position restore across reset, settings save/reload across cold boot, rotation persistence, three repeated modeled power sleep/wake cycles, and 15 Reader sessions (three passes through five formats) without crash or abort.
- QEMU memory, timing, refresh, charge and power data are modeled observations, not hardware measurements. The 44,591,301-byte evidence bundle is in the private archive at `folio-nooir/s3/validation/2026-12-03-picco-qemu-final-identity/`, LFS SHA-256 `c68c9daa099735248e50f3e31c705d267f83db07b76ede52b08db3606a909a61`; fresh-clone retrieval at `c92b1c1` passed outer SHA-256, ZIP integrity and 194 embedded hashes. See `VALIDATION_2026-12-03.md` for exact traces, render/heap figures, limitations and archive reconciliation.
- FreeInk SDK host-mocked tests previously passed for Picco switch, TMA525C touch initialization, dual-channel frontlight policy, battery/charger model, USB MSC and SD handoff/recovery, and RTC/PMIC fallback. They do not validate electrical or physical device behavior.
- The Picco identity gtest targets passed (2/2), covering firmware and simulator board defines; full CTest configure passed with pinned PlatformIO dependencies available. CMake 4.5.1 and Ninja 1.13.2 were installed temporarily under `/tmp` for this host-only check; no shared Cloud configuration changed. The workspace could not fit the full CTest build alongside the preserved SDK/toolchain and evidence. FreeInk SDK host-mocked tests also passed for switch, touch initialization, frontlight, battery/charger, USB MSC, SD handoff/recovery and RTC/PMIC fallback.
- Dedicated Picco Actions run [47210573631](https://github.com/toshio2011/folio-nooir/actions/runs/47210573631) passed both firmware and simulator jobs, including the five-format Reader lifecycle run. Its 5,939,104-byte firmware hash and matching ELF hash are recorded in `VALIDATION_2026-12-03.md`; the Actions artifacts are preserved at archive commit `ebc790f`. Draft-branch changes isolate default/sticky firmware copies per profile and install pinned PlatformIO/default dependencies in generic host tests; focused artifact regression tests pass 8/8. The available Actions lookup did not return a new generic `CI (build)` result for that head, so those two workflow fixes still need that job's execution. Strict cppcheck and clang-format remain unchanged and require shared-source owner coordination. PR comment 7383025865 records the handoff; do not bypass or weaken checks.

## Integration and acceptance gates

1. Coordinate the shared workflow fixes and remaining cppcheck/clang-format cleanup with the S3 owner. Consume shared C3 1.6.8 improvements and S3 typography, publisher-font, UI fallback and PSRAM-cache work only after their owner validates them. Keep Picco-specific switch/frontlight adapters. BLE HID stays disabled until shared BLE resource/coexistence validation is complete.
2. Have the shared application owner consume the CBZ normal-view touch correction when appropriate; retain the Picco regression tests and accepted-input/page-ready signals.
3. Treat OTA requirements in `OTA_RECOVERY_ACCEPTANCE.md` as a non-writing design checklist. C3 owns the shared updater and manifest contract. Wrong-device selection must fail closed; never choose the generic `firmware.bin` fallback for Picco.
4. Confirm BOOX-specific stock recovery and a verified app-only install path before any physical install. Preserve every protected stock partition. No update path is enabled.
5. Arrange one consolidated physical acceptance session from `PHYSICAL_ACCEPTANCE_CHECKLIST.md` only after the integrated Folio Nooir candidate is ready and physical testing is explicitly authorized.

No shared Cloud configuration changed. This handoff authorizes no physical flash, protected-partition write, OTA/SD firmware update, stable merge or public release.
