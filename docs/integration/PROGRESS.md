# Folio Nooir 1.6.8 integration progress

Updated: 2026-12-05
Branch: `codex/nooir-1.6.8-unified-integration`
Implementation checkpoint: queue dependency update at `7d1fc72f5e14d11bdbbc1fbb851419b50ad93405`; source validation at `f028c42a227cfdf388d185740e6a9b9bd864e6c2`
Scope: one shared application foundation with distinct C3/S3 hardware adapters. This is development source, not a firmware candidate or release authorization.

## Current task and phase

Exact-source C3, host and SDL2 validation is complete at `f028c42`. Continue the five-device hardware boundary, three-way audit, S3/Picco callback adoption and cross-workstream settings/secure-communication contracts. The authoritative queue gates only dependent slices; independent roadmap work continues.

## Completed and ongoing work

- Added the shared Reader menu and device callback boundary at `f3003eb`; the branch tip also adds a compile-time five-model hardware profile and source audit at `178ddc6`.
- Enabled branch-specific pushes in the existing C3 workflow. Added the unified branch to the existing SDL2 workflow; it runs separately and the C3 workflow excludes simulator-only files.
- The first exact C3 and SDL2 builds found two shared Reader wiring issues: a missing adapter include, then construction with `shared_ptr<Epub>` where the adapter requires `Epub&`. Fixed in `63f5a64` and `f028c42`; the exact-source host, C3/QEMU and SDL2 reruns now pass.
- Preserved the existing dirty checkout and SDK changes. Removed only the reproducible 1.1 GiB SCons object cache at `.cache/build-20261120_04_fresh`; the original WIP snapshot checksum still matches and the workspace now has about 1.1 GiB free.
- Preserved the dirty WIP snapshot in approved private recovery storage and verified its fresh-clone retrieval, checksums and complete file manifest. The archive workflow and credential scope were unchanged; private archive identifiers and hashes are intentionally omitted from this public integration report.
- Added [DEVICE_CAPABILITY_MATRIX.md](DEVICE_CAPABILITY_MATRIX.md) to reconcile the five model profiles, touch policy, renderer capability and hardware ownership. It marks remaining profile and adapter adoption as pending.
- The coordinator report says an isolated integration checkout is writable; that path is absent in this task instance. Here, `/workspace/folio-nooir` remains at `7f4d3f487caaed56fbbefa82798383425db3fac0` with 83 dirty/untracked paths, including four SDK paths. The stale checkout remains untouched; the checksummed WIP snapshot and verified private recovery copy are retained. Local CMake/Ninja/PlatformIO are unavailable; the default sandbox curl cannot reach proxy port 8080, while a verified elevated HTTPS artifact retrieval succeeded. Local Git push lacks credentials; docs were updated through the GitHub contents connector after refetching and reconciling a concurrent report edit.
- GitHub tools expose workflow-run reads but not `workflow_dispatch`. The existing integration-branch push filters successfully triggered exact-source Actions validation; no desktop workflow dispatch was needed.

## Latest validation

- Pre-fix exact source `178ddc6`, Actions run [47483761897](https://github.com/toshio2011/folio-nooir/actions/runs/47483761897): host regression passed 995/995 (10 existing evaluation tests were skipped); the C3 compile failed because the Reader omitted the adapter header, so QEMU did not run. No firmware memory result was produced.
- The SDL2 run on the pre-fix tree [47484814733](https://github.com/toshio2011/folio-nooir/actions/runs/47484814733) failed the X3 and X4 simulator builds on the same missing declaration.
- Exact-source run for `63f5a64`: host regression passed 995/995 (10 existing evals skipped); SDL2 failed both profiles on the `shared_ptr<Epub>` constructor mismatch, so C3/QEMU are not validation of `f028c42`.
- Exact-source host regression at `f028c42` passed 995/995 (10 existing evaluation tests skipped); artifact [15918183614](https://github.com/toshio2011/folio-nooir/actions/runs/47485411837/artifacts/15918183614), SHA-256 `42890dd10e3d81e26cbe11564d8b5b982ce4e9cf74f4f07ec09318ba75fcac5c`.
- Exact-source SDL2 at `f028c42` passed both X3/X4 simulator builds and the headless navigation/five-format checks; artifact [15917638688](https://github.com/toshio2011/folio-nooir/actions/runs/47485411854/artifacts/15917638688), SHA-256 `933e85001cb81afdeee93e5d7a2ac30720fcf83cc36e15bbd14c7dc3a5de3882`.
- Exact-source C3 workflow [47485411837](https://github.com/toshio2011/folio-nooir/actions/runs/47485411837) passed host regression, Original X4 production and QEMU-visible profile builds, and QEMU boot to the app marker. Firmware artifact [15918856834](https://github.com/toshio2011/folio-nooir/actions/runs/47485411837/artifacts/15918856834), SHA-256 `bb8d56346ec3d49ecaf5a96782df0dac91ee66738a0de6ca506ebc0589776c78`; BIN SHA-256 `ac622d04bd0bd246d2d28bccd0effaffdc22053e1ceaf3d7ab1dca4d65bfa795`; ELF SHA-256 `521488e23d89925ba9c87acd51b2aee1dcb391f1c985063256e579c9f116c613`. QEMU artifact [15918054471](https://github.com/toshio2011/folio-nooir/actions/runs/47485411837/artifacts/15918054471), SHA-256 `49d1bf2f610ce4adfc150f4cc57fde9b12c0e33f677cf951b160cedef33c6d9b`.
- Matched to baseline `13ec6a5` with identical Python 3.12.10, PlatformIO 6.1.19, ESP32 platform and C3 SDK pin: app flash grew 15,360 B (5,865,647 → 5,881,007 B; 89.5% → 89.7% of 6,553,600 B), static RAM grew 8 B (69,524 → 69,532 B), and ELF DWARF `EpubReaderActivity` grew 24 B (728 → 752 B). The shared chooser and CSS/catalog metadata are linked into C3, but `publisherFonts` is false and the callback is null, so no chooser is exposed or catalog allocated. The C3 ELF has no FreeType/TTF/OTF renderer symbols and the build log has no native-renderer translation units. Runtime allocation measurement is limited to the Reader object layout; no physical heap telemetry is claimed.

## Unpublished changes and recovery

- The integration branch has no unpublished source diff; the Reader wiring fixes are included at validated source `f028c42`.
- The stale checkout still contains dirty/untracked work including four SDK paths. A checksummed local snapshot and verified private recovery copy are retained; no source cleanup was done.
- Exact-source host, firmware, QEMU and SDL2 evidence remains on GitHub Actions through 2027-03-05; the C3 firmware, QEMU boot, host and simulator artifacts have recorded SHA-256 digests above. These validation artifacts were not copied into the private recovery archive.

## Blockers and dependencies

- Record strict device-specific regression gates only after matched baseline measurements. Continue S3/Picco chooser integration through existing streamed adapters; settings compatibility is tracked as S-1 in `QUEUE.md` and coordinated on [PR #4](https://github.com/toshio2011/folio-nooir/pull/4).
- Website/Hub connectivity is tracked as C-1 in `QUEUE.md` and [nooir-website issue #2](https://github.com/toshio2011/nooir-website/issues/2). Existing unauthenticated LAN HTTP/WebSocket is not trusted pairing. This gates only device-connected website/hub slices; unrelated work continues.
- S3/Picco still need to consume the shared chooser callback through their existing streamed adapters; coordination remains on [PR #4](https://github.com/toshio2011/folio-nooir/pull/4).
- Workstream E owns public resource distribution. Signing, trust anchors, approved origins and rollback remain coordination items; online installation stays disabled.

## Remaining roadmap and next steps

1. Continue C3/S3/Picco source and SDK reconciliation. S-1 settings schemas and the S3/Picco streamed font callback remain open; avoid wholesale SDK or settings merges.
2. Continue independent shared Sync/Nearby, Plugin Hub, resource/OTA trust and release notes, journal/statistics/annotations, Dark Mode, library performance and BLE/UI work. C-1 secure Website/Hub pairing gates only device-connected slices.
3. Measure runtime heap/performance on matched profiles when available; no physical acceptance is claimed.
4. Keep S3/Picco adapters and SDK pins separate; no wholesale workstream merge. Preserve C3 bitmap rendering, settings/SD compatibility and all existing evidence.

## Decisions requiring approval

None currently. Physical acceptance, stable merge and public release remain outside this checkpoint.
