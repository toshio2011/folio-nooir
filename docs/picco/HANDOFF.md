# Picco foundation handoff

## Source and build candidate

- Branch: `codex/nooir-picco-foundation-20261203`.
- Latest fully validated implementation head: `65d9904ee0ee8fe3cbdee73bad521100f425e896`.
- The firmware image was built from clean source commit `0935d94c6447a32aa133dd08049b65c7d5cddc89`; later commits changed the validation workflow and SDL2 smoke runner only.
- Firmware profile: `nooir167_picco_exp`; host profile: `simulator_nooir167_picco`.
- Both S3 SDK gitlinks match the established Cloud build pins.

## Validation status

- Exact local Cloud build succeeded for the ESP32-S3 Picco firmware and SDL2 host executable. Firmware package pins: pioarduino 6.2.0.post1, platform 55.03.37, Arduino-ESP32 3.3.7, ESP-IDF package 5.5.0+sha.87912cd291, esptool 5.1.2 and Xtensa 14.2.0+20251107.
- The app-only candidate is 5,938,992 bytes, SHA-256 `a700f8d452c85cedf96138aa50ae2cb4844fd8a6291590c4609105b88bb4b6dc`. The manifest confirms ESP32-S3, PICCO marker, source commit, `is_for_flashing=false`, `flash_performed=false` and physical validation pending.
- Image inspection confirms valid ESP32-S3 image/checksum/hash and PICCO project metadata. The Nooir upload, erase, OTA and SD update paths are guarded/disabled for this profile.
- FreeInk SDK host tests passed for input, touch, battery/charger model and frontlight behavior. Test-only GPIO stubbing was confined to a scratch clone of the pinned SDK.
- QEMU 0.9.3's Picco machine booted the Nooir application through Home and Library. QEMU memory, logs and captures are useful guest-startup evidence, not physical-board or full reader validation.
- SDL2 exercises the application and logical input; it is not execution of the ESP32 firmware. Local checks passed Reader entry, physical page movement, exit and reopen for EPUB, TXT, XTC, XTCH and CBZ. Touch screenshot deltas appeared in four formats; the CBZ touch capture remained unchanged and is inconclusive.
- GitHub Actions run [47055861189](https://github.com/toshio2011/folio-nooir/actions/runs/47055861189) passed both clean Ubuntu 24.04 jobs: firmware identity/write-guard checks, Picco firmware build and binary verification; plus simulator build, frontlight startup persistence and five-format Reader lifecycle.
- The current source head updates this handoff only; its clean-runner validation is recorded separately in the branch Actions status.

## Remaining owner and device gates

1. Review the proposed common Cloud environment package spec in `CLOUD_ENVIRONMENT.md`; no shared environment configuration was changed.
2. Review the isolated Picco branch and draft PR before any merge into the S3 development line.
3. Confirm firmware export and upload guards in owner review. Keep OTA, SD-card update, and recovery-image paths off.
4. Verify stock restoration and the documented app-only installation flow with BOOX-specific evidence before any physical install. The stock partition map alone does not establish recovery.
5. Perform board-by-board checks for panel and touch orientation, frontlight retention, USB/SD arbitration, charger behavior, wake/sleep, memory and thermal/power behavior only under a separately authorized physical-validation session.
6. A sanitized checkpoint is stored in the existing private LFS archive at `folio-nooir/s3/checkpoints/2026-12-03-0935d94c/`. Fresh-clone retrieval, outer checksum, ZIP integrity and all 52 inner hashes passed. Do not expose firmware through public Actions artifacts or a public release.

This handoff does not authorize flashing, a stable merge or a public firmware release.
