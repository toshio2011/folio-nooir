# Picco feature parity and validation roadmap

The comparison baselines are C3 1.6.8 at `eb60edac` and S3 at `b3abc55c`. “Shared source” means the Picco branch inherits the S3 implementation. Picco runtime coverage is pending unless evidence identifies the exact build and test layer. Consult the [C3/S3 parity record](../S3_C3_FEATURE_PARITY.md) for baseline-specific maturity.

| Feature | C3 and S3 reference | Picco acceptance |
| --- | --- | --- |
| Main, Lite, Original Spine, Bookish | Shared theme work and branch-specific polish | Compare home, library, menus, reader chrome and hints at all rotations. |
| Library, collections, tags, ratings, favorites | Shared source | Use a synthetic populated catalog, exercise edits and restart. |
| Reader personalization, per-book settings | Shared source, S3 settings migration evidence | Verify exact legacy settings, save/readback, backup and cold restart. |
| Statistics, calendar, journal | Shared source | Record and reopen a reading session, verify date/RTC boundaries. |
| Dictionary, clippings, annotations, bookmarks | Shared source | Open dictionaries and annotations by touch and side buttons, verify restore. |
| Native fonts and multilingual resources | S3 TTF/OTF/CFF work, publisher EPUB fonts pending at baseline | Validate glyph and script coverage, EPUB embedded fonts and retained workspace ownership. |
| BLE page turners | C3 active, S3 opt-in experiment | Bring up only after isolated memory and BLE lifecycle checks. |
| CrossPoint-compatible sync | Shared source | Exercise matching book/progress and error recovery using synthetic accounts/fixtures. |
| Nearby transfer, Web UI and device file transfer | Shared source and S3 resource guards | Verify Wi-Fi concurrency, MSC/SD exclusivity and unplug/restart. |
| Plugin Hub and resource management | Shared source | Exercise install/rollback with test bundles and bounds. |
| Independent status bars, Dark Mode and Text Darkness | Shared source | Check portrait/landscape crop and full/partial transition output. |
| EPUB, TXT, XTC, XTCH, CBZ | Classic SDL2 covered all five formats on S3 | Repeat open, forward/back, exit, reopen and persistence for Picco with buttons and touch. |
| Picco-only switch, brightness and warmth | Upstream reference behavior | Verify edge handling and startup/wake, brightness/warmth settings and physical standby separately. |

## Order of work

1. Establish exact-source firmware and SDL2 startup. Record build logs, binary sizes, app identity, input scripts and screenshots.
2. Validate Nooir reading formats, navigation, rotation, theme matrix, settings and font lifecycle with synthetic fixtures. Keep screenshots, traces, timings and report checksums.
3. Review hardware-specific SDK changes with the S3 owner. Measure internal free and largest heap, PSRAM usage, SD and renderer latency, BLE admission and Wi-Fi transitions against Pro/Classic reference runs.
4. Confirm whether a Picco firmware machine model exists. If available, label and archive firmware-emulation results separately from host results.
5. Confirm the official recovery path and batch differences. Physical calibration, recovery, power and charging require separate authorization. Keep stable merge and release decisions outside this experiment.
