# Folio Nooir 1.6.8 integration progress

Updated: 2026-12-05
Branch: `codex/nooir-1.6.8-unified-integration`
Integration base before this candidate: `89c76b514d16ab9289eab1d88bb0bf3e8bdc21ba`
Settings compatibility candidate: `597e9ec2f2e785e6977c039b2f367b860dabbcf2` on `codex/nooir-reader-settings-compat-2026-12-05`; exact-source run [47502558628](https://github.com/toshio2011/folio-nooir/actions/runs/47502558628) is queued, after host failure in [47502460735](https://github.com/toshio2011/folio-nooir/actions/runs/47502460735).
Latest C3 implementation checkpoint: `411c16681164cac1b65a1e2afb045aafb655c65fd`
Latest C3 report checkpoint: `c5d0178ecdc9765927721ee511ee970aa821ea92`
Feature scope: frozen to the approved 1.6.8 roadmap. No stable merge or release is authorized.

## Current milestone

Shared settings compatibility and migration fixtures. The candidate decodes into a seeded snapshot, distinguishes absent fields from explicit zero/false/empty values, writes publisher-family ID zero, merges compatible profile fields, and bounds each profile to 4 KiB on the existing atomic store path. Fixtures cover fresh install, incomplete C3/S3/Picco profiles, malformed/unsupported/oversized documents, repeated reloads, failed writes and backup recovery.

Exact host run [47502460735](https://github.com/toshio2011/folio-nooir/actions/runs/47502460735) built successfully and ran 1,005 tests; four Reader profile save assertions failed (1,001 passed). The test harness correction is in place. Source `597e9ec` adds per-stage save diagnostics; its exact-source run [47502558628](https://github.com/toshio2011/folio-nooir/actions/runs/47502558628) is queued behind the current workflow. The earlier exact profile run [47501329312](https://github.com/toshio2011/folio-nooir/actions/runs/47501329312) showed missing `HalFrontlight` linker symbols on Pro and Picco; Classic passed, and C3/QEMU skipped because host regression failed. No new C3 firmware or QEMU result, runtime memory metric or physical acceptance is claimed.

## Workspace and local validation

The stale checkout remains dirty (83 changed/untracked paths); its checksummed recovery snapshot and four SDK changes remain preserved. `dependencies.lock` is unchanged. The workspace has 1.1 GiB free. Local CMake, Ninja and PlatformIO commands are unavailable. The generated build trees (289 MiB), pinned PlatformIO package cache (416 MiB), `.pio` packages (68 MiB), and saved host build (102 MiB) include reusable packages or validation evidence; no cleanup was performed. No generated `.sconsign.dblite` cache remains.

## Source and SDK audit

The frozen source/SDK audit remains in [THREE_WAY_SOURCE_SDK_AUDIT.md](THREE_WAY_SOURCE_SDK_AUDIT.md). The refreshed, exhaustive pairwise path comparison is [CURRENT_THREE_WAY_AUDIT.json](CURRENT_THREE_WAY_AUDIT.json), generated at C3 `411c166`, S3 report tip `18f71dcbb1fd40c459f0d555dc39d47635e60318` (validated firmware source `433440dcb361b14f43d4cbab79e7b7fef1e68751`), and Picco `afe450b824d3237809b568118f512a73debe8bd8` (firmware/settings fix `63d3646` plus test/harness evidence fixes). It records all changed paths and file-family classifications for each pair, plus SDK ancestry and gitlink identity. The pinned C3 SDK is `958720659ea289ae325e83db20049d0ea844800d`; the distinct S3/Picco SDK is `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Keep both pins.

The shared-source targets retain per-model partitions and hardware adapters. C3's X3/Original X4 model path remains separate from the S3 Pro/Classic/Picco targets. See [DEVICE_CAPABILITY_MATRIX.md](DEVICE_CAPABILITY_MATRIX.md) for profile ownership and current environment names.

## Checkpoints and validation

- C3 source `411c166`: Actions [47488488061](https://github.com/toshio2011/folio-nooir/actions/runs/47488488061) passed host tests 997/997, Original X4 production/QEMU-visible builds, and QEMU boot to application hardware discovery. SDL2 [47488488095](https://github.com/toshio2011/folio-nooir/actions/runs/47488488095) passed X3/X4 simulator and five-format checks. Static use: 5,881,007/6,553,600 B flash (89.7%), 69,532/327,680 B RAM (21.2%).
- First shared-source profile attempt `0e33056cd02d93a9aa6bd7482fe2551214eea499`: Actions [47496156586](https://github.com/toshio2011/folio-nooir/actions/runs/47496156586) passed host regression and Original X4 compile. Pro, Classic and Picco failed because the pinned S3 `SDCardManager` lacks C3's `readFileChecked()` API and an S3 `build_unflags` entry stripped `CROSSPOINT_VERSION`. C3 QEMU completion was still running at the last check.
- Compatibility source `33840b4` keeps C3's SDK call unchanged. For S3 only, `HalStorage::readFileChecked()` uses the existing lock and a 256-byte bounded buffer, distinguishes clean missing files from I/O failure, and preserves the maximum-size/recovery contract. The redundant version-macro unflag is removed. Exact-source run [47497643889](https://github.com/toshio2011/folio-nooir/actions/runs/47497643889) passed host regression; Pro, Classic and Picco advanced beyond the initial SDK errors, then failed because S3 `lib_deps` omitted the existing `NearbyTransfer` library. Source `30ea4e7` adds that dependency only to S3 profiles. The pinned S3 implementation adds a Wi-Fi radio plan that preserves connected STA mode on the matching channel and fails closed for other active Wi-Fi modes. All four profiles and the new Reader persistence fixtures still need a clean exact-source run on the current source SHA; run [47499416095](https://github.com/toshio2011/folio-nooir/actions/runs/47499416095) is queued.
- Local PlatformIO configuration resolution confirms Pro, Classic and Picco now map `NearbyTransfer` to `freeink-sdk-s3`, while the Original X4 C3 profile retains `freeink-sdk`; the profile SDK sources remain distinct.
- Existing SDL2 integration workflow [47496156588](https://github.com/toshio2011/folio-nooir/actions/runs/47496156588) passed the X3/X4 simulator checks.
- Picco source `63d3646` fixes the two reviewed persistence defects: missing optional SD-font inheritance and explicit publisher-family zero. It adds production-backed store tests (2/2 local). `afe450b` adds a cold-restart PSRAM snapshot assertion fix. Pro/Classic firmware and simulators plus Picco SDL2 passed on `3b2b6d9`; Picco full-matrix run [47498661353](https://github.com/toshio2011/folio-nooir/actions/runs/47498661353) and generic CI [47498661342](https://github.com/toshio2011/folio-nooir/actions/runs/47498661342) are running. Generic unit tests at `63d3646` passed; strict cppcheck/clang-format remain red. No physical acceptance.
- S3 source `433440d`: Actions [47479830906](https://github.com/toshio2011/folio-nooir/actions/runs/47479830906) passed Pro/Classic builds, host 826/826, Classic SDL2 and Pro QEMU CFF/cache coverage. S3 native fonts, PSRAM handling and optional glyph hooks remain hardware-owned. No physical acceptance.
- Website mock/proposal checkpoints `174afa7`/`539d75f`: WebKit [47490442608](https://github.com/toshio2011/nooir-website/actions/runs/47490442608) passed; the companion sends no firmware requests. Legacy HTTP/WebSocket endpoints lack pairing/authentication and stable capability discovery.

## Cross-workstream dependencies

- **S-1 shared settings:** detailed source audit in [READER_SETTINGS_COMPATIBILITY.md](READER_SETTINGS_COMPATIBILITY.md). Agent review confirms the 30 per-book keys/defaults/ranges match across C3/S3/Picco, and common global defaults match. C3 has extra status-bar layout/override values; Picco has a global slide-switch action and publisher-family fallback. Picco source `63d3646` fixed absent optional `sdFontFamilyName` inheritance and explicit publisher family `0`. Candidate `597e9ec` extends the shared C3 implementation with optional-field inheritance, transactional decode, complete known-key writes, 4 KiB bounds and unknown root/device/reader key merge. Host save assertions remain failing and exact-source validation is pending. The settings contract was posted for S3/Picco review in PR #4 comment [7435460806](https://github.com/toshio2011/folio-nooir/pull/4#issuecomment-7435460806); do not consume the candidate as accepted until the exact host and C3 checks pass. Keep global/device serializers profile-owned.
- **F-1 fonts:** C3's bounded catalog distinguishes CSS weight/style faces; current S3/Picco session selects one regular face and synthesizes styles. Agree one `FamilyId` plus requested CSS weight/style to `FaceId` contract. Keep optional native glyph metrics/bitmap/kerning/ligature callbacks, missing-glyph fallback, bounded streaming and PSRAM behavior. C3 remains bitmap-only with null native provider and no S3 font allocations.
- **C-1 Website/Hub trust:** proposal and findings are tracked in [nooir-website issue #2](https://github.com/toshio2011/nooir-website/issues/2). Specify trusted transport, explicit pairing/revocation, challenge-bound identity, versioned capabilities and bounded operations before enabling connected endpoints. Preserve C3 BLE admission and memory limits. No online install or unauthenticated endpoint is enabled.

These dependencies gate only their affected integration slices. Other frozen 1.6.8 roadmap work continues. The complete feature matrix remains [FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md](../roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md); the original device roadmap is [FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md](../roadmaps/FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md).

## Critical path and release blockers

1. Compile C3, Pro, Classic and Picco from the same integration SHA; resolve only profile-boundary errors while keeping both SDK pins.
2. Complete S-1 settings field/default and migration fixtures, then F-1 face selection and native glyph fallback coverage.
3. Measure comparable runtime heap/largest-block, stack, page latency and Reader-exit recovery baselines before setting strict device-specific regression gates. Current QEMU boot evidence stops at hardware discovery.
4. Complete the full frozen 1.6.8 matrix, device acceptance, secure Website/Hub contract decisions, OTA/rollback checks and release validation before any release claim.
