# Folio Nooir 1.6.8 — controlled multi-device convergence

Status: phase 0, isolated integration branch. Not a firmware candidate or release authorization. Created 2026-12-05. The aim is one shared application revision, distinct hardware capabilities and separately accepted firmware outputs, without rewriting the reader.

## Frozen input references (audit snapshots, not acceptance claims)

| Workstream | Source revision | Role |
| --- | --- | --- |
| C3 | 13ec6a5103ba819690e6c80f69c19031da567e13 | Shared application and C3 memory policies; provisional integration base |
| S3 | 4eae0d356ed1875c52c9666497bd3fa9ec0a2afc | Pro/Classic board, font renderer and hardware lifecycle |
| Picco | e2d9e906b9e06e412023aec77b368a1d4b0290fc | Picco board, partition, SD, touch, power and common S3 adaptations |
| Master coordination | 40c627b93a5b9da4056b15c3af9bbfd85290d82d | Coordination record |

These snapshots contain changes still awaiting exact-source validation. Before importing any feature, identify the latest accepted source and matching evidence. Do not reset or replace active workstreams; preserve unpublished changes and archive unique evidence before any workspace cleanup. The public 1.6.7 release stays unchanged.

## Initial source audit

- C3 and S3 share ancestor 5696a555f9f741e8b80c7360d26a74129750610d. C3 has 129 unique commits, S3 132. C3 and Picco share that ancestor with 129 and 207 unique commits respectively. S3 and Picco share b3abc55c796ed64bd7efa778b4e445eb3aa4b869, with 78 and 153 unique commits. Counts include tests and docs, not independent features. GitHub comparison returns at most 300 changed files, so a local full three-way audit is required.
- C3 already has gh_release_nooir168_dev_x4, gh_release_nooir168_qemu_x4, simulator_x3 and simulator_x4. Its current firmware supports runtime X3/X4 board selection; do not invent a separate X3 binary or remove runtime detection without evidence.
- S3 has nooir167_x4pro, nooir167_x4classic, experimental BLE profiles and corresponding simulator profiles. Picco adds nooir167_picco_exp, simulator_nooir167_picco and partitions_picco.csv. Preserve Picco app offset, partition layout, device identity and write guards.
- C3 has the freeink-sdk submodule; S3 and Picco additionally have freeink-sdk-s3, pointing to the same fork but potentially distinct revisions. Audit gitlinks, patches, SDK scripts and API compatibility before unification. Do not collapse pins or change SDK versions merely for simplicity.
- Overlapping changes include platformio.ini, EpubReaderActivity, graphics rendering, storage HAL, settings and output scripts. Use explicit three-way review, not wholesale file replacement.
- Reference CrossPoint and CrossInk for architecture patterns only; preserve Nooir behavior, licenses and provenance.

## Integration order

1. Phase 0: record exact clean checkpoints, local changes, SDK pins and archive checksums. Obtain complete three-way source delta; classify each hunk as shared application, hardware adapter, test/tooling, or conflict. Record baseline per-profile flash, static RAM, runtime internal heap, largest free block, stack and timings. Recover workspace capacity safely first.
2. Phase 1: port build profiles and board capability boundaries into the provisional C3 base; retain distinct SDK pins, toolchain configuration, source exclusion, existing partition files and output identity. Build each target separately before enabling additional features. If this base proves unsuitable, document an alternative based on measured conflict scope; never force-push existing branches.
3. Phase 2: reconcile shared settings, persistence, theme/library/journal, reader actions and publisher-font chooser with S3/Picco adapters. Use existing models and stable IDs. Keep native rendering compile-gated on C3. Reconcile CFF layout/draw fix only after exact-source visual evidence; fix Picco fixture and lifecycle tests separately.
4. Phase 3: consume shared sync/Nearby, plugin, resources and OTA work incrementally. Separate protocol/model from transport, memory and hardware installers. Preserve signing, target checks and locked flashing until independently accepted.
5. Phase 4: full cross-device acceptance and feature matrix; keep active source branches as recovery points. No public build, stable merge, physical write or release without explicit approval.

## Non-regression rules

- Preserve C3 bitmap rendering, Folio Lite partial redraw, SPI byte fallback and array optimization, BLE-off inertness and existing measured BLE admission floors (98,304 free / 36,852 largest where applicable), cache ownership and Reader-exit reclamation. These C3 floors are not automatically applied to S3.
- Unsupported heavy features must compile out, not merely be hidden. Inspect map/symbols and static allocation. No PSRAM assumptions on C3. Use per-device memory budgets and runtime admission rather than a universal threshold.
- Preserve S3 streamed TTF/CFF, bounded SD/PSRAM font/cache lifetimes, distinct Pro/Classic input and display policies; preserve Picco HalFile ownership, GPIO6, touch/tilt/frontlight/charger and stock recovery protections.
- Match performance measurements on equivalent books, hardware, settings and build profiles; compare flash/DRAM/IRAM, peak internal and external heap, largest block, stack high water, first/cached page times, CBZ prefetch, 400+ library, repeated reader entry/exit, BLE/Web/sleep and power. Establish numerical budgets before accepting regressions; do not claim physical results from mocks or QEMU.
- Validate all five hardware models even if C3 uses one common binary. Validate EPUB/TXT/XTC/XTCH/CBZ, settings/progress migration, malformed input, recovery and long sessions. Track host, firmware compile, simulator and physical results separately. Complete the X4 Pro and BOOX Picco touch UI compatibility audit across the existing 1.6.8 screens and record simulator interaction/screenshot evidence separately from physical acceptance.
- Touch-capable profiles must preserve natural touch interaction alongside physical controls; do not degrade them to button-only navigation. Audit per-screen taps, long-press, target sizing, paginated swipes, orientation mapping, hints, configurable gestures and touch lock using the existing FreeInkUI/MappedInputManager guidance. Do not add a parallel UI framework; preserve Folio Lite and device memory/performance policies.
- No indiscriminate workspace cleanup, hidden dependencies, TLS bypass, unapproved partition changes, unsafe automatic merges or repeated unchanged full CI failures. Preserve exact BIN/ELF/MAP, checksums and logs. Device-facing Website Toolkit, flashing, backup/restore, debugging and recovery safeguards are tracked per board in [UPSTREAM_HARDWARE_COMPATIBILITY.md](UPSTREAM_HARDWARE_COMPATIBILITY.md) and the [1.6.8 completion matrix](../roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md). Keep device write/restore/recovery operations disabled until exact-model safety evidence is accepted; browser tooling remains Website-owned.
- Shared application owner C3; reusable S3 hardware and native rendering owner S3; Picco adapter owner Picco. Integration branch consumes reviewed increments from each; it is not a fourth independent implementation. Website stays independent, follows shared resource/OTA contracts, does not wait for convergence to finish conversion parity. Website owns browser-side Device Toolkit implementation; firmware transport and write operations remain behind the existing Website issue #2 contract and per-device safety gates. Browser tooling does not authorize or implement device firmware writes by itself.
- Shared UI ownership: C3 implements common application UI; master coordinates bounded intake, cross-device compatibility/performance and visual acceptance. Do not duplicate shared UI implementation in integration; apply this rule to future shared UI work.

## Completion gate

One integrated source revision, a documented feature/capability matrix, independently identifiable outputs per supported hardware family/board, passing appropriate tests and explicit physical acceptance. Existing C3-only public users must retain compatible settings and reading stability. A successful build alone is not completion.

No production code changed in phase 0. Next action: complete three-way SDK and source delta audit, then introduce the smallest reviewed build-profile/adapter integration increment with exact-source baseline comparison.
