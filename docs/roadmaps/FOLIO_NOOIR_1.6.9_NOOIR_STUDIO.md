# Folio Nooir 1.6.9 — Nooir Studio: Make It Yours

**Design discussion: 2026-12-08 (MYT). Status: agreed product direction / deferred engineering roadmap.**
This is a future planning document, not an implementation authorization or release promise. Complete 1.6.8 integration, safe internal test BINs and physical acceptance first. Do not add this work to current Codex queues. Existing 1.6.8 requirements remain in their own roadmap; unfinished work is not silently downgraded or deferred. The backlog below is a parking lot, not a promise to ship everything in 1.6.9.

## Release boundary — upstream parity first (2026-12-08 owner clarification)

**1.6.8 = integration, stability and upstream compatibility. 1.6.9 = Nooir Studio and genuinely new extensions.** Do not classify an existing CrossInk/CrossPoint feature as new 1.6.9 work merely because its Nooir port is incomplete. Use the existing [1.6.8 enhancement checklist](https://github.com/toshio2011/folio-nooir/blob/codex/nooir-1.6.8-unified-integration/docs/roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md) and integration queue as the authoritative current scope. Reuse compatible upstream code/contracts with attribution rather than invent a competing ecosystem.

| Area | Remains in 1.6.8 planned scope | Genuine 1.6.9+ extensions (optional) |
| --- | --- | --- |
| CrossPoint Sync / CrossInk Nearby | Existing planned upstream parity: rich reading position, reading stats and sessions, per-book counters, bookmarks/clippings/annotations where covered by the upstream contract, bulk/incremental progress and planned book/folder transfer, conflict handling and Nearby position/statistics/transfer. Reconcile each client path against upstream and the checklist. | Additional Nooir-specific data such as optional preference, personal journal, tag/collection and favorite synchronization only after checking what upstream and the accepted baseline already support. |
| Plugin Hub | Existing planned CrossPoint-compatible SD package/runtime and browser/device surfaces, discovery, catalog, install/update/removal, compatible plugins, reader events and permissions subject to package trust, isolation, resource budgets and recovery gates. | Nooir Studio widget integration, additional declarative widget/data-provider capabilities, and other genuinely missing functionality. Native executable plugins remain research-only, not a promised release feature. |
| Resource delivery / companion connectivity | Current trust, compatibility, and safety requirements remain where scoped in 1.6.8. | Additional capabilities and resources beyond the accepted baseline, not a second implementation of existing contracts. |

**Status is not acceptance:** upstream API availability does not establish that every upstream firmware has a complete client, nor that Nooir has implemented or validated it. The 1.6.8 Nooir integration currently has progress/Nearby/global statistics foundations and local read-only Plugin Hub inspection; remaining sync and plugin capabilities are pending or security-blocked. No claim of completed parity or hardware acceptance. Do not enable remote installation or execution just to satisfy scope. If a planned capability cannot safely ship, require an explicit owner-approved carryover with blocker, preserved checkpoint, acceptance criteria and safe disabled/manual fallback; never silently move it to 1.6.9.

Upstream references checked for this clarification:
- [CrossPoint Sync API](https://github.com/crosspoint-reader/crosspoint-sync/blob/main/docs/API.md): extended position, bookmark/clipping deltas, progress batches/change feed, statistics/sessions and connectors. Server support and device client support are separate.
- [CrossInk plugin guide](https://github.com/uxjulia/CrossInk/blob/main/docs/sd-plugins.md): discovery, manual installation, Hub download/update, browser/device surfaces and uninstall.
- [CrossPoint SD plugins](https://github.com/crosspoint-reader/crosspoint-reader/blob/develop/docs/sd-plugins.md): shared manifests, browser job queue, device catalogs, capability negotiation and bundle installation.

## 1. Product direction

An optional Custom Home / Nooir Studio experience that reuses Folio Nooir's existing features rather than creating a separate application or replacing the original bookshelf. Simple by default, flexible when wanted. Keep all existing themes, Folio Main/Lite, reader behavior, global and per-book preferences, and existing user data compatible. No runtime widget overhead for users who keep the original Home. Reading stability, accessibility and responsiveness precede customization.

## 2. Layout contract

- Fixed logical 2-column × 3-row grid; maximum six visible built-in widgets, subject to measured device capacity.
- Widget spans: 1×1, 2×1, 1×2, 2×2, 1×3, 2×3 (width × height in cells). Example: one full-width Featured Book row above a bookshelf spanning two rows; alternatively a tall calendar beside two small utility widgets.
- No arbitrary pixel placement, overlapping cells, scrolling Home, or arbitrary executable widgets in the initial scope. Validate legal spans, minimum readable dimensions, orientation, screen size, font/UI scale and device capabilities. Do not silently clip or shrink text beyond readability. Reject incompatible edits and retain last-good layout; safe default for missing, invalid or unsupported configuration.
- Header: optional configurable time/date/battery/network/BLE indicators. Header and fixed dock are outside the six-cell budget.
- Book-heavy widgets initially limited to two active instances; a proposed conservative budget, not a measured hardware limit. Full-width for spine and carousel unless a compact variant passes readability/navigation tests. Featured, grid and utility widgets adapt visible content to allowed sizes. Actual row/widget/cached-image/heap budgets must be measured on C3 and S3 before acceptance; same logical grid on all five targets.
- No hidden or offscreen widgets allocating resources. Keep page/selection state independently for each visible book component. A layout may contain multiple instances of the same type if supported by measured limits; do not force unique widget types.

## 3. Mandatory navigation and accessibility

Library, Menu and Settings are always present and cannot be hidden. Menu provides access to every existing firmware feature, including Recent, Finished, Statistics, Journal, Calendar, To-Do, File Transfer, available resources and Plugin Hub, even if no corresponding widget is installed. No accidental loss of navigation or settings due to invalid layouts. Restore default is always reachable.

Physical buttons first: X3, Original X4 and X4 Classic have no touch; Pro and Picco must also work with their supported physical controls. Respect device mappings and existing short/long/repeat semantics. Define deterministic directional focus traversal using widget geometry, visible selection, entry/exit from nested book selection, and a route to dock/Back from every widget. No focus traps. Touch taps, swipe and long press on capable devices invoke equivalent existing actions. Normal Home hold on a book opens existing details/context actions; Customize Home is entered explicitly through Menu/Settings and uses separate edit controls. Do not repurpose book long-press as widget editing.

## 4. Built-in widget inventory and per-instance settings

Existing foundations are present in the 1.6.8 source, not proof of finished widgets or accepted hardware behavior. Share model/data/action interfaces and bounded renderers; do not maintain copies of feature logic.

| Widget | Existing foundation | Proposed configuration |
| --- | --- | --- |
| Featured Book / Details | Featured metadata and progress | Follow focused/linked book widget (default to current selection behavior), Last Read, Pinned Book; optional cover, title, author, format, progress/bar, chapter, reading time, estimated remaining time, last read and synopsis where available |
| Spine Bookshelf | SpineShelfPlanner and Main/Lite renderer | Library/Recent/Finished/selected books; sort, rows, appearance, decoration, finish, progress markers |
| Carousel | Existing 3/5-cover layouts | Source, sort, three/five covers where size allows, selection and progress |
| Book Grid | Existing cover-grid view | Source, sort, rows/columns, cover treatment, progress |
| Clock / Date | ClockWeatherSyncService | Digital/analog, date, 12/24-hour format, device clock support, low-frequency updates |
| Weather | WeatherStore, ClockWeatherActivity | Location, units, current/forecast, last update/staleness; cached and refresh only by approved policy |
| Reading Statistics / Streak | ReadingStatsStore, StatisticsSnapshot | Day/week/month, reading time, completed books, streak, goals/achievements if available |
| Calendar | Statistics date/calendar view | Normal calendar or reading heatmap, first day of week |
| Journal | ReadingJournalStore | Recent entries/reading history, time period, select entry to open original activity |
| To-Do | ToDoStore | Tasks, completion, filter, reading goals where supported |
| Quotes / Clippings | ClippingEntry and clipping storage | Selected or rotating saved passage, source, optional custom text |
| Bookmarks | Bookmark storage and existing activities | Recent or selected book, open original bookmark action |
| Picture | SleepComposer/image handling | Selected or random local image, crop/fit; cached conversion |
| Synopsis | SynopsisActivity | Linked selection, last read or pinned book; bounded text |
| Shortcuts | Existing activity/navigation registry | User-selected destinations; does not replace mandatory dock |

For every book widget preserve tap/Confirm to open, hold for existing detail/context actions, progress, sorting, navigation and original semantics. Do not fake unavailable metadata. Featured Book is independent: follow current focus or explicitly linked widget by stable instance ID; fallback to Last Read if source removed/absent; pinned missing book has safe empty/fallback state. Multiple featured instances possible within limits. Never confuse selected book with last read. Update only affected widgets when focus changes.

Each instance supports Use Global Settings or Customize This Widget. Independent content, appearance and layout overrides (e.g. Recent Bookish + White; Finished Realistic + Mixed). Preserve existing enum IDs and defaults, no settings cross-contamination; hidden options retain values. Use accepted 1.6.8 spine settings as baseline, not hypothetical features. Cover Art uses aspect-preserving crop to fill main spine body, not a squashed cover or tiny panel. Mixed deterministic per-book white/shaded/cropped artwork; independent of face-out cover arrangement. Decoration governs geometry, finish surface, appearance arrangement. If current approved bookshelf refinement cannot fit 1.6.8, retain isolated changes and review in future backlog; do not discard or force postponement of current readability/acceptance fixes.

## 5. Presets and Nooir Studio editor

Built-in immutable presets with device-validated variants:
- Folio Original: featured selection + signature shelf.
- Minimal: large current book and clock.
- Bookshelf: book-first full area.
- Dashboard: featured, clock, weather, reading stats.
- Gallery: picture and carousel.
- Reading Journal: featured, calendar, stats, tasks.

Select a preset to apply without manual editing. Custom edits fork into a personal preset rather than changing originals. Save personal presets, restore default, export/import versioned bounded declarative JSON; no private book library, identifiers/paths, credentials or reading history in a shareable preset by default. Validate imports and version, unknown types, duplicate IDs, spans, device fit, limits and atomic save/recovery. No executable packages. Basic device editing must work without touch; richer editor in Nooir Tools (mobile/desktop, previews for X3/OG X4/Classic/Pro/Picco, add/remove/reorder/resize, per-widget options, preview and export). Direct push requires existing trusted device API gates. Manual file export/import first if connected transport is unavailable. No cloud service dependency; marketplace is a later optional idea, not required for release.

## 6. Performance / safety contract

- Fixed-size layout records, bounded config and parser; choose byte limits after measuring. Witch Reader's 4 KiB example is a reference, not our established limit.
- Shared data snapshots, cover/thumbnail cache and existing renderer/geometry. No duplicate per-widget library scans, decodes, unbounded allocations, or full-screen buffers per widget. Prioritize input over lazy image loading. Release unused Home resources before reader entry; no page-turn regressions.
- Dirty-region/partial updates where supported by actual display driver, including linked Featured Book and focus; preserve Lite fast path and avoid ghosting. Keep current selection, no layout reflow during navigation. Lite uses tighter update/cache budgets, not arbitrarily missing essential functionality.
- Cached weather/statistics/calendar; no periodic full-library scan, always-on Wi-Fi, new sleep wakeups or unnecessary screen refreshes. Clock refresh policy based on hardware/idle; no continuous seconds redraw. Display stale state and let user manually refresh. No automatic remote fetching/executable widgets before approved permissions, trust, timeout and sleep budgets.
- Before/after matched exact-source measurements on X3, OG X4, X4 Classic, Pro, Picco: cold/warm Home open, input-to-visible feedback, cover cache misses, selection and linked updates, reader open/page turn/exit, peak/minimum/largest free heap, stack, PSRAM, app flash, 400+ library, sleep/standby/power, ghosting and battery. Respect existing agreed performance/BLE non-regression budgets and physical board safety gates; do not assume simulator timing predicts device latency.
- Test Light/Dark, orientation, small/large UI font, empty/missing books/covers, corrupt layout/recovery, save/reboot, all legal spans and invalid overlaps, multiple widgets, keyboard/touch traversal and long-press preservation. Capture actual screenshot evidence, exact source/profile manifests, full host/firmware/simulator regression at meaningful integration milestones, physical validation before stable. No reduction in mandatory tests to save tokens.

## 7. Phased delivery (after 1.6.8)

0. Freeze accepted 1.6.8 baseline and reuse its evidence; reconcile the 1.6.8 upstream parity checklist and actual per-device acceptance first. Record only explicitly owner-approved carryovers, separate from new Nooir Studio work.
1. Layout/configuration, presets, mandatory dock, focus and recovery with lightweight test widgets.
2. Extract/reuse book components, Featured linkage, per-widget overrides and existing context actions.
3. Add utility widgets with cached snapshots and bounded refresh.
4. Nooir Studio web editor, versioned offline import/export and optional trusted transfer.
5. Optimize and validate all five boards and user guides. Ship only accepted scope; park remaining features with explicit reasons.

C3/shared application owner implements shared components once; S3/Picco validate adapters; Master controls intake and acceptance; website owner implements editor using same versioned contract. Reuse existing tests and investigation; avoid repeated large audits and unrelated scope changes. Commit focused checkpoints, use Actions for heavy build evidence, preserve recovery on limited workspace/context. No new implementation assignment yet.

## 8. Reference implementation

Witch(hunt) Reader (MIT repository license; verify specific files/third-party attribution before reuse):
- https://github.com/jpirnay/witchhunt-reader/blob/master/docs/home-layout.md
- https://github.com/jpirnay/witchhunt-reader/blob/master/src/components/themes/lyra/HomeTilesLayout.h
- https://github.com/jpirnay/witchhunt-reader/blob/master/src/components/themes/lyra/HomeLayoutFile.cpp
- https://github.com/jpirnay/witchhunt-reader/blob/master/src/network/html/js/home-layout.js
- https://github.com/jpirnay/witchhunt-reader/blob/master/USER_GUIDE.md#31-home-screen

Its bounded rows, integer layout, fallback and button navigation are useful references. Nooir deliberately chooses a six-cell mergeable grid, mandatory Library/Menu/Settings, independent book widgets and existing Nooir identity. Do not port its whole application or automatic web-picture/plugin behavior without separate review.

## 9. Deferred ideas / parking lot beyond Custom Home

This is an inventory of previous discussions and known blocked/optional extensions, **not** an instruction to move current 1.6.8 scope. Reconcile against the final accepted 1.6.8 source before scheduling. A candidate already delivered in 1.6.8 is closed here, not rebuilt. Any blocked 1.6.8 item requires explicit owner decision and safe documented fallback before moving. Some older ideas are research-only and may land later than 1.6.9.

| ID | Candidate | Status / boundaries |
| --- | --- | --- |
| D01 | FB2 native reading | Previously deferred feasibility; reuse existing EPUB/layout and bounded XML work; consult prior PDF/FB2 investigation first. FB2 first if feasible. Not authorized yet. |
| D02 | PDF native reading | Research only; preserve conversion workflow in Nooir Tools/Hub; investigate bounded PDF rendering only if flash, heap, legal dependencies and stability permit. Prior PDFio/Expat feasibility references are leads, not selected architecture. Do not replace working formats. |
| D03 | Standalone Folio Nooir web emulator | Explicitly deferred. Actual firmware execution via existing eink-qemu/appropriate simulator, model/stable version/custom BIN selection, console, SD files and persistence, safe unsupported-image rejection. Per-board exact capability checks; Classic is not a Pro alias; no claim of device parity without tests. Keep separate from Nooir Tools raster conversion/editor. |
| D04 | Trusted resource delivery | Beyond accepted manual/local delivery: signed canonical catalogs, versioned translation/hyphen/font/dictionary packs, trust anchors, rotation/revocation, compatibility, bounded staging, rollback. Reuse existing repo/release assets; no duplicate resource repo. Additional font/dictionary collections only after licensing, device compatibility and storage/performance checks. Current 1.6.8 resource gates unchanged. |
| D05 | Nooir-specific Plugin Extensions | Only capabilities beyond accepted upstream-compatible Plugin Hub: optional declarative Nooir Studio widgets, widget data providers and additional reviewed integrations. Existing CrossPoint/CrossInk plugin discovery, catalogs, install/update/uninstall, browser/device/event surfaces and trust requirements remain in the 1.6.8 checklist; incomplete ports are not new 1.6.9 features. Remote operations stay disabled until safety gates pass. Native executable/ELF plugins remain research-only, not initial Custom Home. |
| D06 | Live companion integration | Trusted pairing/identity/revocation, capability discovery, transport and bounded operations across Nooir Tools/Hub; hosted HTTPS/local relay decision, real phone/browser validation, device-safe backup/restore/update. Existing manual file workflows remain. No unauthenticated remote writes. Link website issue #2. Do not supersede current 1.6.8 website work. |
| D07 | Nooir-specific Sync Extensions | Evaluate optional global/per-book preference sync, personal journal, ratings/favorites, tags/collections and any other genuinely missing data after upstream and accepted-baseline comparison. Existing planned CrossPoint Sync/Nearby parity (including per-book stats, bookmarks/clippings/annotation deltas, bulk/incremental reconciliation and planned resumable book/folder transfer) remains 1.6.8 work; no silent deferral. Preserve consent, conflict handling, deduplication, bounded memory and radio coexistence. |
| D08 | Further reading/performance research | Reuse earlier XTC/XTCH streaming/cache and SD/SPI research; larger-book endurance and page-turn optimization. XTCZ/LZ4 is speculative, no new format commitment. Evaluate C3 scalable fonts or richer shaping only if measured feasible and not required by current contract; preserve bitmap and Quran/Arabic correctness. |
| D09 | Additional hardware | Prioritize feasibility review of EEGO A4/A4 Lite and Metalio E-Ink 4; retain Murphy, LilyGo, Seeed and other candidates only after existing five-device acceptance and verified hardware access, license/SDK, flash/recovery, power/input/display/storage. No speculative support claim. Current Metalio investigation remains where scoped. |
| D10 | Additional upstream feature candidates | Audit actual accepted baseline before bringing forward older Quick Actions/OPDS ideas; if still absent and desired, assess bounded implementation. Do not duplicate existing actions/catalog support. Further upstream SDK changes require exact-board safety and non-regression review. |
| D11 | Optional bookshelf refinement carryover | If owner explicitly defers new Realistic decoration / full cropped Cover Art / Mixed finishes, preserve branch, screenshots and agreed spec; do not defer mandatory dark readability or current acceptance silently. |
| D12 | Expanded Nooir Studio | Optional community preset gallery, additional widget types, trusted remote content, more cells or scrolling only after initial bounded design is validated. No marketplace, external service or third-party plugin required for first release. |

Historical references / reconcile first:
- 1.6.8 [original roadmap](FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md), [enhancement checklist](FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md), [queue](../integration/QUEUE.md), [progress](../integration/PROGRESS.md), [resource contract](../integration/FOLIO_NOOIR_RESOURCE_PACK_CONTRACT_2026-12-04.md), [guide](../user-guide/en.md). Historical PDF/FB2 feasibility brief and emulator handover were discussed; recover prior evidence rather than re-audit blindly. Their current file availability is not verified here.
- Companion trust: https://github.com/toshio2011/nooir-website/issues/2
- INX visual reference: https://github.com/obijuankenobiii/inx/releases/tag/1.0.20-BETA (visual inspiration, no source reuse authorized).

### D09 — capability-based hardware expansion (2026-12-08, MYT)

Owner direction: evaluate EEGO and Metalio after 1.6.8 stabilization, using the accepted shared Folio Nooir application rather than a separate firmware ecosystem. This is a deferred feasibility backlog, not authorization to port hardware now.

- EEGO A4/A4 Lite: assess existing CrossPoint/CrossInk/FreeInk board profiles and simulator coverage against the accepted Nooir S3 baseline. Verify the exact variant, display, touch, frontlight, RTC, storage, battery/power, flash identity and recovery before enabling support.
- Metalio E-Ink 4: evaluate reuse of the existing ESP32-S3 foundation, with board-specific adapters. Metalio E-Ink 4 Plus uses ESP32-S31 and requires separate MCU/SDK/display/power/USB feasibility; do not assume S3 binary or driver compatibility.
- Capability-specific extensions: evaluate audio playback/audiobooks, Bluetooth audio, EPUB read-aloud/TTS, synchronized text/audio and Quran recitation, dictionary pronunciation, microphone voice notes/commands and haptic feedback. These are optional research candidates, not committed features. Verify codec, audio routing, offline/online processing, privacy, licensing, memory, power and reading/BLE coexistence first.
- Reuse shared reader/library/settings and Nooir Studio widgets where appropriate. Capability-gate menus, widgets and services; exclude unsupported drivers and feature code from other target builds. Preserve existing devices, persistence and downgrade behavior. Do not require audio hardware or network services for ordinary reading.
- Sequence: finish existing five-device 1.6.8 acceptance; inspect upstream source and prior Metalio investigation before any new implementation; validate exact board identity and recovery, then a basic reader port before optional audio/haptic extensions. No public support or release claim without physical acceptance.

References for later review: [Metalio E-Ink 4 official hardware](https://github.com/CloudZao/Metalio-E-INK4), [Metalio E-Ink 4 Plus official hardware](https://github.com/CloudZao/Metalio-E-INK4-Plus), [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk), [CrossPoint simulator](https://github.com/crosspoint-reader/crosspoint-simulator), [CrossInk A4 hardware reference](https://upd.dev/uxjulia/CrossInk/src/commit/eb68a7ddafe1b149b957dd681c64e29225ec3f3c/docs/development/eego-a4-hardware.md). Recheck exact upstream revisions and licenses at intake.

#### Audio reference register — deferred research (2026-12-08)

| Reference | What to investigate | Evidence / limitations |
| --- | --- | --- |
| [CrossPoint Metalio port #3825](https://upd.dev/daveallie/crosspoint-reader/commit/a68548d9c43793b90cff8e7bf8a8da735c1535e1) | Board support and haptic integration | Hardware port, not proof of an audio player. |
| [CrossPoint audiobook discussion #222](https://github.com/crosspoint-reader/crosspoint-reader/discussions/222) | Prior scope decision and community requirements | Historical discussion; recheck current status. |
| [CrossInk](https://upd.dev/uxjulia/CrossInk) | Shared hardware and reader capabilities | No confirmed audiobook/TTS feature in this review. |
| [FreeInk SDK Metalio support notes](https://github.com/Free-Ink/freeink-sdk/blob/aef1a6c89e36f331b2e1aacbbf7ce0debdeb732a/docs/metalio-eink4-support.md) and [simulator notes](https://upd.dev/crosspoint-reader/crosspoint-simulator/blame/commit/1915ee0a15564c3f49d74fa2334f773f282c5364/docs/metalio-eink4.md) | Capability abstraction, board sequencing, audio/mic interfaces and simulation limitations | Verify actual implemented drivers; do not infer audio readiness from capability declarations. |
| [Metalio E-Ink 4 stock source](https://github.com/CloudZao/Metalio-E-INK4) | I2S microphone, external Bluetooth audio module, PA/source routing, cloud ASR/TTS | Manufacturer reference; separate cloud voice from offline read-aloud. |
| [Metalio Plus stock source](https://github.com/CloudZao/Metalio-E-INK4-Plus) and [audio app development notes](https://github.com/CloudZao/Metalio-E-INK4-Plus/blob/main/tools/elf_app/DEVELOPMENT.md) | ESP32-S31 audio, Ogg Opus/PCM WAV and SD playback interfaces | Separate MCU/SDK; not automatically portable to S3. |
| [DoceInk](https://github.com/Faga250885/Doceink) | Regular S3 Metalio audiobook playback, chapter/position handling and voice recording | Firmware/download project; confirm source availability, license and supported codecs before reuse. |
| [DuoReader v2.0 report](https://www.reddit.com/r/ereader/comments/1yav7vr/audiobooks_offline_texttospeech_metalio_eink_4/) and [background/Bluetooth audio report](https://www.reddit.com/r/ereader/comments/1y8emtt/immersive_reading_now_kinda_possible_with_metalio/) | MP3/WAV background audio, offline TTS and Bluetooth output | Community demonstrations on Metalio Plus; source/license/engine not verified. |
| [INX](https://github.com/obijuankenobiii/inx) and [Metalio Plus audiobook announcement, 6 Dec](https://www.reddit.com/r/MetalioEreader/comments/1yeg0yp/its_gorgeous_its_fast_its_inx/) | Audiobook UX and reader coexistence | Announcement/community evidence, not accepted source or a released feature claim. |
| [InkFollowPoint](https://github.com/gittezla/InkFollowPoint-Firmware) | Phone-assisted audiobook/text position synchronization | Research lead; verify protocol, source/license and alignment approach. |
| [CrossMux Metalio engineering notes](https://github.com/0x1abin/crossmux/blob/main/docs/engineering/metalio-eink4.md) | Audio routing and hardware capability exclusions | Explicitly leaves audio/mic disabled; codec/module control requires a separate port. |

At intake, pin exact source revisions and licenses, distinguish downloadable firmware from reusable source, and compare existing implementations before writing new code. First establish a safe basic board port; then evaluate bounded playback, resume/chapter handling, concurrent reading, Bluetooth audio and power/heap measurements before TTS or speech features. Do not duplicate existing drivers or introduce these tasks into 1.6.8.

## 10. Backlog maintenance

For every new deferred idea record date, scope, owner decision, reference/evidence, dependencies, acceptance and status (idea / research / approved / implemented / accepted / superseded). Never equate backlog inclusion with approval. On 1.6.8 closure, record actual shipped items and review carryovers before starting 1.6.9. Keep unrelated Nooir Hub/Mihon and Nooir Live roadmaps separate. No firmware change, merge, release, build or new task is triggered by this document.
