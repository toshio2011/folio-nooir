# Reusable S3-family Cloud environment specification

This is the proposed reproducible Cloud setup reference for X4 Pro and X4 Classic S3 work, with an isolated optional Picco checkout. It does not change or publish the shared Cloud environment configuration. Owner review and publication remain necessary before applying draft changes.

## Current published setup comparison

The bound Cloud configuration draft read during this work is revision 22 and remains based on the S3 install/start instructions pinned to source `8b4d2186`. It provides the secure S3 build baseline: Python 3.12, `pioarduino==6.2.0.post1`, `semantic-version==2.10.0`, system CA certificates with TLS verification enabled, Pro and Classic PlatformIO targets, pinned eink-qemu `0.9.2`, and disposable QEMU XDG paths in the reusable runner/Actions flow. The active environment uses unrestricted egress; a successful narrowed allowlist build has not been demonstrated.

The published Picco experimental branch is separate and has its own `nooir167_picco_exp` firmware and `simulator_nooir167_picco` SDL2 targets. The latest reviewed head is `309f78740b914ed8af192e6058a303566eb196bc`; its validated firmware source is `dd109b4a9a268ee1f6b3e0141a798dc04d82292e`. The five-format SDL2 host run passed, and Actions `47064865830` passed firmware and simulator jobs. Its QEMU evidence is narrower: the exact candidate boots, reaches Home and opens an EPUB, while firmware-guest five-format reading, progress restoration, and changed-setting cold restart remain unproven. Draft PR #4 is still open. The branch has its own pinned Python/PlatformIO/SemVer toolchain and S3 SDK pins. The current S3 Cloud draft does not declare or build that Picco checkout. Keep Picco as a separate branch/checkout with separate PlatformIO outputs until the owner reviews shared boundaries; do not transplant Picco functionality or architecture into this S3 branch.

## Pinned core toolchain

| Component | Required value |
|---|---|
| Python | `3.12.14` |
| PlatformIO Core | `pioarduino==6.2.0.post1` |
| PlatformIO metadata dependency | `semantic-version==2.10.0` |
| Pillow | `11.3.0` for screenshot comparison helpers |
| PlatformIO Espressif32 platform | `55.03.37` |
| Arduino-ESP32 / ESP-IDF | `3.3.7` / `5.5.2` |
| esptool | `5.1.2` |
| Xtensa ESP32-S3 toolchain | `14.2.0+20251107` |
| SDK submodules for the S3 branch | `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047` |
| QEMU firmware machine | eink-qemu `0.9.2`, verified release archive SHA-256 recorded in the existing setup script |

Keep TLS verification enabled and use the system CA bundle. Do not set insecure SSL switches or suppress certificate validation to recover a download.

## Separate device profiles and outputs

Build each device profile explicitly and retain the profile-specific `.pio/build/<environment>` directory:

- X4 Pro: `nooir167_x4pro_ble_exp`.
- X4 Classic: `nooir167_x4classic_ble_exp`.
- Picco, in its own experimental checkout: `nooir167_picco_exp` and `simulator_nooir167_picco`.

Keep Classic button navigation and Pro touch/frontlight definitions separate. Keep each candidate's BIN/ELF, map, memory report, source commit, SDK gitlinks, build log, and manifest together. Never reuse one profile's `firmware.bin` for another target. The S3 board profiles retain the existing partition table and firmware-write safeguards.

## Disposable simulator state

Use the repository's [`scripts/qemu_xdg.py`](../scripts/qemu_xdg.py) from all QEMU and SD-image operations, including GitHub Actions. It provisions and exports `XDG_DATA_HOME`, `XDG_CONFIG_HOME`, and `XDG_CACHE_HOME` under `.cloud/qemu/xdg-data`, `.cloud/qemu/xdg-config`, and `.cloud/qemu/xdg-cache`. Keep generated cards, screenshots, logs, QEMU state, simulator builds, and other outputs under `.cloud`; use separate run directories and names per target. Do not place firmware build inputs in a host simulator output folder.

For Classic SDL2 host simulation, install the branch's declared SDL2/CMake/Xvfb dependencies and use the explicit Classic simulator target. For Picco host simulation, use the Picco branch's own declared SDL2/CMake workflow dependencies and its separate simulator target. Host SDL2 coverage is not firmware QEMU evidence or physical-device validation.

## Network policy review

The current successful build used unrestricted egress. Do not narrow the shared policy until a fresh environment can resolve and compile both S3 targets and the optional separate Picco target under a trial restricted policy. The candidate required endpoints to prove include the two PlatformIO registries (`api.registry.platformio.org`, `api.registry.nm1.platformio.org`), Python package index and file hosts (`pypi.org`, `files.pythonhosted.org`), source hosting and Git LFS (`github.com`, `api.github.com`, `codeload.github.com`, `objects.githubusercontent.com`, and the Git LFS host actually returned for the private archive), plus the exact QEMU release asset host used by its installer. Treat this as a test list, not a validated complete allowlist. Add only observed, build-required domains; preserve HTTPS certificate validation for every endpoint. Do not add broad wildcard domains to work around a failed connection.

## Archive and fresh-session recovery

Keep reviewed source, roadmap, handoff, investigation, manifest, and validation summaries in GitHub. Store large firmware/evidence ZIP payloads in the private centralized Git LFS archive. Before each archive commit, initialize LFS in the archive clone, stage the payload, and require `scripts/verify_git_lfs_staging.py` to confirm the canonical staged pointer and local OID/size. After push, test a fresh checkout with targeted `git lfs pull`, outer SHA-256, archive integrity, and every inner manifest hash. Preserve archive history; reconcile by fetching and fast-forwarding, never force-pushing.

Do not commit private credentials, user data, private local filesystem paths, or local machine identifiers. Share sanitized command records and repository-relative paths. Do not make firmware a public GitHub release.

## Approval boundary

This file records the proposed common specification only. It did not change the shared Cloud draft, published environment, or network policy. Owner approval and publication are required before a shared configuration edit is applied.
