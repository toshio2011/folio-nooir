# Folio Nooir 1.6.8 integration progress

Updated: 2026-12-05
Branch: `codex/nooir-1.6.8-unified-integration`
Implementation checkpoint: queue dependency update at `7d1fc72f5e14d11bdbbc1fbb851419b50ad93405`; source validation at `f028c42a227cfdf388d185740e6a9b9bd864e6c2`
Scope: one shared application foundation with distinct C3/S3 hardware adapters. This is development source, not a firmware candidate or release authorization.

## Current task and phase

Workspace recovery and exact-source validation are restored. Continue the shared Reader publisher-font chooser, five-device hardware boundary and three-way audit; the authoritative queue now tracks cross-workstream settings and secure device-communication contracts.

## Completed and ongoing work

- Added the shared Reader menu and device callback boundary at `f3003eb`; the branch tip also adds a compile-time five-model hardware profile and source audit at `178ddc6`.
- Enabled branch-specific pushes in the existing C3 workflow. Added the unified branch to the existing SDL2 workflow; it runs separately and the C3 workflow excludes simulator-only files.
- The first exact C3 and SDL2 builds found two issues in shared Reader wiring: a missing adapter include, then construction with `shared_ptr<Epub>` where the adapter requires `Epub&`. Fixed these in `63f5a64` and `f028c42`; exact-source reruns are in progress.
- Preserved the existing dirty checkout and SDK changes. Removed only the reproducible 1.1 GiB SCons object cache at `.cache/build-20261120_04_fresh`; the original WIP snapshot checksum still matches and the workspace now has about 1.1 GiB free.
- Preserved the dirty WIP snapshot in approved private recovery storage and verified its fresh-clone retrieval, checksums and complete file manifest. The archive workflow and credential scope were unchanged; private archive identifiers and hashes are intentionally omitted from this public integration report.
- Added [DEVICE_CAPABILITY_MATRIX.md](DEVICE_CAPABILITY_MATRIX.md) to reconcile the five model profiles, touch policy, renderer capability and hardware ownership. It marks remaining profile and adapter adoption as pending.
- The isolated integration checkout is writable and not blocked by ENOSPC. The original dirty checkout remains preserved with a checksummed snapshot and verified private recovery copy. Local Git push lacked credentials; queue docs were committed to the integration branch through the GitHub contents connector after fetching the current blob and reconciling concurrent updates.
- GitHub tools expose workflow-run reads but not `workflow_dispatch`. The existing integration-branch push filters successfully triggered exact-source Actions validation; no desktop workflow dispatch was needed.

## Latest validation

- Pre-fix exact source `178ddc6`, Actions run [47483761897](https://github.com/toshio2011/folio-nooir/actions/runs/47483761897): host regression passed 995/995 (10 existing evaluation tests were skipped); the C3 compile failed because the Reader omitted the adapter header, so QEMU did not run. No firmware memory result was produced.
- The SDL2 run on the pre-fix tree [47484814733](https://github.com/toshio2011/folio-nooir/actions/runs/47484814733) failed the X3 and X4 simulator builds on the same missing declaration.
- Exact-source run for `63f5a64`: host regression passed 995/995 (10 existing evals skipped); SDL2 failed both profiles on the `shared_ptr<Epub>` constructor mismatch, so C3/QEMU are not validation of `f028c42`.
- Exact-source host regression at `f028c42` passed 995/995 (10 existing evaluation tests skipped); artifact [15918183614](https://github.com/toshio2011/folio-nooir/actions/runs/47485411837/artifacts/15918183614), SHA-256 `42890dd10e3d81e26cbe11564d8b5b982ce4e9cf74f4f07ec09318ba75fcac5c`.
- Exact-source SDL2 at `f028c42` passed both X3/X4 simulator builds and the headless navigation/five-format checks; artifact [15917638688](https://github.com/toshio2011/folio-nooir/actions/runs/47485411854/artifacts/15917638688), SHA-256 `933e85001cb81afdeee93e5d7a2ac30720fcf83cc36e15bbd14c7dc3a5de3882`.
- Exact-source C3 workflow [47485411837](https://github.com/toshio2011/folio-nooir/actions/runs/47485411837) passed host regression, Original X4 production and QEMU-visible profile builds, and QEMU boot smoke to the app marker. Matched firmware metrics recorded in `QUEUE.md`: flash 5,881,007/6,553,600 B (+15,360 B versus baseline), static RAM 69,532/327,680 B (+8 B); Reader object +24 B. Native TTF/OTF renderer symbols were absent. No physical acceptance is claimed.
- The C3 chooser memory delta and ELF symbol evidence for native-font compile-out remain unmeasured pending a successful firmware artifact. C3 still passes no publisher-font callback and has `publisherFonts == false`; the C3 adapter path allocates no catalog when this capability is unavailable. No physical acceptance is claimed.

## Unpublished changes and recovery

- The integration branch has no uncommitted source changes; the Reader include fix is published at `63f5a64`.
- The stale checkout still contains dirty/untracked work including four SDK paths. A checksummed local snapshot and verified private recovery copy are retained; no source cleanup was done.

## Blockers and dependencies

- Record strict device-specific regression gates only after matched baseline measurements. Continue S3/Picco chooser integration through existing streamed adapters; settings compatibility is tracked as S-1 in `QUEUE.md` and coordinated on [PR #4](https://github.com/toshio2011/folio-nooir/pull/4).
- Website/Hub connectivity is tracked as C-1 in `QUEUE.md` and [nooir-website issue #2](https://github.com/toshio2011/nooir-website/issues/2). Existing unauthenticated LAN HTTP/WebSocket is not trusted pairing. This gates only device-connected website/hub slices; unrelated work continues.
- S3/Picco still need to consume the shared chooser callback through their existing streamed adapters; coordination remains on [PR #4](https://github.com/toshio2011/folio-nooir/pull/4).
- Workstream E owns public resource distribution. Signing, trust anchors, approved origins and rollback remain coordination items; online installation stays disabled.

## Remaining roadmap and next steps

1. Continue the C3/S3/Picco source/SDK audit and reconcile the machine-readable device capability matrix with the five-model profile boundary.
2. Record exact-source build and memory results; make a minimal follow-up only if the adapter include reveals another compile/link issue.
3. Continue shared Sync/Nearby, Plugin Hub, resource/OTA trust and release notes, journal/statistics/annotations, Dark Mode consistency, library performance and BLE/UI work.
4. Keep S3/Picco adapters and SDK pins separate; no wholesale workstream merge. Preserve C3 bitmap rendering, settings/SD compatibility and all existing evidence.

## Decisions requiring approval

None currently. Physical acceptance, stable merge and public release remain outside this checkpoint.
