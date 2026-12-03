# X4 Classic static OTF/CFF rendering validation — 2026-12-03

## Checkpoint and scope

- Source repository: `toshio2011/folio-nooir`.
- Branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Exact source commit: `55a80a3b3e4e22e7d5f2382441fcd8cef0ff0ef6`.
- GitHub Actions run: [47157678226](https://github.com/toshio2011/folio-nooir/actions/runs/47157678226), both jobs passed.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Python 3.12.14; pioarduino 6.2.0.post1; semantic-version 2.10.0; system CA verification and TLS enabled.

This milestone is a **Classic SDL2 host simulation** using the isolated `simulator_nooir167_x4classic_cff` profile. It does not exercise Classic firmware QEMU or physical hardware. The ordinary Classic simulator profile remains unchanged. The isolated profile adds FreeInkFont/CFF host support for the rendering comparison.

## Results

The workflow passed CTest **732/732**, the standard Classic SDL2 button smoke, the five-format EPUB/TXT/XTC/XTCH/CBZ reader lifecycle, and button-driven Reader settings with 14→16 pt reflow and simulator restart persistence.

The CFF comparison passed all four checks: static OTF/CFF family loaded, rendered text differed from built-in output, a page turn changed pixels, and Reader exited/reopened twice. Both runs showed the same cover page hash, as expected because it has no body text. The turned text-page hashes differed:

- Built-in text page SHA-256: `091ab09ed2f399f2075c0c8ebeee40f0c873fea80bb49f7cb98cf4b109e98fe0`.
- OpenDyslexic OTF/CFF text page SHA-256: `dfb6151ee8141c62767f447526989bd827f5932dfadd88e384f0081a406a33bd`.
- Static OTF fixture SHA-256: `215f0b29780dbafa8c02f2f22118fb9e2ab6b27b6686e3f13c8754041a035f64`.
- SDL2 CFF simulator executable SHA-256: `38d5f56de48c48a40bdfcd2a3cb7cad8cfb560439ae967d359db7389d8ef539c`.
- EPUB fixture SHA-256: `4aaeef6046645a41eaf190796febc49484c5fd6b5e01b3bf30d4cd2b11c3bd77`.

The Reader log records `Loaded scalable family=OpenDyslexic` on both Reader entries. The first display was the EPUB cover; the second screenshot captured a body-text page. No firmware write occurred.

## Limits and next validation

This confirms static OTF/CFF selection and rendered pixel differences in the Classic host simulator. It does not validate Classic firmware QEMU, physical Classic behavior, embedded EPUB fonts, fallback for malformed/missing glyphs, Dark Mode/Text Darkness, long-session cache or PSRAM behavior, USB/sleep font ownership, or performance on device. Continue those as separate validation items and coordinate shared settings with C3/1.6.8.

The source workflow change is test-only: it scopes a FreeInkFont-enabled profile to the SDL2 simulator, seeds valid recent-book/settings state, captures the text page, and retains hidden evidence files. Firmware behavior, partitions, the common updater contract, OTA safeguards, and the shared Cloud environment were not changed.
