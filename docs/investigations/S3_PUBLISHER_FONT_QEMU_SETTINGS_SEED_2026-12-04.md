# S3 embedded publisher-font QEMU fixture investigation — 2026-12-04

## Probe and result

A temporary Pro QEMU fixture added two embedded faces to the existing EPUB seed: a DejaVu TTF and OpenDyslexic static OTF/CFF, both described by CSS `@font-face`. The matching stable C3 family ID was inserted into `/.crosspoint/settings.json` on the disposable QEMU SD card before boot.

The guest mounted the SD card and entered `EpubReader`, but startup reported all settings candidates (`main`, `bak`, `tmp`) missing and selected defaults. It emitted no `PUBFONT Loaded` record. Therefore the SD-side settings seed did not reach the firmware settings provider in this test path. The run was stopped before asserting publisher rendering; it is a harness limitation, not a firmware acceptance or production behavior change. The exact QEMU console and fixture remain in the ignored `.cloud/qemu/runs/publisher-embedded-ttf-cff-f8678f7d/` workspace folder for diagnosis.

The separate current-source QEMU regression passed TTF/CFF rendering from the existing SD font directories, settings saves, cache invalidation and cold-restart position restoration. It does not exercise publisher-embedded faces.

## Current integration boundary

The C3 CSS discovery and ZIP resource provider are host-tested on S3 through the bounded SD staging bridge and native FreeInkFont renderer. S3 currently has no integrated C3 publisher-family selection UI or per-book `ReaderPersonalizationStore`; the persisted family ID currently present in this branch is profile-wide. Do not use a competing menu or preference store to bypass that shared contract.

## Next validation

Coordinate with C3 to consume its shared Reader family chooser and per-book persistence contract. Then seed that shared store through its supported test fixture, verify publisher faces are staged from the EPUB and rendered by firmware QEMU, and verify source cleanup after Reader exit and after cold restart. Keep the existing storage-routing question explicit if the supported fixture still cannot reach the firmware settings provider. No production gesture, storage, or persistence behavior was modified for this probe.
