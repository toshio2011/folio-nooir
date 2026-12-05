# Folio Nooir 1.6.8 integration progress

Updated: 2026-12-05
Branch: `codex/nooir-1.6.8-unified-integration`
Implementation checkpoint: `411c16681164cac1b65a1e2fb045aafb655c65fd`
Validation source: `411c16681164cac1b65a1e2fb045aafb655c65fd`
Scope: shared application foundation, C3 memory policy, and distinct C3/S3 hardware adapters. This remains development work; no stable merge or release is authorized.

## Current task and phase

The five-model profile now records app-facing hardware capabilities, with exact-source host, C3, QEMU and SDL2 validation complete. Continue the three-way audit, shared settings reconciliation and S3/Picco adapter adoption while progressing the independent roadmap.

## Completed and ongoing work

- Added `hasPhysicalButtons`, `hasTouchscreen`, `hasTiltSensor` and `hasFunctionSwitch` to `NooirDeviceProfile::Profile`, with tests across all five models. The table encodes product capabilities only; hardware initialization, pins, storage and lifecycle stay adapter-owned.
- Reused the existing C3 and SDL2 GitHub Actions workflows. The new source checkpoint did not change SDK gitlinks or create a competing CI workflow.
- Removed only the reproducible 1.1 GiB SCons object cache to relieve ENOSPC. About 1.1 GiB is free. The stale dirty checkout and four SDK paths remain untouched. Its `dependencies.lock` is present and unchanged in both that checkout and this integration branch; no deletion was found or accepted.
- The dirty WIP snapshot is checksummed, preserved in approved private recovery storage and verified from a fresh clone. The archive workflow and credential scope were unchanged.
- The coordinator reports an isolated integration checkout, but it is absent in this task instance. `/workspace/folio-nooir` remains at `7f4d3f487caaed56fbbefa82798383425db3fac0` with 83 dirty/untracked paths. Local CMake, Ninja and PlatformIO are unavailable. Default-sandbox access to proxy port 8080 fails; GitHub Actions and connector operations provided the validation and branch updates.

## Latest validation

- Exact-source Actions run [47488488061](https://github.com/toshio2011/folio-nooir/actions/runs/47488488061), head `411c166`: host regression passed 997/997; Original X4 C3 production and QEMU-visible builds passed; firmware QEMU boot reached the app hardware-discovery marker.
- Exact-source [SDL2 run 47488488095](https://github.com/toshio2011/folio-nooir/actions/runs/47488488095), head `411c166`: X3/X4 simulator builds and headless navigation/five-format checks passed.
- Pinned environment: Python 3.12.10 and PlatformIO Core 6.1.19; C3 SDK pin unchanged. C3 app usage is 5,881,007/6,553,600 B flash (89.7%) and 69,532/327,680 B static RAM (21.2%). These match the validated `f028c42` chooser checkpoint; the new profile metadata added no measured flash or static-RAM increase.
- Current C3 build still compiles shared chooser/CSS discovery/resource-adapter metadata. X3 and Original X4 advertise `nativeFonts=false`; the C3 callback is null, so the chooser is not exposed. No FreeType/TTF/OTF renderer translation unit appears in this build log. The last ELF native-renderer symbol scan was performed at `f028c42`; no renderer source changed afterward. The chooser delta at that checkpoint was +15,360 B app flash, +8 B static RAM and +24 B per Reader object versus `13ec6a5`. No physical heap telemetry or device acceptance is claimed.
- New Actions artifacts (host `15919182293`, firmware `15920490367`, QEMU input `15920550123`, QEMU boot `15919693220`, SDL2 `15919871234`) have recorded SHA-256 digests in the run artifacts. They remain on Actions through 2027-03-05 and are not copied to private LFS.

## Unpublished changes, blockers and dependencies

- The integration source checkpoint is published as `411c166`; there is no unpublished integration-branch diff. The stale checkout still has dirty WIP and SDK changes, preserved locally and in the verified private recovery copy.
- S-1 remains open: C3, S3 and Picco Reader settings stores differ. Agree the field/key/default and legacy migration matrix with fixtures before adopting the shared store or chooser preferences on S3/Picco.
- S3/Picco have not yet consumed the shared chooser callback. Their streamed native-font adapters remain separate; no C3 native renderer is planned.
- C-1 remains open for authenticated Website/Hub pairing, trusted origins and capability discovery. Online resource installation stays disabled until the catalog trust/transport/rollback contract is validated.
- Remaining implementation includes Sync/Nearby interoperability and resumable flows, bounded Plugin Hub, OTA/release notes, journal/statistics/heatmaps/streaks/annotations, Dark Mode consistency, library performance, BLE/UI polish, and the resource/website trust contract.

## Next steps and approvals

Continue independent shared features while coordinating S-1 and C-1 on PR #4 and Workstream E issue #2. Preserve C3 bitmap rendering, Folio Lite performance, BLE budgets and separate SDK pins. No approval is needed for the current development slices. Physical acceptance, stable merge, partition changes and public release remain deferred.
