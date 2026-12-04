# Reusable S3-family Cloud environment specification

This is the proposed reproducible Cloud setup reference for X4 Pro and X4 Classic S3 work, with an isolated optional Picco checkout. It does not change or publish the shared Cloud environment configuration. Owner review and publication remain necessary before applying draft changes.

## Current published setup comparison

The active Cloud instance reports its network policy as unrestricted and enforced. The shared configuration was not changed during this milestone; the Cloud instance's base configuration still lacks SDL2 development headers and Xvfb, so Classic host testing used a workspace-local, signature-verified Debian package extraction. The reusable build baseline is Python 3.12, `pioarduino==6.2.0.post1`, `semantic-version==2.10.0`, system CA certificates with TLS verification enabled, Pro and Classic PlatformIO targets, pinned eink-qemu `0.9.2`, and disposable QEMU XDG paths in the reusable runner/Actions flow. A successful narrowed allowlist build has not been demonstrated.

The published Picco experimental branch is separate and has its own `nooir167_picco_exp` firmware and `simulator_nooir167_picco` SDL2 targets. Its read-only branch head is now `8da4f6d2e8db62b67025835ce17e19ad2bc91c76`; its parity record continues to require reuse of validated S3 typography and lists publisher-font rendering plus Picco physical switch/frontlight behavior as pending. The earlier Actions and QEMU evidence remains tied to its own recorded candidate and validation layer. The branch has its own pinned Python/PlatformIO/SemVer toolchain and S3 SDK pins. The current S3 Cloud environment does not declare or build that Picco checkout. Keep Picco as a separate branch/checkout with separate PlatformIO outputs until its owner reviews shared boundaries; do not transplant Picco functionality or architecture into this S3 branch.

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

Keep TLS verification enabled and use the system CA bundle. For the pinned Espressif32 bootstrap under Python venv creation, export `PIO_CA_BUNDLE=/etc/ssl/certs/ca-certificates.crt` and `UV_SYSTEM_CERTS=true` when needed; PlatformIO strict SSL stays enabled. This passes the proxy CA to the nested PlatformIO `penv_setup.py` without changing the pinned package set. Do not set insecure SSL switches or suppress certificate validation to recover a download.

## Separate device profiles and outputs

Build each device profile explicitly and retain the profile-specific `.pio/build/<environment>` directory:

- X4 Pro: `nooir167_x4pro_ble_exp`.
- X4 Classic: `nooir167_x4classic_ble_exp`.
- Picco, in its own experimental checkout: `nooir167_picco_exp` and `simulator_nooir167_picco`.

Keep Classic button navigation and Pro touch/frontlight definitions separate. Keep each candidate's BIN/ELF, map, memory report, source commit, SDK gitlinks, build log, and manifest together. Never reuse one profile's `firmware.bin` for another target. The S3 board profiles retain the existing partition table and firmware-write safeguards.

## Disposable simulator state

Use the repository's [`scripts/qemu_xdg.py`](../scripts/qemu_xdg.py) from all QEMU and SD-image operations, including GitHub Actions. It provisions and exports `XDG_DATA_HOME`, `XDG_CONFIG_HOME`, and `XDG_CACHE_HOME` under `.cloud/qemu/xdg-data`, `.cloud/qemu/xdg-config`, and `.cloud/qemu/xdg-cache`. Keep generated cards, screenshots, logs, QEMU state, simulator builds, and other outputs under `.cloud`; use separate run directories and names per target. Do not place firmware build inputs in a host simulator output folder.

For Classic SDL2 host simulation, the Actions workflow installs the declared SDL2/CMake/Xvfb dependencies and uses the explicit Classic simulator target. The current Cloud user did not have root or SDL2 headers: the verified host run downloaded signed `libsdl2-dev` and `libsdl2-2.0-0` 2.32.4 packages plus `xvfb`/`xserver-common` into `.cloud`, extracted them without a system install, and used a workspace-local `sdl2-config` wrapper and Xvfb. These downloads were verified by APT metadata/signatures and TLS; no persistent or shared environment change was made. Keep such system packages under `.cloud` when root installation is unavailable. For Picco host simulation, use the Picco branch's own declared SDL2/CMake workflow dependencies and its separate simulator target. Host SDL2 coverage is not firmware QEMU evidence or physical-device validation.

## Network policy review

The current successful build used unrestricted egress. Do not narrow the shared policy until a fresh environment can resolve and compile both S3 targets and the optional separate Picco target under a trial restricted policy. The candidate required endpoints to prove include the two PlatformIO registries (`api.registry.platformio.org`, `api.registry.nm1.platformio.org`), Python package index and file hosts (`pypi.org`, `files.pythonhosted.org`), source hosting and Git LFS (`github.com`, `api.github.com`, `codeload.github.com`, `objects.githubusercontent.com`, and the Git LFS host actually returned for the private archive), plus the exact QEMU release asset host used by its installer. Treat this as a test list, not a validated complete allowlist. Add only observed, build-required domains; preserve HTTPS certificate validation for every endpoint. Do not add broad wildcard domains to work around a failed connection.

## Archive and fresh-session recovery

Keep reviewed source, roadmap, handoff, investigation, manifest, and validation summaries in GitHub. Store large firmware/evidence ZIP payloads in the private centralized Git LFS archive. Before each archive commit, initialize LFS in the archive clone, stage the payload, and require `scripts/verify_git_lfs_staging.py` to confirm the canonical staged pointer and local OID/size. After push, test a fresh checkout with targeted `git lfs pull`, outer SHA-256, archive integrity, and every inner manifest hash. Preserve archive history; reconcile by fetching and fast-forwarding, never force-pushing.

Do not commit private credentials, user data, private local filesystem paths, or local machine identifiers. Share sanitized command records and repository-relative paths. Do not make firmware a public GitHub release.

## Approval boundary

This file records the proposed common specification only. It did not change the shared Cloud draft, published environment, or network policy. Owner approval and publication are required before a shared configuration edit is applied.
