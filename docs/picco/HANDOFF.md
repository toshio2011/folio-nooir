# Picco foundation handoff

## Current progress report — 2026-12-05

- **Task/phase:** BOOX Picco owner work for Folio Nooir 1.6.8; focused font
  harness correction and device-boundary documentation, followed by lifecycle
  regressions. PR #4 remains draft.
- **Completed:** Corrected publisher-font smoke has passed in Actions run
  `47476466805`; semantic fixture uses the authoritative legacy settings
  shape. New host checks require the firmware validation marker, reject
  default-settings fallback, and check family selection, native loading and
  rendered pages. Seven focused Python tests and `py_compile` pass.
- **Ongoing:** Independent TTF/CFF endurance in run `47476466805` is still
  running. Picco-specific board/capability ownership is inventoried in
  [`DEVICE_ADAPTER_INVENTORY_2026-12-05.md`](DEVICE_ADAPTER_INVENTORY_2026-12-05.md).
- **Unpublished changes:** The inventory, semantic-settings assertion helper
  and its tests are local and not yet pushed. Pro/Classic failure evidence is
  retained at `/workspace/scratch/s3-sdl2-failure-474771/` with verified
  SHA-256 `157f05e541a47201dc88b1b7a9ea5e4af088bd23a4ab91a1ad8431e346be6202`.
- **SDL2 blocker/remedy:** Run `47477163819` failed Pro and Classic before
  Reader entry. Logs stop at `Boot`. The accepted S3 simulator pin
  `4c78f3ff51b5b1e5d2f69f595dba79bc159c4c1f` does not implement `WAIT` input
  events; the new harness tokens were ignored and timed keys ran before
  startup. The local branch now points the Pro/Classic host simulator at
  `20ded4de6e6573f03b53f60b88e08b4c1059ce4d`, already used by Picco and
  verified to implement `WAIT`. Pro/Classic readiness now accepts either
  shared Home activity. Focused SDL2 Actions validation is pending; no
  production firmware behavior changed.
- **Workspace:** Only generated Python bytecode caches were removed from
  `/workspace/scratch/picco-pio`: 836 files / 11,359,113 bytes. Pinned
  toolchains and packages remain intact; free workspace is about 1.06 GB.
  Firmware builds and QEMU remain Actions-first.
- **Dependencies:** C3's shared publisher-font discovery contract on
  `codex/nooir-1.6.8-unified-integration` owns family IDs and per-book
  persistence. The current integration branch contains the C3 application
  work; the Picco/S3 hardware adapter remains in this port until S3 lands its
  shared implementation. Do not create a parallel reader, parser or settings
  model.
- **Next:** Finish the current TTF/CFF run; publish this checkpoint with the
  focused host results; validate the updated Pro/Classic simulator pin; then
  continue Picco Reader, SD/USB, sleep/wake, display,
  touch, tilt, frontlight and common-feature integration.
- **Approval:** None requested. Physical flash/update, partition writes,
  stable merge and public release remain disabled.

## Unified integration boundary — 2026-12-05

The Picco-specific board and capability inventory is documented in
[`DEVICE_ADAPTER_INVENTORY_2026-12-05.md`](DEVICE_ADAPTER_INVENTORY_2026-12-05.md).
It maps reusable C3/S3 Reader, renderer, font-provider and resource-store
contracts separately from Picco's SDMMC, PSRAM, touch, tilt, GPIO6,
frontlight, charging, power and protected partition requirements. The shared
1.6.8 publisher-font discovery interface on
`codex/nooir-1.6.8-unified-integration` is the authority for family IDs and
the later per-book chooser; no Picco parser or competing settings model is
being added.

## Latest reusable S3 adapter update — 2026-12-04

Picco's development branch now includes the S3-owned `S3NativeFontSource` streamed read-only font adapter at commit `678d6438`; exact build checkout `8db9dade137cd62268a500cd869f64f50b606d77`. The `nooir167_picco_exp` profile compiled with SDK gitlinks `958720659ea289ae325e83db20049d0ea844800d` / `4d01f71ec5f322987cad4a309684ae2f6f6dc047`; BIN SHA-256 is `5c3d30c2a4fbeee02fddb8d2e493918c43b6347bde78770c93d10900b5110321`, with matching ELF/map hashes in [`VALIDATION_STREAMED_FONT_SOURCE_2026-12-04.md`](VALIDATION_STREAMED_FONT_SOURCE_2026-12-04.md). This is compilation only, not Picco runtime rendering evidence. The adapter provides an owned resource seam but does not add a publisher-font parser/catalog or preferences model; wait for C3's validated provider. No flash or recovery operation was performed. The existing PR #4 remains draft.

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
- Dedicated Picco Actions run [47225544072](https://github.com/toshio2011/folio-nooir/actions/runs/47225544072) passed firmware identity/write guards and five-format SDL2 lifecycle checks at source `e6126b712a1b7cdc1df1d8deda34d9f3ca89bc8a`; its BIN/ELF identity is distinct from the QEMU-tested pair. Generic CI run [47225543995](https://github.com/toshio2011/folio-nooir/actions/runs/47225543995) passed the default/sticky firmware build and artifact upload plus all 734 CTest cases. It verified profile-isolated destinations, duplicate identical-copy idempotence and strict differing-byte overwrite refusal; focused artifact tests cover C3/default, Pro, Classic and Picco (10/10). The artifact retains the legacy name `firmware.bin`; its BIN SHA-256 is `16bd15ef8701b3b8d83167b8de0cd911dc1a7d4a72991c4167e981910d4eb3e7` and its artifact ZIP SHA-256 is `f6d6c81ec6cf6e415006f701033023b641f379d1fe54b9fd3c16e7c1a941a0a1`. Strict cppcheck (1 high, 3 medium, 701 low) and full-tree clang-format still fail on inherited shared-source findings; see `STATIC_ANALYSIS_2026-12-03.md`. No gate was suppressed or weakened.


- The partial longer-run bundle is preserved at `folio-nooir/s3/validation/2026-12-04-picco-qemu-long-stress-partial/evidence.zip` (2,304,445 bytes; SHA-256/LFS OID `34aa864d1151b080a42133ca427f73e465845695a672c6a3b81e60b4ab46829c`). Fresh-clone retrieval at `037c0f1bf214efadfa896081022565818be2f091` passed the outer checksum, ZIP integrity and all 215 embedded hashes.
- The same QEMU BIN/ELF pair completed a longer 30-session-script attempt with 69 Reader-entry and 68 Reader-exit log events across 51 heap snapshots, 267 panel refreshes and 269 screen updates. It failed at scripted step 322 because the XTC exit swipe did not produce the expected exit within 30 seconds; the guest remained in XtcReader and reported no abort/Guru Meditation. This is partial stress evidence, not a 30-session pass. QEMU emitted repeated ADC calibration/eFuse warnings; these are emulator limitations.
- Archive write access was verified by pushing Git and LFS payloads normally. The C3 archival workflow [47233307911](https://github.com/toshio2011/nooir-artifact-archive/actions/runs/47233307911) confirmed `FOLIO_NOOIR_ARTIFACT_READ_TOKEN` through its credential preflight, source checkout and Actions artifact downloads, then completed fresh-clone LFS retrieval and verification. Archive recovery is recorded at `3fb2551c0f2aa17705af629d8009d82109d20e0a`; bundle SHA-256/LFS OID `62d2ab0d4aca2c5fe097ab57eb321a13720921ddc61974e3aaf5ecdcc4b43db0` matches `bundle.sha256`. The generic CI artifact is also archived and fresh-clone verified.

## Integration and acceptance gates

1. Coordinate the shared workflow fixes and remaining cppcheck/clang-format cleanup with the S3 owner. Consume shared C3 1.6.8 improvements and S3 typography, publisher-font, UI fallback and PSRAM-cache work only after their owner validates them. Keep Picco-specific switch/frontlight adapters. BLE HID stays disabled until shared BLE resource/coexistence validation is complete.
2. Have the shared application owner consume the CBZ normal-view touch correction when appropriate; retain the Picco regression tests and accepted-input/page-ready signals.
3. Treat OTA requirements in `OTA_RECOVERY_ACCEPTANCE.md` as a non-writing design checklist. C3 owns the shared updater and manifest contract. Wrong-device selection must fail closed; never choose the generic `firmware.bin` fallback for Picco.
4. Confirm BOOX-specific stock recovery and a verified app-only install path before any physical install. Preserve every protected stock partition. No update path is enabled.
5. Arrange one consolidated physical acceptance session from `PHYSICAL_ACCEPTANCE_CHECKLIST.md` only after the integrated Folio Nooir candidate is ready and physical testing is explicitly authorized.

No shared Cloud configuration changed. This handoff authorizes no physical flash, protected-partition write, OTA/SD firmware update, stable merge or public release.

## Picco tilt and GPIO6 input update

- CrossInk `d53849e1` confirms gyro-based page turning, orientation mapping, neutral rearm/cooldown, and reader-scoped sensor wake. Nooir now keeps the IMU asleep outside Reader, rejects accelerometer-only parts, and has deterministic mocked tests added for all four orientations, one-shot delivery, neutral rearm and sleep/wake; CI execution is pending.
- Picco settings now persist GPIO6 function-switch assignment: Off, Frontlight (default), Dark Mode, Touch Reader Controls, or Tilt Page Turn. The FreeInk SDK supplies the debounced state; the boot position is ignored as a baseline. Existing touch zones and physical-button routes remain in the common Reader dispatch.
- The QEMU model exposes QMI8658 identity only, with no gyro injection or GPIO6 control. Host mocks cover the software policy; physical axis calibration, repeated physical gestures, switch debounce, touch/button/tilt simultaneity and sleep/wake remain in the consolidated acceptance session. CrossInk's selectable tilt axis and sensitivity presets are deferred for Classic S3 owner coordination.
- Extended QEMU attempt at the exact existing BIN/ELF identity completed four full five-format loops and entered the fifth: 22 Reader entries, 21 exits, 285 panel refreshes, no guest crash. The fifth XTC exit swipe did not leave Reader. This remains partial evidence and does not replace the earlier clean 15-session pass.

## Latest cross-device evidence

- Generic Actions run 47233964119 passed the default/sticky firmware build and 734 host tests; strict cppcheck and clang-format remain failures on the classified shared-code findings. The generic artifact and Picco run 47233964142 are archived together at `folio-nooir/cross-device/validation/2026-12-04-actions-47233964119/`, outer SHA-256/LFS OID `b6440bb847abe91ac8e2e04ec2ab843ea274c7693e2fd13a7d4e77b2fd27c6d0`. Fresh-clone retrieval at `810716c28ba51a240b72c94fbe80cffd9616f99e` passed.
- Picco Actions run [47238571350](https://github.com/toshio2011/folio-nooir/actions/runs/47238571350) passed firmware and SDL2 at source `cf9e304cc8102ff499a161828fd7371bd8b53a5b`. BIN SHA-256 `d42adf376f64114171c0230270e6e5400bef59698ae6a2ea4f643e4f1a2b9be7`, ELF `5b27690a00acb306dc8cf0b4590df4423023b4fccefb1fc782e4fbaa36f989b2`, and MAP `f91b749fa525de8894ad04202b72fe7f89b1871cc43921d3e62563d34c4d2237` were rehashed from the uploaded artifact. They remain distinct from QEMU identity.
- Exact Actions artifacts are in `folio-nooir/s3/validation/2026-12-04-picco-actions-47238571350/evidence.zip`, 47,184,897 bytes, SHA-256/LFS OID `b87027c3475fbd7f5a1b55cbf05f1f766dd02ce3d4dfdc49fae2de16a89bb3c6`. Fresh-clone LFS retrieval passed at archive commit `e076712d2a21b42eb242b13e53412391205c33cd`. The current archive tree uses the corrected LFS pointer at `3fda72ea3fbc1805e649e87783b42389280383a1`; the initial normal Git blob remains in immutable history.


## CrossInk input comparison and 2026-12-04 follow-up

- The pinned CrossInk Picco notes (`d53849e1c620b7d600d9fe02b544fdf1534d4f51`) confirm gyro page turns, persisted switch assignment, Reader-scoped gyro wake, orientation mapping, 300 ms startup stabilization, neutral rearm and 600 ms cooldown. Picco's deterministic mocked test target passed host CTest in generic run `47251865956` after the test target explicitly selected the Picco profile macro.
- CrossInk also has a Reader-wide touchscreen lock and in-book swipe-down/frontlight-panel and swipe-up/Reader-menu shortcuts. Nooir currently exposes narrower Reader touch controls plus top-edge menu, edge back/Home and physical button routes. This shared-app gap was reported in PR #4 comment `7399028273` for a common application/S3-owned implementation; it is not represented as full CrossInk touch parity.
- The 25-session-script QEMU attempt is partial: 20 sessions completed across four full five-format loops; the fifth XTC exit wait timed out at step 341. The exact guest BIN/ELF identity is unchanged, with 22 Reader entries, 21 exits, 285 panel refreshes, 287 screen updates and no guest crash. Its 320,727-byte bundle (SHA-256/LFS OID `ee75c5595e666d4acacc01b84403cde719c68741f8d199a6834af3a98b1c6595`) was retrieved from a fresh depth-one clone; the outer hash, ZIP and all 71 inner hashes passed. Archive payload commit `8330292cb26094ceddfad37ace1310bae5ffe683` remains an ancestor of the latest archive main.
- Generic run `47247673356` exposed that `hasGyroscope()` exists only in the Picco S3 SDK profile. Commit `2e3e299f4df421182adfb068b4b32fdcafebb6ec` now guards the Picco-only capability query; commit `ff40e4075e8ed726594629b7277004e114e9d972` makes the deterministic host test compile as Picco. Generic follow-up run `47251865956` passed firmware build and host CTest; dedicated Picco run `47251865953` and docs-triggered Picco run `47252894123` passed firmware and SDL2 Reader lifecycle checks. Docs-triggered generic run `47252894129` passed host CTest; its firmware build was still in progress at this handoff update. Strict cppcheck/clang-format jobs continue to report inherited shared-source findings without suppressions or broad reformatting.


## Superseding validation and integration update — 2026-12-04

- The latest source checkpoint is `1cfe07b43b1aa79d53a596e86c4d6aca0ae8c755`. The shared C3 Reader touch policy is integrated; the older “touch gap” statements above describe historical checkpoints and are superseded. Picco's GPIO6 assignments, frontlight adapter and tilt path remain device-owned. See `VALIDATION_TOUCH_POLICY_2026-12-04.md` and `PARITY.md` for exact results.
- [Picco Actions run 47281944547](https://github.com/toshio2011/folio-nooir/actions/runs/47281944547) passed all six Pro, Classic and Picco firmware/SDL2 jobs. Its QEMU test passed 15 Reader sessions across five formats and 30 distinct button/touch capture pairs; repeated XTC/XTCH exits completed. The Picco BIN, manifest, ELF, MAP and full evidence are preserved in Actions artifact `15817900674` (52,200,771 bytes, digest `43cd05cb70411cbc009ade9735790abd6b1e968cc456924488ce1110be1a1e44`). Generic run `47281944645` passed firmware build and 748 host tests; cppcheck/clang-format remain strict failures on inherited shared findings.
- Picco's partition file is retail-derived: its SPIFFS region is 512 KiB. Do not assume this is verified on the physical unit or large enough for the C3 3.375 MiB language-asset cache. The integration target is C3's shared bounded catalog/package/cache design using SD-backed storage and PSRAM snapshots on Picco, with bundled-language offline fallback. No partition map change or flash-cache write is authorized. Build isolated install/offline and USB/SD arbitration tests before claiming adoption.
- S3 publisher-font selection/rendering remains coordinated with the S3 owner. Preserve Picco native-font, PSRAM and hardware adapters when taking the shared app contract. BLE HID remains disabled pending shared resource/coexistence evidence.
- The physical checklist now includes read-only partition inventory/hash comparison and BOOX stock-recovery verification. The 14.44 MiB app-slot number is an upstream retail-derived configuration value, not a measurement of this unit.

## 2026-12-04 shared resources and native-font continuation

- Integrated the C3 shared external language/hyphenation resource architecture from source commit `0637298e3327a220d53c096f90d20993dfe4d904`: bounded catalog and companion-index parsers, flash/SD cache adapters, language cache, hyphenation pack, shared settings keys and activity wiring. Picco keeps its partition table unchanged; the runtime path selects SD storage with bounded RAM/PSRAM snapshots where the C3 implementation detects the small-flash profile. The generic SD adapter flushes before close and retains close as the final persistence boundary on this S3 HAL.
- Generic CI at `f8c634a` compiled the host suite and passed **780/780 CTest cases**, including malformed/truncated catalog and index inputs, contract/hash/path validation, cache read-session ownership, SD storage failures and no-PSRAM fallback. The same run found one imported low-severity cppcheck const-correctness finding; it is corrected at `c343897a` and the corrected-source Actions rerun is pending. Strict cppcheck and repository-wide clang-format remain separate inherited gates; no suppressions or broad formatting changes were made.
- A Picco-only QEMU runner now tests **33 EPUB Reader entries per font family** against one BIN/ELF from the same Picco build: DejaVuSans TTF and OpenDyslexic CFF/OTF. It captures exact BIN/ELF/font/book/QEMU identities, cache counters and heap snapshots. Actions validation is pending; until it completes, this is a configured test, not a pass. Emulator counters describe the QEMU model only.
- S3's random-access `S3NativeFontSource` boundary at `dfb7fb3` is under review for the future shared publisher-font provider; Picco continues using its already validated native-font renderer and bounded glyph cache. No second EPUB parser or settings model was added. C3/S3 publisher-font provider completion remains a consumption gate.
- External-resource install/migration/fallback and malformed-resource paths have host coverage; real SD removal, USB mass-storage handoff, PSRAM ceilings, PSRAM pressure, Wi-Fi/BLE coexistence and RTC/frontlight/charging/sleep behavior still require target-specific QEMU simulation or physical acceptance. No physical flash or stock-partition change occurred.
