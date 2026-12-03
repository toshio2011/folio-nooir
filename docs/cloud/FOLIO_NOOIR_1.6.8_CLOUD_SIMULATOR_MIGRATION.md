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

Actions [47075545797](https://github.com/toshio2011/folio-nooir/actions/runs/47075545797) ran on source cb3a9d359a28e0a9a227e105de6e5dac5e9bd7ce. Both simulator profiles built successfully and the headless smoke step completed successfully. Artifact 15703034568 is 1,284,695 bytes; GitHub ZIP SHA-256 is 06537b46d2b8cd6c5cf4d4f0f38c91aa1fb827251086399a71f13f975fab607a. The artifact retains per-profile screenshots, logs, assertions, input event traces, reports and toolchain pins.

The preceding detailed measurement run [47066853137](https://github.com/toshio2011/folio-nooir/actions/runs/47066853137) at source 5bd38ccc8dfe6572f2595c4003e49e8efc4b808d produced:

| Profile | Assertions | Screenshots | Navigation events | Screen-change comparisons | Startup | Sampled RSS |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| X3 | 71 | 59 | 64 | 41 | 531 ms | 130,588 KiB |
| Original X4 | 68 | 57 | 62 | 39 | 1,599 ms | 136,460 KiB |

Those counts belong to run 47066853137; the latest artifact remains preserved, but its detailed report has not been independently re-read here. Host RSS is not C3 heap evidence.

## Actual firmware QEMU

The C3 cloud workflow stages bootloader, partition table and firmware into a 16 MiB QEMU image, verifies the pinned Espressif QEMU archive SHA-256, runs the actual firmware and requires the X4 hardware-discovery marker. Run [47075546583](https://github.com/toshio2011/folio-nooir/actions/runs/47075546583), source cb3a9d359a28e0a9a227e105de6e5dac5e9bd7ce, passed host 869/869, Original X4 C3 compile, and QEMU boot to discovery. QEMU input artifact 15704603589 and boot report artifact 15706126081 are retained with checksums in the sanitized engineering handoff. QEMU does not simulate Reader screens or physical display behavior.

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

- Re-read the latest artifact report to record exact cb3a9d3 assertion, screenshot and navigation totals; keep those distinct from the 47066853137 measurement set.
- Add reviewed cross-run screenshot baselines with region/tolerance checks for Home, Library, each format, settings, font size, Dark Mode, independent status bars and Bookish.
- Extend timing/RSS reporting for Reader startup, page turns, exit, cache-cold/cache-warm behavior, large libraries and cancellation/error cases.
- Keep fixture creation synthetic and isolated. Archive only generated test fixtures, logs and screenshots after artifact archive access is configured and verified.
- Preserve the ownership split: shared application/simulator code remains C3/1.6.8-owned; hardware-specific S3 interfaces are coordinated without modifying or merging the S3 branch.
