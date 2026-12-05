# Upstream hardware compatibility and regression tracking

**Status:** Permanent engineering requirement for every Folio Nooir device profile and every shared integration/release candidate.  
**Scope:** Frozen Folio Nooir 1.6.8 work only. This is a compatibility and safety gate, not permission to change SDK pins or expand features.  
**Updated:** 2026-12-05

## Rule

For each candidate, compare the Nooir hardware adapter and its pinned SDK against the corresponding CrossPoint, CrossInk and FreeInk SDK upstream sources. Review new upstream changes since the last recorded revisions and relevant known issues before accepting a device-facing change. Record the exact source, SDK, upstream revisions, changed paths/issues, whether each applies to a device, the chosen bounded action, and the validation evidence.

A newer upstream commit is evidence to review, not an instruction to upgrade. Keep existing SDK pins and device policies unless a reviewed, bounded change demonstrates compatibility. Preserve Nooir behavior, themes, performance fast paths, settings/data formats, partition identities and recovery paths. Hardware safety and recovery compatibility take priority over feature parity.

A compile is necessary but not sufficient evidence. Display-waveform, power, charging, sleep/wake, storage ownership, wireless coexistence, OTA, partition and recovery changes require the relevant board's source review and hardware evidence before acceptance. If physical hardware is unavailable, record the test as open; do not infer acceptance from host tests, SDL2, QEMU, or a profile compile.

## Tracked source revisions

These are the latest revisions inspected for this checkpoint, not replacement pins:

| Upstream | Repository | Inspected revision | Review note |
| --- | --- | --- | --- |
| CrossPoint | [crosspoint-reader/crosspoint-reader](https://github.com/crosspoint-reader/crosspoint-reader) | `68d2bc00c167d9f02d485093dff67446fdb1e9c4` (2026-12-04) | Latest inspected change removes an inert quick-return setting and localization strings; no device-driver change identified in that commit. |
| CrossInk | [uxjulia/CrossInk](https://github.com/uxjulia/CrossInk) | `d53849e1c620b7d600d9fe02b544fdf1534d4f51` (2026-11-25) | Latest inspected change updates release manifests. Check hardware fixes in the source history separately; this is not a hardware validation result. |
| FreeInk SDK upstream | [Free-Ink/freeink-sdk](https://github.com/Free-Ink/freeink-sdk) | `fe8d01fd4ceaa18fa60f9eed5d2577f25d7103d8` (2026-12-03) | Relevant safety change disables grayscale window refresh on UC8179 and UC8279 X4 drivers because waveforms can fade pixels outside the requested rectangle. Host tests require those UltraChip drivers to reject the window path. The Picco SSD2677 fast refresh/window path remains tested. |
| Nooir's SDK fork | [toshio2011/freeink-sdk](https://github.com/toshio2011/freeink-sdk) | Fork tip inspected: `1e8ee543edca397f2b8747811f5a88f1bc35d233` (2026-08-21). Nooir pins remain below. | Fork tip is not the current SDK upstream tip; review the fork/upstream delta, do not infer the fix is present. |
| C3 SDK gitlink | `freeink-sdk` | `958720659ea289ae325e83db20049d0ea844800d` | Frozen C3 pin. |
| S3/Picco SDK gitlink | `freeink-sdk-s3` | `4d01f71ec5f322987cad4a309684ae2f6f6dc047` | Separate frozen pin shared by S3 and Picco profiles; do not collapse into the C3 pin. |

### Per-device compatibility matrix

Folio Nooir source references: shared integrated profile checkpoint `a0778d0b4071a4a17acd6db321f188fcd1104a3c`; validated C3 source `411c16681164cac1b65a1e2afb045aafb655c65fd); validated S3 source `433440dcb361b14f43d4cbab79e7b7fef1e68751); Picco adapter `a36bf2ea58602ff07d0d86ad0a02343b8c83129b` and settings/evidence source `afe450b824d3237809b568118f512a73debe8bd8`. Shared settings forward-port `90f28064c7a0f51eb86adfa176f16c9d575f50af` is an independently validated candidate in PR #6.

| Device | Nooir owner / profile | Nooir SDK pin | Upstream source cross-check | Current compatibility state |
| --- | --- | --- | --- | --- |
| X3 | C3 runtime-selected profile; X3 simulator and hardware path | C3 `9587206` | CrossPoint `68d2bc0`, CrossInk `d53849e`, FreeInk SDK `fe8d01f` | Full subsystem comparison is open. Preserve button mapping, C3 memory/BLE gates, checked SD/SPI fallback and Lite redraw/cache behavior. Confirm exact X3 panel/controller before applying display changes. |
| Original X4 | C3 runtime-selected profile; same production image family as X3 | C3 `9587206` | Same upstream checkpoints as X3 | Full subsystem comparison is open. Validate runtime board detection separately from X3; preserve partition identity, BLE thresholds, SD optimization and recovery. |
| X4 Pro | S3 Pro adapter and independent profile | S3 `4d01f71` | CrossInk `d53849e`, FreeInk SDK `fe8d01f` | Audit the UC8179 / UC8279 production-run selection against the newer window-refresh safety fix. Pinned SDK currently advertises grayscale window refresh for both; upstream now rejects that path. Until the Nooir SDK path is reviewed, do not claim this behavior is reconciled. Preserve touch, frontlight, PSRAM and sleep/wake policies. |
| X4 Classic | S3 Classic adapter and independent profile | S3 `4d01f71` | CrossPoint `68d2bc0`, CrossInk `d53849e`, FreeInk SDK `fe8d01f` | Full subsystem comparison is open. Confirm exact controller and panel revision, input map, charging/power policy and recovery identity before applying model-specific changes. Preserve button-only policy. |
| BOOX Picco | Picco adapter, independent profile and stock partition table | S3/Picco `4d01f71` | CrossInk `d53849e`, FreeInk SDK `fe8d01f` | Full subsystem comparison is open. Upstream host tests retain the SSD2677 Picco grayscale-window path and assert fast refresh powers the panel back on; preserve that behavior while checking applicable safety changes. Preserve GPIO6 switch, touch/tilt, SD/HalFile ownership, PSRAM, charger and stock recovery safeguards. |

The recent SDK change is a tracked compatibility delta, not yet a blanket Nooir code change. A repository-wide source search at the current integration checkout found no Nooir call site for `canUpdateGrayscaleWindow()` or `displayGrayscaleWindow()` outside the SDK itself; confirm the call graph and exact controller selection with the hardware owners before changing behavior. If reachable on X4 Pro, use a small adapter/SDK patch that disables only the affected UltraChip window refresh and falls back to a normal redraw. Do not disable the separately tested Picco SSD2677 window path. Keep any source change isolated, reviewable and tied to exact-source tests and device evidence.

### Required subsystem review for every device

| Subsystem | C3 X3 | C3 Original X4 | S3 X4 Pro | S3 X4 Classic | Picco |
| --- | --- | --- | --- | --- | --- |
| Board identity / detection | Open | Open | Open | Open | Open |
| Display controller / waveform / full and partial refresh | Open | Open | Open | Open | Open |
| Buttons, touch, tilt, switch and input mapping | Open | Open | Open | Open | Open |
| SD, USB ownership, bounded reads and recovery | Open | Open | Open | Open | Open |
| PSRAM / heap and cache ownership | N/A (no PSRAM) | N/A (no PSRAM) | Open | Open | Open |
| Battery, charging, frontlight and power policy | Open | Open | Open | Open | Open |
| Sleep, wake, deep sleep and wake-source handling | Open | Open | Open | Open | Open |
| Wi-Fi mode ownership and channel coexistence | Open | Open | Open | Open | Open |
| BLE lifecycle, HID mapping, queue and memory admission | Open | Open | Open | Open | Open |
| OTA target identity, signature, staging and rollback | Open | Open | Open | Open | Open |
| Partitions, firmware outputs and boot identity | Open | Open | Open | Open | Open |
| Stock/recovery boot, update interruption and user-data retention | Open | Open | Open | Open | Open |

“Open” means a revision-matched compatibility review and its evidence have not been recorded here; it does not assert that the implementation is broken. Change a cell only with source paths/revisions, applicable upstream fixes, rationale for adoption or non-adoption, and validation references.

## Consolidated regression checklist

For each device profile, attach the revision, board/controller identity, firmware output hash, test conditions and evidence:

- [ ] Cold boot, board detection and unexpected/unknown identity fail-safe.
- [ ] Display init and panel ID, full refresh, partial refresh, grayscale/fast paths, ghosting boundary, panel power-off and refresh-before-sleep. Exercise controller-specific safety fallback.
- [ ] Physical buttons and every enabled touch/tilt/switch route; short/long press, orientation and stale-input cancellation.
- [ ] SD mount/read errors, maximum-size bounded reads, SPI fallback where used, SD/USB ownership handoff, detach/reattach and settings backup recovery.
- [ ] PSRAM and internal heap before/during/after Reader, native font/cache session lifetime and largest-free-block recovery on S3/Picco; confirm zero PSRAM assumptions on C3.
- [ ] Battery/charger insertion and removal, frontlight restore, sleep/wake sources, deep-sleep preparation and wake release.
- [ ] Wi-Fi STA/AP transitions and channel sharing; BLE on/off, HID press/release, connection failure, queue overflow/stale event rejection, and BLE memory floors.
- [ ] OTA signature, hardware target, version/partition compatibility, power-loss staging, rollback and recovery without erasing protected or user-data partitions.
- [ ] Settings and reading data: legacy migration, unknown compatible keys, annotations, progress, journal/statistics, library metadata, atomic replacement and backup recovery.
- [ ] Equivalent runtime measurements on comparable books/settings: flash and static RAM; peak internal/external heap and largest block; task stack high-water; first/cached page latency; library scan/sort time; repeated Reader enter/exit; BLE/Wi-Fi/sleep coexistence.
- [ ] Report compile, host/QEMU, simulator, bench and physical results separately. No source or simulator result is a substitute for high-risk physical checks.

Keep the full feature completion gates in the frozen [1.6.8 integration queue](QUEUE.md) and [roadmap matrix](../roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md). This ledger adds ongoing hardware compatibility evidence; it does not add features or authorize SDK upgrades.
