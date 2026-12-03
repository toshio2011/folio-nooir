# Folio Nooir 1.6.8 upstream adoption matrix

**Updated:** 2026-12-03  
**Owner:** Folio Nooir C3 / 1.6.8 shared application workstream  
**Status:** Metalio source review is queued immediately after the current Cloud simulator and C3/QEMU validation milestone. No Metalio code has been adopted by this record.

This matrix records upstream findings against Nooir's existing implementation. An upstream feature is a reference, not an acceptance requirement by itself. Record exact source revisions and paths, differences from Nooir, licensing, device fit, resource costs, tests and recommendation before proposing adoption.

## Reference sources

| Project | Reference | Review state |
| --- | --- | --- |
| Metalio E-Ink4-Plus | `CloudZao/Metalio-E-INK4-Plus`, checkpoint `2742932aa324ee3b08280068e1be2b961400969e` | Pending source-level review after the current integrated validation milestone. User-provided starting points include `docs/ui-scheduling.md`, `docs/epd-bayer-dither-gray.md`, `docs/hardware-adaptation.md`, `docs/ble-pager.md`, `docs/ui-font-extension.md`, and `docs/sd-font-resources-upgrade.md`. |
| Metalio E-Ink4 | `CloudZao/Metalio-E-INK4` | Resolve and record an immutable revision before comparison; focus on SPI e-paper compatibility and hardware boundaries. |
| CrossInk / CrossPoint | Existing revisions and decisions in the sanitized engineering handoff | Continue selective reuse; preserve Nooir behavior, existing code and attribution. |

The provided Plus repository identifies an MIT root license. Verify the exact license at the reviewed commit and each third-party component, font and graphical asset before reuse. Do not infer that bundled assets share the root license.

## Adoption matrix

| Area | Metalio question | Current Nooir baseline to compare | Initial fit / owner | Status |
| --- | --- | --- | --- | --- |
| Visual UI and e-paper design | Home layouts/cards, spacing, typography, icons, focus/disabled states, Bayer dithering, menus, dialogs, font preview, library grid/details, standby/wallpaper and quick controls | Preserve Main, Lite, Original Spine and optional Bookish. Use the existing renderer, bounded primitives, refresh and partial-redraw paths. | Shared C3 UI; coordinate S3 touch/hardware review. Consider only low-cost visual changes that retain Nooir identities. | Queued |
| BLE page-turners | HID Report Reference discovery, multiple notification reports, decoding, press/release and single-event reports, gestures, learning, profiles, recognition, pairing, reconnect, queues, stale-event generations and asynchronous cleanup | Compare generic HID learning, report metadata, device mappings, IINE Mini, digitizer/gesture normalization, profiles, admission policies, Reader lifecycle, reconnect and regression tests. | Shared protocol decoding and bounded input model: C3 owner. Radio lifecycle, memory allocation and board adapters: S3 owner. Require evidence for each controller; Free2-R is not presumed validated. | Queued; high priority |
| Reader customization | Four margins, indentation, paragraph/letter/line spacing, touch zones, button actions, underline style, anti-aliasing, auto-turn, writing modes, long-press adjustment, coalesced updates and context-preserving quick controls | Compare format-specific drawers, global/per-book settings, presets, actual-page preview, auto-turn and cache invalidation. Avoid duplicating existing controls. | Shared Reader models and interfaces: C3 owner; touch/hardware adapters coordinated with S3. Treat vertical writing and new text decorations as separate feasibility work. | Queued |
| Status bar editor | Six positions, visual preview, multiple ordered fields, long-title handling, reclaiming reader space, orientation | Compare the independent top/bottom bar models and preserved Status Bar experiment. Keep one shared model and personalization store. | Shared model/editor: C3 owner; touch input and device refresh: S3 coordination. Exclude unverified BLE/input experiment changes. | Queued |
| Typography and fonts | TTF/OTF runtime, fallback/missing glyphs, SD packs, bounded directory caching, streaming, ownership, cache/mount generations, USB and wake behavior | Compare bitmap-font and `cpfont` compatibility, current language/hyphenation managers, spacing/darkness, cache keys and C3 feasibility gate. | Shared font/resource model: C3 owner. C3 native fonts require measured flash/heap feasibility; native/CFF/publisher rendering and PSRAM adapters are S3-owned. No competing shared catalog. | Queued |
| Reader performance and memory | Background pagination/rasterization, prefetch, generation ownership, cancellation, bounded queues, incremental browsing, cache pressure, display scheduling | Compare EPUB/TXT/XTC/XTCH/CBZ pipelines, their existing bounded allocations, caching, prefetch and BLE gates. | Shared scheduling only where useful for single-core C3. Measure flash, static RAM, peak heap/largest block, stack, page turns and BLE coexistence before architectural changes. | Queued |
| Power and hardware lifecycle | Standby sequencing, display refresh completion, storage ownership, BLE/Wi-Fi shutdown, USB MSC, cleanup and ghosting | Preserve Nooir's existing sleep, storage, BLE and refresh safeguards. | Shared application contracts: C3. Board/radio/display/power integration: S3. Do not import electrical, waveform or power assumptions. | Queued |
| App store, plugins and resources | Discovery/filtering, compatibility, resumable download/cancel, manifests/checksums, atomic install/recovery/rollback and offline operation | Compare the planned CrossPoint-compatible Plugin Hub and trusted language/font/hyphenation resource pipeline. | Adapt only to Nooir's existing trust and storage model. Do not use proprietary cloud services. Native ELF loading is excluded and needs a separate security/resource review plus explicit approval. | Queued |
| Multi-device architecture | Shared UI/application with board capabilities, layout, input, resources and build profiles | One Nooir foundation for X3, Original X4, X4 Pro and X4 Classic, with model-specific firmware packages under a common version. | Shared app interfaces: C3 / 1.6.8 owner. Pro/Classic hardware integrations: S3 owner. Coordinate interfaces without merging branches prematurely. | Queued |

## Finding record template

For every reviewed finding, add a row or linked subrecord with:

- Exact repository, immutable commit and source paths.
- Current Nooir equivalent and the observed behavioral difference.
- Expected user benefit and evidence supporting it.
- C3 and S3 compatibility, including device-specific ownership.
- Estimated flash, static RAM, peak heap/largest block, stack, latency and refresh impact; mark unknowns explicitly.
- License and attribution for code, fonts, images and third-party dependencies.
- Required adaptation, migration and cache/persistence changes.
- Regression, simulator and target validation criteria.
- Implementation owner, priority and status.

Classify each finding as **already implemented**, **useful improvement**, **directly reusable**, **requires adaptation**, **S3-specific**, **unsuitable**, or **deferred for feasibility**. Do not mark a recommendation as adopted until the source change, attribution, focused tests and exact validation evidence are recorded.

## Guardrails and priorities

1. Preserve Nooir's application foundation, Main/Lite/Original Spine/Bookish identities, HAL, partial-redraw design, C3 memory limits and existing validated BLE behavior. Do not replace the UI wholesale or migrate to LVGL to match appearance.
2. Investigate BLE compatibility and input reliability first; retain connection and reconnection behavior required by Nooir, avoid stale/double page turns, and coordinate radio and memory changes with S3.
3. Next evaluate lightweight UI improvements with representative simulator screenshots and readable, partial-refresh-friendly visuals.
4. Then compare Reader customization and the status-bar editor without creating competing settings models.
5. Continue typography, resource management, performance, memory, display refresh, Plugin Hub and multi-device architecture work under the existing 1.6.8 roadmap.
6. Preserve licensing notices. Do not modify Metalio, S3, MihonNooir or the standalone Web Emulator. No physical flashing, stable merge or public release is authorized.

## Current investigation boundary

This entry records the user-requested scope and provenance only. The detailed source review starts after the already-running SDL2 X3/X4 simulator and C3 host/firmware/QEMU validation milestone completes. Continue those runs and their fixes without restarting or changing their source revision.
