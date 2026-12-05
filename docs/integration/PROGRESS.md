# Folio Nooir 1.6.8 integration progress

Updated: 2026-12-05
Branch: `codex/nooir-1.6.8-unified-integration`
Implementation checkpoint: `411c16681164cac1b65a1e2fb045aafb655c65fd`
Validation source: `411c16681164cac1b65a1e2fb045aafb655c65fd`
Scope: shared application foundation, C3 memory policy, and distinct C3/S3 hardware adapters. This remains development work; no stable merge or release is authorized.

## Current task and phase

Priority is the shared Reader settings contract. Exact-source audit is recorded in [READER_SETTINGS_COMPATIBILITY.md](READER_SETTINGS_COMPATIBILITY.md); no source-schema change or migration fixture has landed yet. Continue the shared font face/fallback handoff and independent roadmap work. Picco remains provisional pending its corrected QEMU selection smoke.

## Completed and ongoing work

- Exact-source settings audit: C3/S3/Picco Reader snapshot field sets match, with Picco’s word-spacing cap equal to the shared bound. Found two migration defects: a missing optional SD font name clears the seeded global value, and publisher-family ID `0` is omitted on write, so Picco can restore its non-zero global family after a book explicitly chooses Reader Default. Unknown profile keys are dropped on rewrite; the preservation policy is unresolved. Details and required fixtures are in [READER_SETTINGS_COMPATIBILITY.md](READER_SETTINGS_COMPATIBILITY.md).
- Reviewed Workstream E issue [#2](https://github.com/toshio2011/nooir-website/issues/2) proposal `539d75f`. Hosted HTTPS must not call the current unauthenticated local HTTP/WebSocket endpoints. Transport selection, trust-anchor ownership and identity claims remain for master/C3; no endpoint or online installation was enabled.
- Added `hasPhysicalButtons`, `hasTouchscreen`, `hasTiltSensor` and `hasFunctionSwitch` to `NooirDeviceProfile::Profile`, with tests covering all five models. The table records product capabilities; adapters retain initialization, pins, storage and lifecycle.
- The Picco source checkpoint `2c11f23e934612e275f2391a41849ab466f6399b` now consumes the shared chooser and per-book store through its existing S3 streamed-font session. Its prior global family preference remains the default for books without a profile. The SD staging QEMU smoke did not complete selection: it requested unsupported `confirm` on the Picco machine, which accepts `up`, `down` and `power`. This finding was posted on [PR #4](https://github.com/toshio2011/folio-nooir/pull/4).
- S3 source checkpoint `433440dcb361b14f43d4cbab79e7b7fef1e68751` passed its recorded Pro/Classic build and host/QEMU coverage. The S3 owner reports a later docs-only tip `82cf03c95d832a4a00c38663ef73bb9e55d49710` with CTest 752/752; that later run was not independently verified here. Its existing `S3PublisherFontSession::load` can remain the adapter callback; the shared chooser menu is not yet wired in that source. No SDK gitlinks moved in this C3 profile update.
- Removed only the reproducible 1.1 GiB SCons object cache to relieve ENOSPC. About 1.1 GiB is free. The stale dirty checkout and four SDK paths remain untouched. `dependencies.lock` is present, tracked and unchanged in the stale checkout and integration branch; no deletion was found or accepted.
- The dirty WIP snapshot is checksummed, preserved in approved private recovery storage and verified from a fresh clone. The archive workflow and credential scope were unchanged.
- The clean helper checkout `/workspace/toshio2011/folio-nooir` is a separate README-only repository at `ecdcecc6`; it is not the assigned source branch. The stale source checkout `/workspace/folio-nooir` remains at `7f4d3f487caaed56fbbefa82798383425db3fac0` with its 83 dirty/untracked paths and four SDK paths preserved. About 1.1 GiB remains free; local CMake, Ninja and PlatformIO are unavailable. Git access through proxy port 8080 still fails; GitHub connector/Actions access works. The previously checksummed private WIP recovery copy remains verified, and no cleanup or source edits were made to that stale checkout.

## Latest validation

- Exact-source Actions [47488488061](https://github.com/toshio2011/folio-nooir/actions/runs/47488488061), head `411c166`: host regression passed 997/997; Original X4 C3 production and QEMU-visible builds passed; firmware QEMU boot reached the app hardware-discovery marker.
- Exact-source SDL2 [47488488095](https://github.com/toshio2011/folio-nooir/actions/runs/47488488095), head `411c166`: X3/X4 simulator builds and headless navigation/five-format checks passed.
- C3 toolchain: Python 3.12.10, PlatformIO Core 6.1.19; SDK pin unchanged. App usage is 5,881,007/6,553,600 B flash (89.7%) and 69,532/327,680 B static RAM (21.2%), matching `f028c42`. The profile metadata added no measured flash or static-RAM increase.
- The current C3 build log includes common chooser/CSS discovery/resource-adapter metadata and no FreeType/TTF/OTF renderer translation unit. X3 and Original X4 advertise `nativeFonts=false`; the C3 callback is null, so the chooser is not exposed. The exact ELF native-renderer symbol scan was performed at `f028c42`, not repeated at `411c166`. At `f028c42`, the chooser delta versus `13ec6a5` was +15,360 B app flash, +8 B static RAM and +24 B per Reader object.
- Picco Actions [47489405477](https://github.com/toshio2011/folio-nooir/actions/runs/47489405477): Pro/Classic builds and simulator jobs passed; the Picco firmware job failed at the SD staging smoke's unsupported `confirm` key. Generic run [47489405462](https://github.com/toshio2011/folio-nooir/actions/runs/47489405462) passed build and unit tests; strict cppcheck and clang-format failed. The scan reported 1 high, 3 medium and 725 low findings, including the already classified PNGdec palette false positive and shared guard/settings findings. Checks remain strict.
- Exact-source artifact SHA-256 digests: host `15919182293` `6bee0eb945fd2c966b4882f211827fedf16ff57bca609a728865b40febf26b28`; firmware `15920490367` `e3f7210e9ed4da139699ca3583142c7980b762c3ce67995fcf306aa8e1556b55`; QEMU input `15920550123` `05f16ab3ccd364612b52d6634357b63f1123e67ab905171fda9c7ad9c7eb8b3c`; QEMU boot `15919693220` `dc82b6832ad6c079e3ccbf9edc5da90cd47a29886f085291658e9fc6b62c4e06`; SDL2 `15919871234` `a1dff7b49f6ea87e3e7d5ce6353b0026a58e8ea33dcd84bf8d15fb24ce73dbb6`. Actions retains these through 2027-03-05; they are not copied to private LFS.

## Unpublished changes, blockers and dependencies

- The current source checkpoint remains `411c166`; this turn added documentation only. Stale-checkout WIP and SDK changes remain dirty, preserved locally and in the verified private recovery copy.
- S-1 remains open: two source-level per-book migration defects and the unknown-key policy need fixes/decision plus production-backed C3/S3/Picco fixtures. Existing host tests do not parse serialized profiles or prove save/reload/recovery.
- S3 has not yet wired the shared chooser menu, though its existing streamed-font session can serve as the adapter callback.
- C-1 remains open for authenticated Website/Hub pairing, trusted origins and capability discovery. Master must choose device-hosted HTTPS or an audited local relay and assign trust-anchor/identity ownership. Preserve C3 BLE/heap limits. Online resource installation stays disabled until catalog trust, transport and rollback are validated.
- Remaining implementation includes Sync/Nearby interoperability and resumable flows, bounded Plugin Hub, OTA/release notes, journal/statistics/heatmaps/streaks/annotations, Dark Mode consistency, library performance, BLE/UI polish, and resource/website trust. These remain independent of the settings audit.

## Next steps and approvals

Next: add production-backed profile migration fixtures and fix the absent SD-font/explicit-zero semantics; coordinate the shared CSS face resolver and nullable glyph fallback with S3/Picco through PR #4; instrument comparable C3 runtime heap, largest block, stack, page-turn and Reader-exit scenarios against the `13ec6a5` baseline. Existing QEMU only boots to hardware discovery, so runtime values remain unmeasured. Continue Sync/Nearby and the remaining roadmap independently. Master decisions on Website transport/trust are pending; no user approval is needed for current development. Physical acceptance, stable merge, partition changes and public release remain deferred.
