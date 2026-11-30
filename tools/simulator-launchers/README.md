# Folio Nooir local simulator launchers

These launchers reuse the isolated 1.6.7 S3 source, the pinned CrossPoint SDL2 simulator, the existing WSL/WSLg install, the bundled eink-qemu 0.9.2 install, the verified Pro QEMU image and the existing local test fixtures. The launchers do not build anything. Build the two native UI executables once with `Build-Simulators-Once.bat`; normal starts directly run the resulting binaries.

## Start

Double-click `Start-FolioNooir-Simulator.bat` for the menu, or one of the individual start files:

- `Start-X4Pro-QEMU.bat` — X4 Pro, ESP32-S3, experimental Folio Nooir 1.6.7 firmware in native eink-qemu 0.9.2; panel `uc8279-68`. This uses a verified 16 MiB image marked QEMU-only and opens a local control window for keys, touch/swipe and screenshot capture. The installed QEMU bundle contains the CLI/machine binaries but no separate native desktop executable, so this small PowerShell window drives the existing QEMU CLI and displays its captured frames; it adds no emulator core.
- `Start-X4Pro-SDL2.bat` — X4 Pro, Folio Nooir 1.6.7 source build, native SDL2 UI simulator in WSLg. This does not execute the ESP32-S3 BIN.
- `Start-X4Classic-SDL2.bat` — X4 Classic, Folio Nooir 1.6.7 source build, native SDL2 UI simulator in WSLg. This does not execute the ESP32-S3 BIN.

First-time setup, or a source change, requires a deliberate click on `Build-Simulators-Once.bat`. Builds and logs stay on D:. Nothing is rebuilt at simulator startup.

## Your virtual cards and books

All simulator data is local to D:, and separate by backend:

- Pro SDL2 folder-backed SD: `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator\virtual-sd\X4Pro-SDL2`
- Classic SDL2 folder-backed SD: `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator\virtual-sd\X4Classic-SDL2`
- Pro QEMU persistent FAT32 image (2050 MiB): `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator\virtual-sd\X4Pro-QEMU-SD.img`
- QEMU personal-book inbox (copied into the virtual card at each start): `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator\qemu-personal-books`

For SDL2, drop your own book files directly into that model's folder-backed SD folder. For QEMU, drop files into `qemu-personal-books`; the launcher syncs them to the root of the virtual FAT32 card before boot. These paths are not your physical SD card.

Each new/reset card starts with generated EPUB, XTC, XTCH and CBZ fixtures with embedded covers/metadata or page art. They were generated locally for private testing; the fixture manifest is under the preserved `evidence\full-ux-validation-20261127\fixtures` tree.

Use menu item 4 or `Install-Large-Library.bat` to add the existing 400-book EPUB set in a `Library` folder for all three profiles; the 400 files are written once into the QEMU FAT32 image and persist until you reset it. Use menu item 5 or `Reset-Test-Data.bat` to reset the SDL card folders and recreate the Pro QEMU FAT32 card with the seven starter files. Reset first closes the prior session, then moves previous card contents and the optional large-library copy under `local-simulator\backups\reset-<timestamp>`; it does not delete that backup. The separate QEMU personal-book inbox is retained. Reinstall the optional 400-book library after a reset if you want it on the active cards. Close all simulator windows before resetting.

## Controls

### Pro QEMU control window

- Use Up/Down, `Home`/`H`, and `P` in the control window, or click its Up/Down/Home/Power buttons. Tap the displayed screen to select/open controls and drag to swipe. There is no physical Confirm/Back button on the Pro profile; use the UI touch targets.
- `Save screenshot to D:` captures the currently settled screen under `tools\simulator-launchers\captures`. Session frames and serial logs remain under `local-simulator\qemu-runs`.
- The virtual power hold is 50,000 ms because the validated Pro runs require it. It is an emulator input workaround, not a physical power setting.

### SDL2 UI simulators

- Common buttons: Up/Down select, Enter confirms, Esc goes back, Left/Right move, `P` Power, `S` simulator sleep.
- Pro: left-click is touch; drag is swipe. Press and hold `H` to model the capacitive Home key.
- Classic: no touch, Home key, frontlight or warmth control. `PageUp`/`PageDown` model the side page-turn buttons; arrow keys and Enter/Esc model the front navigation keys.
- The SDL2 sleep shortcut is a host simulator lifecycle; it does not certify device deep sleep or wake behavior.
- Save a manual Windows screen capture with `Win+Shift+S` into the D: captures folder. No timed screenshot script runs automatically.

## Logs and evidence

- One-time native build logs and SHA-256 of the resulting SDL programs: `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator\logs`
- SDL launch logs: the same `logs` folder, timestamped per session.
- QEMU session files/screenshots: `D:\fatiha\side\_builds\nooir-hardware-foundation-20261127\local-simulator\qemu-runs`
- Manual captures: `tools\simulator-launchers\captures`

## Limits and safety

- The Pro QEMU image SHA-256 is `a3ee6293c3cbd524fd0f462aa71413628c59aaec687e5b0cca25bc9e48239725`. It is explicitly `QEMU-ONLY-NOT-FOR-PHYSICAL-FLASH`. Never select, copy or flash it with a device programming tool.
- The UI simulators compile application source natively; they do not execute the matching ESP32-S3 BIN. Their host-only `FREEINK_CAP_USB_MSC=1` flag shows the USB Drive UI; it does not emulate USB mass-storage transport.
- QEMU models the Pro board, virtual SD and display profile. It does not certify production touch, frontlight, panel waveforms/timing, deep sleep, power sequencing, USB, BLE, GPIO or real SDMMC behavior. The Classic firmware BIN has no QEMU machine; Classic coverage here is SDL2 host simulation only.
- Simulator responsiveness is host performance, not device latency. No physical device is flashed. OTA and ordinary SD recovery remain disabled in the experimental firmware; no physical-flashing readiness is implied.
### X4 Pro QEMU startup timing

The Pro launcher keeps the established 50,000 ms virtual Power hold, runs wait:51 to advance the guest through that hold, then waits for the RecentBooks Home activity and the panel's following refresh-complete log before displaying its first frame. It adds QEMU's -icount sleep=off override because the guest's idle clock otherwise stalls before Home. The resulting guest time is faster than wall time; display refresh, deep sleep, wake, frontlight, touch, and power behavior remain emulator approximations. If the screen has already entered simulated sleep, use P or the Power button to wake it. If a new start says the persistent SD image is already open in eink-qemu, use the existing QEMU window or stop its owning session gracefully before relaunching; do not delete a lock marker or reset the card to bypass the lock.
