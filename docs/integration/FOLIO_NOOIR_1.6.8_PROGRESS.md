# Folio Nooir 1.6.8 — progress

Updated: 2026-12-05  
Implementation source checkpoint: `f3003eb9acda7989ea0ed58388a0a69155474937`  
Scope: shared application features and C3 memory optimization. This is an integration checkpoint, not a firmware candidate or release authorization. The initial convergence plan is in [FOLIO_NOOIR_1.6.8_UNIFIED_INTEGRATION.md](FOLIO_NOOIR_1.6.8_UNIFIED_INTEGRATION.md).

## Current task and phase

Phase 0 source/SDK audit remains open. The shared publisher-font chooser is now wired as an isolated application slice on the C3-based integration branch. It awaits exact-head validation and S3/Picco adapter adoption.

## Completed and ongoing work

- Published `f3003eb`: shared Reader menu visibility is capability/callback/catalog gated; chooser uses the shared model; stable per-book family ID persists before the device callback; successful selection requests one common reflow.
- C3 defaults to no publisher-font callback and `publisherFonts == false`; its bitmap renderer remains, with no FreeType dependency. Catalog allocation is deferred unless capability and callback are supplied.
- Ongoing: complete three-way C3/S3/Picco source and SDK audit; have S3 and Picco consume the callback through their existing streamed adapters; continue shared Sync/Nearby, Plugin Hub, resources, OTA, journal, statistics, annotations, Dark Mode, library performance, and BLE/UI work.

## Unpublished changes

No new integration source diff is unpublished: the chooser slice is on the branch. The separate stale local checkout still has dirty/untracked WIP, including four SDK paths. It remains preserved in a checksummed local snapshot; no cleanup or upload was done.

## Latest validation

- Exact source checkpoint `f3003eb`: no Actions run exists. The C3 cloud workflow does not push-trigger on this branch; it requires manual dispatch.
- Parent validation at `13ec6a5` ([Actions run 47476056607](https://github.com/toshio2011/folio-nooir/actions/runs/47476056607)): host regression passed 991/991; Original X4 C3 production and QEMU-visible profiles compiled; QEMU boot reached the app marker. Baseline was 5,865,647 / 6,553,600 app-flash bytes (89.5%) and 69,524 / 327,680 static RAM bytes (21.2%). These figures predate `f3003eb`; its flash, runtime heap, largest block and performance delta are unmeasured.
- No physical-device acceptance is claimed.

## Blockers and workspace

The workspace is full. Shell startup failed with ENOSPC while creating a sandbox mount marker; the Cloud desktop could not initialize for manual Actions dispatch for the same reason. The local checkout is stale/dirty, with no safe room for builds; local CMake and PlatformIO are unavailable. GitHub connector reads/writes still work. The manual workflow has not been dispatched.

## Dependencies

- S3 and Picco need to pass `DeviceAdapterCallbacks` through their Reader entry points and connect the callback to their existing streamed native-font adapter. Coordination is tracked in [PR #4](https://github.com/toshio2011/folio-nooir/pull/4).
- Workstream E owns public resource distribution. Signing, trust anchors, approved origins and rollback remain coordination items; online installation stays disabled.

## Next steps

1. Recover workspace capacity safely without deleting preserved WIP.
2. Run exact-source host, C3 firmware, QEMU and SDL2 validation, then measure C3 flash/map and runtime memory deltas.
3. Get S3/Picco review of callback lifetime, stable family ID and reflow behavior; record their adapter commits and evidence.
4. Continue Sync/Nearby and remaining shared roadmap work independently; refresh the completion matrix and this report at each meaningful checkpoint.

## Decisions requiring approval

None currently. Physical acceptance, stable merge and public release remain outside this checkpoint.
