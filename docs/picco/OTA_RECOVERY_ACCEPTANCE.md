# Picco OTA and recovery acceptance requirements

This is a non-writing design and simulation checklist. The shared C3 updater and manifest contract are owned by the C3 workstream. Do not implement a Picco updater independently, and do not enable OTA or SD firmware-update paths in this branch.

## Unified package contract

The release set is expected to contain:

| Filename | Target |
| --- | --- |
| `firmware.bin` | Legacy X3/original X4 only |
| `folio-nooir-{version}-x3-x4.bin` | Identical C3 firmware for manual download |
| `folio-nooir-{version}-x4pro.bin` | X4 Pro |
| `folio-nooir-{version}-x4c.bin` | X4 Classic |
| `folio-nooir-{version}-picco.bin` | BOOX Picco |
| `manifest.json` | Device-aware package metadata and policy |
| `SHA256SUMS.txt` | Exact payload checksums |

Picco selection must be an explicit exact target match. Never fall back to the generic `firmware.bin`, another board's package, or a filename-only match. Missing, ambiguous, stale, or unknown identity must fail closed and leave the installed image untouched.

## Device, partition and authenticity requirements

- Bind the update target to trusted hardware identity: exact BOOX model/board and silicon family, with identity sourced from a trusted board capability or immutable device data where available. Reject simulator identity, user-editable settings, and a generic ESP32-S3 identification as sufficient proof of Picco.
- Require manifest target, board revision range, chip, firmware version, image role and partition-layout identifier/hash to match the device. Validate the app slot offset and size before accepting the candidate. The current experimental profile uses `partitions_picco.csv`, app slot offset 917,504 and size 15,138,816 bytes; treat these as candidate facts, not a proven BOOX stock updater contract.
- Verify the payload SHA-256 against both manifest and `SHA256SUMS.txt`, then verify a signed manifest using a pinned release key and supported signature algorithm. TLS certificate verification must remain enabled for downloads. A checksum alone does not authenticate a release.
- Ensure signed metadata binds the target identity, version, payload digest, size and partition/layout. Reject rollback to a disallowed version when rollback policy exists; do not assume a monotonic counter until its Picco storage semantics are validated.
- Treat the current image as app-only. Never include or write bootloader, partition table, NVS, OTA metadata, safeboot, SPIFFS, coredump or other protected stock ranges. App-slot compatibility and bootloader acceptance require verified BOOX evidence.

## Installation safety and recovery questions

- Establish from BOOX documentation or a verified device procedure whether Picco accepts app-only images and how stock restoration works. The model-specific `.upx` updater guidance does not establish either fact.
- Determine whether update writes can use an inactive app slot and whether boot selection/rollback is supported by the stock partition map. If not proven, do not infer that a generic ESP32 OTA flow is safe.
- Require adequate battery reserve, stable charging policy, thermal limits and user-visible install state before any future update. Do not start below the agreed safe threshold or when battery state is unknown. Avoid update during USB/SD ownership conflicts.
- Simulate power loss at every stage: download, signature/hash verification, erase, write, verify, boot selection, first boot and rollback. Model short writes, corrupt blocks, wrong partition, stale metadata and reboot loops. Validate that the previous bootable image remains recoverable.
- Keep existing firmware identity checks and write guards intact. Current validation is mock-only; no OTA/SD image-writing entry point may be enabled as part of these preparations.

## Required non-writing test matrix

Before a future updater integration can be reviewed, use mocks/fakes to prove:

1. Picco selects only `folio-nooir-{version}-picco.bin`; legacy, C3 and other S3 names are rejected.
2. Wrong board, unknown identity, unsupported revision, mismatched partition layout, oversized image, bad digest, bad signature and expired/invalid metadata all fail before any write callback.
3. TLS verification failure aborts the download. Redirects and manifest/payload substitution cannot change the signed target or digest.
4. Every interruption stage produces the expected recoverable state; a failed final verification never marks an image bootable.
5. Low/unknown battery, charging changes and active USB/SD ownership block or defer installation.
6. Test doubles record zero protected-partition writes and zero physical/OTA/SD update operations.

The matrix is preparation only; no update is authorized by this document. The C3 owner must publish the shared manifest and updater contract before Picco integration proceeds.

## Public BOOX guidance reviewed — 2026-12-05

BOOX's general firmware article describes cloud and local model-specific firmware updates through **Settings > System Updates**, and warns that a wrong model package can leave a device unbootable. It does not establish that Picco accepts an app-only ESP image, document Picco stock-partition compatibility, or provide a Picco stock-restoration/rollback procedure: [BOOX firmware update guidance](https://help.boox.com/41d97/bc731/2291e).

The official Picco product listing identifies the OS as “N/A” and lists its bundled applications, but it does not publish an app-only installation or recovery procedure: [official Picco product listing](https://shop.boox.com/collections/all-products).

Accordingly, app-only installation, bootloader acceptance, protected-partition preservation, stock restoration and rollback remain **unverified**. Obtain a Picco-specific procedure from BOOX and verify the read-only partition layout on the physical unit before any installation is considered. This public-source review does not authorize firmware writing.
