# Folio Nooir 1.6.8 integration progress

Updated: 2026-12-05
Branch: `codex/nooir-1.6.8-unified-integration`
Implementation checkpoint: `f028c42a227cfdf388d185740e6a9b9bd864e6c2`
Scope: one shared application foundation with distinct C3/S3 hardware adapters. This is development source, not a firmware candidate or release authorization.

## Current task and phase

Recover the workspace safely and establish exact-source regression, firmware, QEMU and SDL2 validation for the shared Reader publisher-font chooser, while advancing the five-device hardware boundary and three-way audit.

## Completed and ongoing work

- Added the shared Reader menu and device callback boundary at `f3003eb`; the branch tip also adds a compile-time five-model hardware profile and source audit at `178ddc6`.
- Enabled branch-specific pushes in the existing C3 workflow. Added the unified branch to the existing SDL2 workflow; it runs separately and the C3 workflow excludes simulator-only files.
- The first exact C3 and SDL2 builds found two issues in shared Reader wiring: a missing adapter include, then construction with `shared_ptr<Epub>` where the adapter requires `Epub&`. Fixed these in `63f5a64` and `f028c42`; exact-source reruns are in progress.
- Preserved the existing dirty checkout and SDK changes. Removed only the reproducible 1.1 GiB SCons object cache at `.cache/build-20261120_04_fresh`; the original WIP snapshot checksum still matches and the workspace now has about 1.1 GiB free.
- Archived the WIP snapshot to the approved private LFS repository and verified the corrected immutable v2 package from a fresh clone. See [private archive v2](https://github.com/toshio2011/nooir-artifact-archive/tree/main/folio-nooir/c3/checkpoints/2026-12-05-7f4d3f4-recovery-v2). The archived payload SHA-256 is `0c54f0784c351c946db7b125361c7817c2fe0b80fcd86424e1623f282d472e68`; it contains the original 92-file snapshot with SHA-256 `8edf9b1cf460098220ddd246517eaabd0f6e1025dde46655528e3257ecad5b72`. Fresh-clone verification checked the LFS object, ZIP, inner checksum and all 92 manifest hashes. Archive workflow and credential scope were unchanged.
- Added [DEVICE_CAPABILITY_MATRIX.md](DEVICE_CAPABILITY_MATRIX.md) to reconcile the five model profiles, touch policy, renderer capability and hardware ownership. It marks remaining profile and adapter adoption as pending.
- Current local checkout is the stale dirty `/workspace/folio-nooir`; the previously reported isolated path `/workspace/folio-nooir-unified-integration` is absent in this environment. Local CMake, Ninja and PlatformIO remain unavailable; use branch-triggered Cloud Actions.

## Latest validation

- Pre-fix exact source `178ddc6`, Actions run [47483761897](https://github.com/toshio2011/folio-nooir/actions/runs/47483761897): host regression passed 995/995 (10 existing evaluation tests were skipped); the C3 compile failed because the Reader omitted the adapter header, so QEMU did not run. No firmware memory result was produced.
- The SDL2 run on the pre-fix tree [47484814733](https://github.com/toshio2011/folio-nooir/actions/runs/47484814733) failed the X3 and X4 simulator builds on the same missing declaration.
- Exact-source run for `63f5a64`: host regression passed 995/995 (10 existing evals skipped); SDL2 failed both profiles on the `shared_ptr<Epub>` constructor mismatch, so C3/QEMU are not validation of `f028c42`.
- Exact-source host regression at `f028c42` passed 995/995 (10 existing evaluation tests skipped); artifact [15918183614](https://github.com/toshio2011/folio-nooir/actions/runs/47485411837/artifacts/15918183614), SHA-256 `42890dd10e3d81e26cbe11564d8b5b982ce4e9cf74f4f07ec09318ba75fcac5c`.
- Exact-source SDL2 at `f028c42` passed both X3/X4 simulator builds and the headless navigation/five-format checks; artifact [15917638688](https://github.com/toshio2011/folio-nooir/actions/runs/47485411854/artifacts/15917638688), SHA-256 `933e85001cb81afdeee93e5d7a2ac30720fcf83cc36e15bbd14c7dc3a5de3882`.
- The exact-source C3 workflow [47485411837](https://github.com/toshio2011/folio-nooir/actions/runs/47485411837) is compiling the production profile; QEMU and memory results are pending.
- The C3 chooser memory delta and ELF symbol evidence for native-font compile-out remain unmeasured pending a successful firmware artifact. C3 still passes no publisher-font callback and has `publisherFonts == false`; the C3 adapter path allocates no catalog when this capability is unavailable. No physical acceptance is claimed.

## Unpublished changes and recovery

- The integration branch has no uncommitted source changes; the Reader include fix is published at `63f5a64`.
- The stale checkout still contains dirty/untracked work including four SDK paths. It was preserved in `/workspace/folio-nooir-unpublished-wip-2026-12-05.tar.xz` with sidecar SHA-256 `8edf9b1cf460098220ddd246517eaabd0f6e1025dde46655528e3257ecad5b72`, and now has a fresh-clone-verified private recovery copy. No source cleanup was done.

## Blockers and dependencies

- Await exact `63f5a64` host, C3 production/QEMU and SDL2 results. If successful, compare flash/static RAM with the matched C3 baseline at `13ec6a5` and inspect the ELF for unsupported native-font symbols.
- S3/Picco still need to consume the shared chooser callback through their existing streamed adapters; coordination remains on [PR #4](https://github.com/toshio2011/folio-nooir/pull/4).
- Workstream E owns public resource distribution. Signing, trust anchors, approved origins and rollback remain coordination items; online installation stays disabled.

## Remaining roadmap and next steps

1. Complete the C3/S3/Picco source and SDK audit and reconcile the machine-readable device capability matrix with the five-model profile boundary.
2. Record exact-source build and memory results; make a minimal follow-up only if the adapter include reveals another compile/link issue.
3. Continue shared Sync/Nearby, Plugin Hub, resource/OTA trust and release notes, journal/statistics/annotations, Dark Mode consistency, library performance and BLE/UI work.
4. Keep S3/Picco adapters and SDK pins separate; no wholesale workstream merge. Preserve C3 bitmap rendering, settings/SD compatibility and all existing evidence.

## Decisions requiring approval

None currently. Physical acceptance, stable merge and public release remain outside this checkpoint.
