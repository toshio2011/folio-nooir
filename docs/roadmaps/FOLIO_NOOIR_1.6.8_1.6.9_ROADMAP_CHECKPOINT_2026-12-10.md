# Folio Nooir — 1.6.8 completion and 1.6.9 roadmap

**Checkpoint:** 2026-12-10. **Unified source:** `f93e248566234b73c2cf3a357bb0a6e82431f844`. **Stable release:** 1.6.7 remains the public baseline.

This maintainer-requested, documentation-only checkpoint supplements the [original 1.6.8 roadmap](FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md), [enhancement checklist](FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md), [integration queue](../integration/QUEUE.md) and [historical progress](../integration/PROGRESS.md). Newer evidence here supersedes dated status statements for the corresponding items; no earlier requirement or evidence is removed. Implementation, merged source, build/host, simulator/runtime, visual approval, physical acceptance and release packaging are distinct stages. No release or flashing authorization.

## 1.6.8 scope

Finish existing partial features, stabilize five device profiles and close validation gates. Freeze unnecessary expansion and cosmetic redesign. Preserve 1.6.7 capabilities, file formats, settings migration, reading data, sync providers, Reader stability and BLE safety. Explicitly retain any deferred work rather than claiming it complete.

### Integrated foundations and accepted software evidence

- Unified source and board-specific SDKs: C3 `958720659ea289ae325e83db20049d0ea844800d`; S3/Picco `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Retain distinct hardware, partition, display, input, storage, power and recovery adapters.
- Exact f93 baseline [48247109686](https://github.com/toshio2011/folio-nooir/actions/runs/48247109686) passed host regression, Original X4, Pro, Classic and Picco firmware builds and Original X4 QEMU boot. [48247109726](https://github.com/toshio2011/folio-nooir/actions/runs/48247109726) passed X3/Original X4 SDL2 navigation and five-format smoke. These do not establish physical device acceptance.
- Merged Reader/settings/CI work: PRs [#9](https://github.com/toshio2011/folio-nooir/pull/9) settings compatibility, [#10](https://github.com/toshio2011/folio-nooir/pull/10) IMU standby retry, [#11](https://github.com/toshio2011/folio-nooir/pull/11) CSS weight/style, [#12](https://github.com/toshio2011/folio-nooir/pull/12) CI blockers, [#18](https://github.com/toshio2011/folio-nooir/pull/18) optional Reader adapter, [#21](https://github.com/toshio2011/folio-nooir/pull/21) CSS/glyph contracts, [#28](https://github.com/toshio2011/folio-nooir/pull/28) bounded CSS run cache, [#32](https://github.com/toshio2011/folio-nooir/pull/32) font migration, [#34](https://github.com/toshio2011/folio-nooir/pull/34) tilt capability/Reader gate, [#35](https://github.com/toshio2011/folio-nooir/pull/35) bounded CSS spans and SD sizes, [#36](https://github.com/toshio2011/folio-nooir/pull/36) S3 native resolver, [#37](https://github.com/toshio2011/folio-nooir/pull/37) SD point-size selection, [#38](https://github.com/toshio2011/folio-nooir/pull/38) unopened cache close guard, [#41](https://github.com/toshio2011/folio-nooir/pull/41) CSS measure/draw production plan, [#43](https://github.com/toshio2011/folio-nooir/pull/43) bounded Settings catalog stack.
- Merged resource/Plugin Hub foundations: [#20](https://github.com/toshio2011/folio-nooir/pull/20) bounded Website package bridge and [#22](https://github.com/toshio2011/folio-nooir/pull/22), [#23](https://github.com/toshio2011/folio-nooir/pull/23), [#24](https://github.com/toshio2011/folio-nooir/pull/24), [#25](https://github.com/toshio2011/folio-nooir/pull/25) offline policy, manifest versions/parsing and local discovery.

### Existing implementation inventory and remaining gates

| Area | Implemented or previously evidenced | Still required |
|---|---|---|
| EPUB/TXT typography | Word/character spacing, point sizes, line spacing, darkness, global/per-book presets, cache invalidation, shared CSS plan | Native provider activation, face selection, glyph fallback, Arabic/Quran, pagination, runtime heap/timing; C3 bitmap-only |
| XTC/XTCH/CBZ | Format-specific page-preserving settings, fit/zoom/direction, auto-turn/presets; five-format SDL2 | Physical input/render/cache performance; preserve existing compatibility |
| Reader controls/status | Independent top/bottom status, controls/presets, Dark Mode, auto-turn | Drawer/action-menu fixes; all orientations, font extremes and touch/button acceptance |
| Library/Home | Main/Lite/Carousel/Spine/Bookish; featured metadata, lazy detail preparation, bounded scan/sort and cache repair | Realistic intake, tags/collections/custom folder thumbnails, large-library cancellation and memory, touch long press (#14/#16), theme regressions |
| Book records/journal | Ratings/reviews/favorites, reading journal, aggregate/per-book stats, manual date entry, notes and page annotations | Physical usability; heatmaps/streak integration, bounded reconciliation; text-selection highlights remain EPUB-specific |
| Resources | English fallback, SD language cache and local manager, CPHY pack validator, bounded catalog bridge | Current language keyset, font/dictionary inventory, signed catalog, manual install/rollback across profiles; online trust gates |
| Sync/Nearby | KOReader-compatible progress, CrossPoint change feed/pending store, opt-in stats/outbox, Nearby book/position/stats software | Device server routes and durable persistence, resumable bulk, per-book counters and annotations; physical radio/heap/coexistence |
| BLE/performance | Existing 1.6.7 Reader-first admission/readmission, bounded input and cache recovery safeguards | [#17](https://github.com/toshio2011/folio-nooir/pull/17) matched heap/largest-block, stack, page/exit latency, SD and BLE lifecycle measurements |
| Hardware/OTA | Pinned adapters, shared artifact selection and integrity groundwork | Exact board revision, signed artifacts, safe partition/recovery/rollback, touch/tilt/frontlight/power/sleep, physical acceptance |
| Guides | English/Malay drafts (13 chapters each per workstream report); older 116-image X3/X4 gallery | Confirm final UI, device installation steps, accepted captures, EN/MS PDF and Website publication |

### Current intake queue — latest reported and verified checkpoints

| Gate | Status at checkpoint | Required next step |
|---|---|---|
| Plugin Hub (Master) | [#26](https://github.com/toshio2011/folio-nooir/pull/26) `2b154e00`: [CI](https://github.com/toshio2011/folio-nooir/actions/runs/48473269302) **passed**, [simulator](https://github.com/toshio2011/folio-nooir/actions/runs/48473261768) **passed**; still open when checked. Fixed harness row navigation and real truncation of read-only status. | Master bounded intake; no install/network/execute. Full plugin runtime, staged installation/update/removal and authenticated browser interfaces remain gated. |
| Reader drawer (C3) | [#13](https://github.com/toshio2011/folio-nooir/pull/13) `6f8d09bb`: [CI](https://github.com/toshio2011/folio-nooir/actions/runs/48473972929) passed; [simulator](https://github.com/toshio2011/folio-nooir/actions/runs/48473966612) active at check. Previous `6fb6248` captures prove Display→Controls residue persists at 400 ms, 1 s and 2 s. | Verify old panel area restoration, BW/grayscale clearing, all tab transitions, valid action-menu captures rather than Home. Preserve approved rounded sheet and partial redraw. Visual approval remains open. |
| Realistic Spine (C3) | [#31](https://github.com/toshio2011/folio-nooir/pull/31) head `58978060` adds a planner regression test to validated rendering `5e3dd691`. [Focused simulator](https://github.com/toshio2011/folio-nooir/actions/runs/48463300718) passed; artifact 16363385998. INX-based exposed pages, 3–5 px rails, 8–10 px shelf, face-based title fitting; Bookish and footer/separators reported unchanged. | Owner visual approval; 72-case matrix gated. Resolve merge conflict, reconcile #13/#31 shared polarity/dither once; retain #13 mask clearing. No redesign. Reported shelf render 1.226→2.494 ms; physical timing pending. |
| Shared font provider (C3/Master) | [#45](https://github.com/toshio2011/folio-nooir/pull/45) `378f5c21` binds default-empty registered DeviceAdapterCallbacks to ordinary Reader and bookmark opens. Host, cppcheck, formatting reported passed; [CI](https://github.com/toshio2011/folio-nooir/actions/runs/48475577727) active. | Review and merge after validation; S3/Picco register existing adapters with correct lifetime/capability gates; C3 registers nothing. Native activation and mixed-script tests pending. |
| Pro touch (S3) | [#44](https://github.com/toshio2011/folio-nooir/pull/44) `0e5393d2` bounded Pro release latch; [CI](https://github.com/toshio2011/folio-nooir/actions/runs/48466832866) passed; firmware artifact 16364998880; [cloud](https://github.com/toshio2011/folio-nooir/actions/runs/48474864598) active at check. | Exact artifact direct-touch entry, page turns and exit; no keyboard substitute. C3 workspace invalid GitHub auth/no local QEMU, so S3/Master owns validation. |
| Exact runtime (Master) | [#40](https://github.com/toshio2011/folio-nooir/pull/40) `38ea8b57`, [runtime](https://github.com/toshio2011/folio-nooir/actions/runs/48476507080) and [CI](https://github.com/toshio2011/folio-nooir/actions/runs/48476507141) active at check. Prior Pro touch preview without Reader entry unresolved. | Verify exact BIN/ELF identity and runtime state. Reuse unchanged Picco baseline evidence. |
| Pro/Classic (S3) | Environment recovered per owner; #34 already merged. Earlier CFF/Classic SDL2 evidence at `7e4b11e` is not current-source runtime acceptance. [#5](https://github.com/toshio2011/folio-nooir/pull/5) queue candidate open/non-mergeable. | Current chooser/Classic Reader, adapter registration, font/cache, Arabic/Quran, physical tilt/touch/power/heap. Local certificate issue remains unresolved; keep TLS verification and pins. |
| Picco | Exact f93 [48253653836](https://github.com/toshio2011/folio-nooir/actions/runs/48253653836) passed settings migration/persistence, Noto EPUB entry/page turn/exit and Arabic fallback; artifact 16259574998. [#4](https://github.com/toshio2011/folio-nooir/pull/4) isolated foundation remains open. | Bounded intake and profile registration after shared provider; retain display/PSRAM/charger/GPIO6/function-switch behavior. Physical acceptance pending. |
| Font footprint (C3) | [#39](https://github.com/toshio2011/folio-nooir/pull/39) measurement-only Lexend partial subset reports 187,024 B saved, static RAM unchanged. | Full family/quality/coverage and runtime evidence; do not treat measurement as production acceptance. |
| Older candidates | #6/#7/#14/#16 and isolated #3/#4 remain open in GitHub. | Master reconcile superseded/duplicate work against current source; no blind merge or closure; retain unresolved touch, migration and emulator issues. |

### Website / Hub, resources and Sync boundary

- Website branch `codex/nooir-tools-parity` at `75b9f1a`; implementation `35f69a0`. Mock pairing/session proof, origin/identity/capability/expiry/reconnect and bounded Sync/checkpoint mock peer. Focused 20/20 and production build reported passed. No live transport or durable Sync persistence.
- WebKit [48467593774](https://github.com/toshio2011/nooir-website/actions/runs/48467593774) failed. Owner's differential review against [47991691559](https://github.com/toshio2011/nooir-website/actions/runs/47991691559) found pre-existing row conversion and Android parity failures, no relevant converter/PWA/build changes. Offline shell/update prompt passed; intermittent synthetic waiting-worker lifecycle failure remains unresolved. Do not weaken parity thresholds or claim WebKit green.
- [Website #2](https://github.com/toshio2011/nooir-website/issues/2) trusted device contract: Website owns browser-local staging and conflict UX, firmware owns routes and durable device state. Maintainer workstream decision is manual handoff for 1.6.8 while trusted live transport/proof/authorization remains unfinished. Preserve direct integration on roadmap; no unauthenticated HTTP/WS writes, security bypass or destructive device tools.
- [Website #1](https://github.com/toshio2011/nooir-website/issues/1) and [PR #3](https://github.com/toshio2011/nooir-website/pull/3): unsigned C3 review candidate has 30 language packs, nine CPHY packs and one incomplete offline ZIP; all 40 payload size/hash entries verified per Website. X3/Original X4 only. Release signing key remains offline with release owner; canonical signing bytes, key lifecycle, current firmware compatibility and font/dictionary inventory remain gates. No unsigned publication/online install/deployment.
- CrossPoint Sync remaining: server endpoints, durable state/cursors, resumable bulk transfers and per-book/annotation reconciliation. Nearby software evidence is preserved; physical radio/coexistence tests remain.
- Nooir Hub integration follows the same trusted-device boundary; its own independent application roadmap is not modified by this firmware checkpoint.

### Completion order and release gates

1. Master: Plugin Hub intake, shared provider intake and integration reconciliation; coordinate contracts.
2. C3: Reader visual restoration and shared provider; freeze approved Realistic geometry pending owner acceptance.
3. S3: exact Pro touch QEMU, then profile registration/Classic validation; Picco: register/validate after shared gate. No duplicate builds or re-port of merged work.
4. Website: local-first staging/persistence/conflict UX and resource trust readiness where contracts allow; maintain compatibility issue tracking.
5. Integrate only validated slices; run consolidated five-device/five-format regression with exact-source captures. Complete memory, flash, stack, BLE, SD, recovery/OTA and physical acceptance separately. Finalize EN/MS guide and release packaging only against accepted source.
6. Reuse unchanged evidence, batch tests, minimize token consumption and repeated polling. Keep no-regression, security and acceptance criteria intact.

## 1.6.9 — proposed Folio Widgets / customizable Home

**Status: planned, not implemented.** Do not start this during the 1.6.8 completion phase.

Reference: [CrossInk-Bookorbit](https://github.com/agosez/CrossInk-Bookorbit) at inspected commit `762246f904789b9ae8d70fa9691be85cc74e25d8`; [Home guide](https://github.com/agosez/CrossInk-Bookorbit/blob/762246f904789b9ae8d70fa9691be85cc74e25d8/docs/bookorbit-home.md), [widget interface](https://github.com/agosez/CrossInk-Bookorbit/blob/762246f904789b9ae8d70fa9691be85cc74e25d8/src/components/themes/bookorbit/widgets/BookOrbitHomeWidget.h), [MIT license](https://github.com/agosez/CrossInk-Bookorbit/blob/762246f904789b9ae8d70fa9691be85cc74e25d8/LICENSE). Reference provides stateless widget registry, layout geometry, on-device and web editing, 4×6 grid, five tile sizes, 11 preset layouts, 20 documented widget choices, up to five pages and five user layouts. Treat these as reference capabilities, not guaranteed Nooir capacity.

### Requirements

- Optional Folio Widgets/Dashboard theme; preserve Main, Lite, Bookish, Realistic, Carousel and other existing themes and settings.
- Selectively adapt layout/registry/persistence and reuse Nooir local data. No BookOrbit account or backend dependency; offline-first.
- Configurable pages, responsive tile sizes, built-in/custom layouts, reorder/add/remove/reset, button and touch navigation; accessible focus and Light/Dark contrast.
- Widgets for current book/featured cover, Recent/Finished/library, progress, reading time, streaks/goals, calendar/heatmap, stats, highlights/journal, clock/weather and to-do. Only offer data-backed widgets; honest empty states.
- On-device editor and Nooir Website editor/preview; portable versioned import/export/share presets with bounded schema, capability filtering and safe recovery. Manual transfer fallback; live edits require approved trusted transport.
- Bounded fixed-capacity layout and persistence; stable IDs, migration/default fallback, atomic save/backup, invalid/overlapping tile rejection and deterministic selection/render geometry.
- Measure C3 flash and runtime heap/largest block/stack/render latency before committing scope. Reuse cache, renderer, stats stores and partial redraw. Reference removes KOReader Sync and X3/X4 OPDS for flash constraints; Nooir must not remove existing features merely to fit widgets.
- Respect MIT attribution and relevant third-party notices; record exact imported code provenance and review upstream dependencies. No wholesale fork migration.
- Validate all supported profiles, display sizes, rotation, button/touch, Light/Dark, no-data/large-library cases, offline behavior, corrupt settings, import/export, memory/performance and physical acceptance. No 1.6.9 release promise before feasibility.

### Proposed ownership after 1.6.8

Master owns architecture/budget/integration; C3 owns bounded shared theme/editor; S3/Picco own hardware-profile acceptance; Website owns browser editor/portable presets. Reuse existing components rather than separate frameworks. Record approved scope and acceptance before implementation.
