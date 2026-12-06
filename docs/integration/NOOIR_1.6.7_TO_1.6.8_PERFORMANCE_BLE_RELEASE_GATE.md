# Folio Nooir 1.6.7 → 1.6.8 Performance, Memory and BLE Release Gate

**Status:** Mandatory release acceptance gate. A successful build or host test is not evidence of runtime performance or physical radio safety.

## Provenance and baseline status

The official 1.6.7 tag `1.6.7` points to source commit `5696a555f9f741e8b80c7360d26a74129750610d`. The published Original X4 image was built from `ad0f269d13aed74d535c619588e1b3bde4f4ecbc`:

- BIN SHA-256: `FA8F2DD28250887BE7BFF177D20195584D5ADFDEA4D1EF9A51DD8904DF78981D`
- ELF SHA-256: `4AE61B86EBDA603E03A63B6B08B48A4955ACCA179C7474AAB41518D9D4EAACFA`

The existing 1.6.7 build record says the official image was not physically tested. Historical timings and heap observations in the [1.6.7 performance audit](../NOOIR_1.6.7_PERFORMANCE_MEMORY_AUDIT_2026-11-01.md) are observational and not matched A/B baselines. The experimental `_04` BIN/ELF and owner-reported BLE observations in the [X4 BLE milestone](../milestones/FOLIO_NOOIR_1.6.7_X4_BLE_MILESTONE_2026-11-20.md) are supplemental development evidence; its post-fix raw trace and exact BIN-to-log binding are absent. Neither may be represented as official-release physical acceptance.

For a valid 1.6.7 versus 1.6.8 physical comparison, record exact source revision, build profile/toolchain/SDK pins, BIN and ELF hashes, device model/revision, SD card, test book/font, settings, radio state, power conditions, raw logs and measurement method for both images. Existing evidence is reused where it matches; unmatched historical observations do not satisfy the comparison.

## Matched workload matrix

Run applicable scenarios for each device profile with identical books, fonts, settings and conditions:

- Boot, wake, Home first visible frame, Main/Lite partial redraw, dense library navigation and sorting.
- Cold and warm EPUB open; cached page turns; image-heavy EPUB; mixed-script and SD-font EPUB.
- XTC/XTCH, CBZ prefetch, TXT, Reader menus and Reader-exit persistence.
- BLE disabled, enabled, connected, and boot/wake reconnect; IINE and ring remotes; repeated turns, chapter boundaries, Reader transitions and profile switching.
- BLE/Wi-Fi/Sync/Nearby coexistence and safe low-memory recovery.

Capture at least 30 repetitions per scenario. Report median and p95 for latency and input-to-visible response. Also record internal free heap, largest contiguous block, stack high-water, allocations, cache hits/misses, SD read/write bytes and operations, radio stop/reconnect/recovery events, and power per workload. Identify firmware versus simulator measurements.

## Numerical release budgets

For matched measurements against the official 1.6.7 image, each applicable 1.6.8 workload must meet all of these:

- Median and p95 latency, input-to-visible response, SD I/O volume/operation count and energy per workload: no more than **5% regression**.
- At equivalent heap checkpoints: internal free heap decrease no greater than **2,048 bytes**; largest contiguous block decrease no greater than **1,024 bytes**.
- Stack: retain both at least **20% high-water headroom** and at least **512 bytes** available at the worst measured point.
- Disabled optional features: **zero** background tasks, persistent/runtime allocations, SD reads and radio starts attributable to that feature.
- BLE stability: **20/20** consecutive retained page turns in one session, including chapter boundaries and Reader transitions, with no lost/duplicate input and no added recovery/failure event relative to the matched 1.6.7 path.

Preserve established C3 admission floors and recovery behavior; these are minimum safeguards, not tuning targets:

| Phase | Free internal heap | Largest block |
| --- | ---: | ---: |
| General / XTC | 98,304 B | 36,852 B |
| EPUB idle | 104,448 B | 36,852 B |
| Runtime survival floor | 32 KiB | 16 KiB |
| Simultaneous BLE/render | 108,544 B | 59,392 B |

Do not apply C3 thresholds automatically to S3/Picco. Establish equivalent device-specific thresholds from accepted per-device baselines while preserving native PSRAM, storage, display and power policies.

A result above any regression budget or below any applicable safeguard blocks release until its cause is investigated, the change is corrected and the matched evidence passes. Any exception requires explicit user approval; it is not an automatic waiver.

## Evidence boundaries and safety

Host tests validate logic, allocation contracts and policies. QEMU validates supported software boot paths. SDL2 validates simulator rendering and interaction. None establishes real display refresh, RF/BLE behavior, SD-card I/O timing, battery power or physical recovery.

Physical acceptance must use the exact candidate BIN with its hash recorded and approved test procedure. Do not flash or alter a device without authorization. Keep source implementation, software validation, unified integration and physical acceptance statuses separate.

Preserve the SPI-array optimization and byte fallback, Folio Lite fast paths, BLE admission thresholds, adaptive recovery, cache ownership and persistence safety. Optional functionality must remain inert when disabled.