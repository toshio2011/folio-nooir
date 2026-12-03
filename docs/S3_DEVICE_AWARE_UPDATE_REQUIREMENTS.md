# S3 device-aware firmware update requirements

Status: requirements investigation only. The shared release manifest and
updater contract remain owned by the C3/1.6.8 workstream. This document does
not define a competing manifest schema or authorize firmware writes.

## Release package selection

The proposed release names are owned by the shared release contract:

| Package | Eligible devices |
| --- | --- |
| `firmware.bin` | X3 and original X4 only |
| `folio-nooir-{version}-x3-x4.bin` | Byte-identical C3 alias |
| `folio-nooir-{version}-x4pro.bin` | X4 Pro only |
| `folio-nooir-{version}-x4c.bin` | X4 Classic only |
| `folio-nooir-{version}-picco.bin` | BOOX Picco only |

S3 must request an explicit X4 Pro or X4 Classic artifact from the shared
contract. It must reject a missing model-specific artifact and must never fall
back to `firmware.bin` or the X3/X4 alias. The running device identity, package
identity, embedded target marker and board/chip family must agree before any
inactive app partition is erased. A mismatch is a hard stop.

## Image, partition and authenticity checks

- Require an authenticated release-manifest signature rooted in a public key
  compiled into the reviewed updater. HTTPS/TLS protects transport; a digest
  alone detects corruption but does not establish publisher authenticity.
- Recompute the selected asset's byte length and SHA-256 after download and
  before installation. Stream the ESP image header, segment bounds, checksum
  and appended SHA validation without trusting metadata alone.
- Require the expected target marker (`NOOIR_FIRMWARE_TARGET=X4PRO` or
  `NOOIR_FIRMWARE_TARGET=X4CLASSIC`) and reject a missing or conflicting marker.
- Require matching chip target, board family, release version and compatible
  partition-layout identity. The current S3 table has two 0x640000-byte OTA
  app slots at 0x10000 and 0x650000; each image must fit the active device's
  verified app slot. Do not enlarge partitions to make an image fit.
- The reviewed `2756113f` table SHA-256 is
  `8eab8ddac3fe3b14ab1f5b3a108b8982ac7a6851d7e3e28d1848d37f9a62d2ed`.
  Future device packages need an explicit compatibility rule if this table
  changes; matching only a human-readable model name is insufficient.

## Installation and recovery behavior

- Check device power state and battery level before download and again before
  installation. The shared updater contract must define the safe threshold and
  charger behavior from validated device-specific battery readings; unknown or
  stale readings fail closed. Do not invent a shared threshold in the S3
  adapter.
- Keep the active app slot untouched. Validate the complete staged image before
  writing the inactive slot, write and verify the inactive slot, then change
  OTA selection metadata as the final installation step.
- A reset or power loss before the OTA metadata switch must leave the active
  slot selected. Interrupted or failed installation must leave recovery able
  to boot the previous image. On first boot, require explicit health
  confirmation and automatic rollback to the old slot when confirmation is
  absent or validation fails.
- Require tested recovery behavior for corrupted image, wrong-model image,
  signature failure, low battery, transfer interruption, inactive-slot write
  failure, reset during metadata update, first-boot crash and failed health
  confirmation.
- User-facing recovery must identify the exact device model and supported
  recovery package. It must never suggest the generic C3 `firmware.bin` for an
  S3 device.

## Current S3 source observations

- `OtaUpdater::checkForUpdate()` and `installUpdate()` return without network
  update for `NOOIR_EXPERIMENTAL_DEVICE_BUILD` or
  `NOOIR_DISABLE_FIRMWARE_FLASHING`. Keep both guards enabled during this
  experimental roadmap.
- SD update validation already checks the ESP image structure and target
  marker, including explicit `DEVICE_MISMATCH` and `FLASHING_DISABLED`
  outcomes. `firmware_flash::flashFromSdPath()` selects the next OTA app slot,
  validates before erase, writes the slot, then switches `otadata`.
- `ota_boot::switchTo()` writes a new `ESP_OTA_IMG_NEW` selection record to the
  other `otadata` sector, preserving the previous record until then. Its
  two-slot arithmetic matches the current partition table.
- Source inspection found no app-side `esp_ota_mark_app_valid_cancel_rollback`
  health-confirmation call. The build's bootloader rollback configuration was
  not established from the checked-in defaults. Therefore automatic first-boot
  rollback is **not yet proven** and is a release blocker until the shared
  updater owner confirms the bootloader configuration and validates rollback.
- The current release parser looks for a generic `firmware.bin` asset. S3's
  experimental OTA guard prevents this path from being used on Pro/Classic;
  the future model-specific asset selection belongs in the C3-owned shared
  contract and must be reviewed before enabling S3 updates.
- `scripts/export_experimental_firmware.py` records exact device identity,
  partition hash/slot bound, source and SDK revisions, target marker and
  `flash_performed=false`. Existing S3 upload guards reject hardware-writing
  PlatformIO targets. These safeguards remain enabled.

## Non-writing validation gate

Before any separately reviewed enablement, host tests and an emulator/mock
must prove that Pro accepts only Pro, Classic accepts only Classic, both reject
the generic C3 asset, malformed or unauthenticated manifests fail closed,
image corruption is caught before writes, app-size/layout mismatches fail,
and every injected interruption leaves the previous slot bootable. Use a
mocked partition writer that records zero writes on rejection. Firmware QEMU
may test boot-selection behavior on disposable virtual flash. No physical
flashing is part of this requirements milestone.
