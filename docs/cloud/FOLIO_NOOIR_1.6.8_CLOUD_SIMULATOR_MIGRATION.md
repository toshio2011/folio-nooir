# Folio Nooir 1.6.8 cloud simulator migration

**Updated:** 2026-12-03  
**Owner:** Folio Nooir C3 / 1.6.8 shared application workstream

## What each validation mode proves

- **Native SDL2 simulator:** builds shared Nooir application/activity code for a Linux host HAL. It is not the ESP32-C3 firmware binary.
- **C3 QEMU:** executes the compiled ESP32-C3 firmware through X4 hardware discovery. The current model does not emulate Nooir's e-ink panel, BLE, Wi-Fi, or complete interactive UI.
- **Physical device:** not performed. No firmware image in this record was flashed.

## Linux headless simulator

The pinned dependency is CrossPoint Simulator 2b5806df5fbf07389c182540faa7efcf0b2c5b44 from crosspoint-reader/crosspoint-simulator. The two PlatformIO profiles are **simulator_x4** (480×800) and **simulator_x3** (528×792). CI uses Ubuntu 24.04, Python 3.12.10, pioarduino Core 6.1.19, SDL2, Xvfb, xdotool, ImageMagick and Tesseract. The implementation and entry points are:

- Workflow: .github/workflows/folio-nooir-1.6.8-cloud-simulator.yml
- Smoke runner: scripts/cloud/run_native_simulator_smoke.sh
- Synthetic fixtures: scripts/cloud/create_simulator_fixtures.py
- Library focus check: scripts/cloud/detect_simulator_library_selection.py
- Host shims: simulator_compat/ and scripts/simulator_*.py

The runner creates an isolated virtual SD and redistributable EPUB, TXT, CBZ, XTC and XTCH books. It launches each native profile under Xvfb, sends button input, captures screenshots, runs OCR and image-difference checks, and samples process RSS. It asserts Home → Library → each Reader format → Home → Settings; page 1/page 2/back navigation and restored page content; Bookish shelf rendering; Reader settings navigation; EPUB font-size, Dark Mode, and independent top/bottom status bars. On X3 it also injects tilt input. Page-restore body comparisons allow at most 0.5% differing pixels to tolerate partial-refresh residue. These are within-run host assertions, not approved cross-run golden images or e-ink refresh acceptance.

### Latest simulator evidence

The status-bar option fix is at code commit `17bc01b2855987d81bf96f304e2faef5424afd50`. Simulator run [47084608816](https://github.com/toshio2011/folio-nooir/actions/runs/47084608816) passed both native profiles and five synthetic formats. Its first screenshot checksum list contained absolute runner paths; the screenshots and assertions were intact, but that manifest could not be checked after extracting elsewhere.

Simulator packaging fix `89d9ecb51a6153ac459c35161467117b1646dd27` writes relative screenshot paths and runs `sha256sum --check` before upload. Follow-up run [47086844035](https://github.com/toshio2011/folio-nooir/actions/runs/47086844035) passed both profiles and produced portable, re-verifiable evidence. Artifact `15710196317` is 1,286,510 bytes; its downloaded ZIP SHA-256 `a2ea474d8a4224b7105e7c845b863ddd5729e23b276c61e2f7fbb2ec9337314b` matches GitHub's artifact digest.

| Profile | Assertions | Screenshots | Navigation events | Within-run screen comparisons | Startup | Peak host RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| X3 | 71 | 59 | 64 | 41 | 545 ms | 129,192 KiB |
| Original X4 | 68 | 57 | 62 | 39 | 1,846 ms | 136,572 KiB |

All 116 screenshot files passed their relative-path checksum manifests after download. Coverage includes Home, Library, Reader, Settings, EPUB/TXT/CBZ/XTC/XTCH, page/back restoration, font size, Dark Mode, independent top/bottom status bars, Bookish, and X3 tilt. These are within-run host comparisons, not cross-run golden images, e-ink refresh acceptance, or C3 heap measurements.

## Actual firmware QEMU

The C3 cloud workflow stages the bootloader, partition table, and QEMU-profile firmware into a 16 MiB image; verifies the pinned Espressif QEMU archive; runs the actual firmware; and requires the X4 hardware-discovery marker. Run [47084609396](https://github.com/toshio2011/folio-nooir/actions/runs/47084609396), source `17bc01b2855987d81bf96f304e2faef5424afd50`, passed host 871/871, Original X4 production compile, and QEMU boot to discovery. QEMU input artifact `15710055275` (8,318,387 bytes; ZIP SHA-256 `14b446d85eefc5128754715defd785204aea5f0667770f7a60b0e05787c32809`) contains a 16 MiB image whose downloaded payload hash `204f7499910d61b880696005609c8d623649b9a9d4689e60072fe9289d1694ec` matched its manifest. Boot report artifact `15708059430` (3,418 bytes; ZIP SHA-256 `599114f938fdf5623466ff02150d7fd84b06f0fc3ce43ce3eb8e5ed48b4d8520`) records QEMU exit 0, the discovery marker, and 1.010 seconds elapsed. Its `flash_sha256=e3d223...` value is the hash of the same drive file **after** QEMU ran: `run_c3_qemu_boot.py` passed the input artifact path directly to a writable QEMU drive and hashed it after the marker. It is not the pre-boot hash in `input-manifest.txt`; the input artifact's `204f749...` hash is the independently verified starting image. The runner now copies the input to a unique temporary working image and records separate pre-boot and post-boot hashes, leaving the archived input unchanged. This boot-only profile disables timer-group watchdogs; it does not validate watchdog behavior, Reader screens, display refresh, wireless peripherals, or physical-device behavior.

## Interactive browser access from mobile

### Source-level finding

At the pinned simulator revision, the display backend creates a native SDL window/renderer/texture in src/HalDisplay.cpp. src/HalGPIO.cpp polls SDL keyboard events and reports no touch support. The launcher runs the native program binary. The upstream README describes Linux/macOS desktop execution, not a browser/WASM target; no Emscripten/WebAssembly build entry point appeared in the reviewed tree.

The simulator's host CrossPointWebServer and WebSocketsServer shims preserve firmware file-transfer routes. The pinned README exposes its browser file manager and upload channel on host ports 8080/8081; those are not a streamed display, touch-control endpoint, or web simulator. The host server implementation also uses POSIX sockets and threads. Reusing those routes would not make SDL screens interactive in a phone browser.

The separate Nooir Web Emulator source is not present in the GitHub repositories available to this task, so it was not inspected or changed. The C3 migration branch does not modify that project.

### Cloud access finding

The selected task runtime currently reports only an SSH portal, with no configured HTTP preview. The shared Linux desktop/Chrome inventory is available, but there is no running simulator window or browser tab in this task. A native SDL2/Xvfb artifact therefore cannot currently be opened as a live phone browser session.

Cloud's owner-authenticated HTTP preview is the suitable mobile route once a browser UI exists. The preview port must be configured on the Cloud environment and its service must bind to 0.0.0.0; a local SSH-forwarded URL is only for the user's Codex desktop computer. Do not use Cloud-reserved ports 8080/8081 for a new preview.

### Browser migration options and acceptance

1. **Browser SDL2/WebAssembly:** investigate compiling the same application/activity sources with an Emscripten SDL2 backend, mapping phone touch to deterministic virtual buttons and using a bounded virtual SD. This needs a compatibility audit for POSIX sockets, std::thread, filesystem ownership and startup hooks; native web/network shims should not be pulled into the browser target.
2. **Native simulator with a browser control surface:** retain the SDL2 process and add a narrowly scoped frame/input bridge in this repository. It would need authenticated owner-only access, explicit button/touch mapping, bounded frame delivery, process lifecycle control and fixture reset. The existing file-transfer endpoint is not this bridge.

Keep both approaches as feasibility work until the chosen design can show, in a phone-sized viewport: deterministic navigation, button/touch input, all five synthetic formats, font/Dark Mode/status-bar/Bookish settings, stable screenshot comparisons against native outputs, readable controls, resettable fixtures, bounded startup/RSS/frame-time measurements, downloadable logs/reports, and an owner-only authenticated preview. Do not expose a simulator control service publicly. Do not modify the separate Web Emulator without explicit approval.

## Remaining integrated simulator work

- Build reviewed cross-run screenshot baselines with region/tolerance checks for Home, Library, each format, settings, font size, Dark Mode, independent status bars, and Bookish; keep these separate from current within-run pixel-change checks.
- Extend timing/RSS reporting for Reader startup, page turns, exit, cache-cold/cache-warm behavior, large libraries and cancellation/error cases.
- Keep fixture creation synthetic and isolated. Archive only generated test fixtures, logs and screenshots after artifact archive access is configured and verified.
- Preserve the ownership split: shared application/simulator code remains C3/1.6.8-owned; hardware-specific S3 interfaces are coordinated without modifying or merging the S3 branch.
