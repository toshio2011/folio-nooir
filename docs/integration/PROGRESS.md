# Folio Nooir 1.6.8 integration progress

Updated: 2026-12-05
Branch: `codex/nooir-1.6.8-unified-integration`
Latest report source checkpoint: `c5d0178ecdc9765927721ee511ee970aa821ea92`
Latest C3 implementation checkpoint: `411c16681164cac1b65a1e2fb045aafb655c65fd`
Feature scope: frozen to the approved 1.6.8 roadmap. No stable merge or release is authorized.

## Current milestone

Build one exact-source candidate with independently compiling C3/X3+Original X4, X4 Pro, X4 Classic and BOOX Picco profiles. Shared profile targets and separate SDK pins are in place. The first exact-source build exposed two S3 compatibility issues; a bounded S3 storage adapter correction is being prepared for an exact-source rerun. This milestone is not yet complete.

## Source and SDK audit

The frozen source/SDK audit remains in [THREE_WAY_SOURCE_SDK_AUDIT.md](THREE_WAY_SOURCE_SDK_AUDIT.md). The refreshed, exhaustive pairwise path comparison is [CURRENT_THREE_WAY_AUDIT.json](CURRENT_THREE_WAY_AUDIT.json), generated at C3 `411c166`, S3 report tip `82cf03c95d832a4a00c38663ef73bb9e55d49710` (validated firmware source `433440dcb361b14f43d4cbab79e7b7fef1e68751`), and Picco `a36bf2ea58602ff07d0d86ad0a02343b8c83129b`. It records all changed paths and file-family classifications for each pair, plus SDK ancestry and gitlink identity. The pinned C3 SDK is `958720659ea289ae325e83db20049d0ea844800d`; the distinct S3/Picco SDK is `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Keep both pins.

The shared-source targets retain per-model partitions and hardware adapters. C3's X3/Original X4 model path remains separate from the S3 Pro/Classic/Picco targets. See [DEVICE_CAPABILITY_MATRIX.md](DEVICE_CAPABILITY_MATRIX.md) for profile ownership and current environment names.

## Checkpoints and validation

- C3 source `411c166`: Actions [47488488061](https://github.com/toshio2011/folio-nooir/actions/runs/47488488061) passed host tests 997/997, Original X4 production/QEMU-visible builds, and QEMU boot to application hardware discovery. SDL2 [47488488095](https://github.com/toshio2011/folio-nooir/actions/runs/47488488095) passed X3/X4 simulator and five-format checks. Static use: 5,881,007/6,553,600 B flash (89.7%), 69,532/327,680 B RAM (21.2%).
- First shared-source profile attempt `0e33056cd02d93a9aa6bd7482fe2551214eea499`: Actions [47496156586](https://github.com/toshio2011/folio-nooir/actions/runs/47496156586) passed host regression and Original X4 compile. Pro, Classic and Picco failed because the pinned S3 `SDCardManager` lacks C3's `readFileChecked()` API and an S3 `build_unflags` entry stripped `CROSSPOINT_VERSION`. C3 QEMU completion was still running at the last check.
- The compatibility patch keeps C3's SDK call unchanged. For S3 only, `HalStorage::readFileChecked()` uses the existing lock and a 256-byte bounded buffer, distinguishes clean missing files from I/O failure, and preserves the maximum-size/recovery contract. The redundant version-macro unflag is removed. The next exact-source workflow must validate all four profiles before a candidate is claimed.
- Existing SDL2 integration workflow [47496156588](https://github.com/toshio2011/folio-nooir/actions/runs/47496156588) passed the X3/X4 simulator checks.
- Picco source `a36bf2e`: run [47495339203](https://github.com/toshio2011/folio-nooir/actions/runs/47495339203) passed its firmware build and unit tests; strict cppcheck and clang-format remain failed. Dedicated run [47495339188](https://github.com/toshio2011/folio-nooir/actions/runs/47495339188) built Picco and passed artifact/write-guard checks, with SD font staging smoke in progress at last observation. Earlier smoke failure was a harness key mismatch (`confirm` unsupported; Picco uses up/down/power). No physical acceptance.
- S3 source `433440d`: Actions [47479830906](https://github.com/toshio2011/folio-nooir/actions/runs/47479830906) passed Pro/Classic builds, host 826/826, Classic SDL2 and Pro QEMU CFF/cache coverage. S3 native fonts, PSRAM handling and optional glyph hooks remain hardware-owned. No physical acceptance.
- Website mock/proposal checkpoints `174afa7`/`539d75f`: WebKit [47490442608](https://github.com/toshio2011/nooir-website/actions/runs/47490442608) passed; the companion sends no firmware requests. Legacy HTTP/WebSocket endpoints lack pairing/authentication and stable capability discovery.

## Cross-workstream dependencies

- **S-1 shared settings:** detailed source audit in [READER_SETTINGS_COMPATIBILITY.md](READER_SETTINGS_COMPATIBILITY.md). Reader snapshot keys align; S3's WordSpacing cap/include differs. Picco has two concrete migration defects: absent optional `sdFontFamilyName` clears the seeded global value, and publisher family ID `0` is omitted on write. Unknown JSON keys are dropped during rewrite; preservation policy is unresolved. Compare global fields/defaults, then add production-backed load/migrate/save/reload and recovery fixtures. Preserve existing user values and Picco's global-family fallback.
- **F-1 fonts:** C3's bounded catalog distinguishes CSS weight/style faces; current S3/Picco session selects one regular face and synthesizes styles. Agree one `FamilyId` plus requested CSS weight/style to `FaceId` contract. Keep optional native glyph metrics/bitmap/kerning/ligature callbacks, missing-glyph fallback, bounded streaming and PSRAM behavior. C3 remains bitmap-only with null native provider and no S3 font allocations.
- **C-1 Website/Hub trust:** proposal and findings are tracked in [nooir-website issue #2](https://github.com/toshio2011/nooir-website/issues/2). Specify trusted transport, explicit pairing/revocation, challenge-bound identity, versioned capabilities and bounded operations before enabling connected endpoints. Preserve C3 BLE admission and memory limits. No online install or unauthenticated endpoint is enabled.

These dependencies gate only their affected integration slices. Other frozen 1.6.8 roadmap work continues. The complete feature matrix remains [FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md](../roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md); the original device roadmap is [FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md](../roadmaps/FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md).

## Critical path and release blockers

1. Compile C3, Pro, Classic and Picco from the same integration SHA; resolve only profile-boundary errors while keeping both SDK pins.
2. Complete S-1 settings field/default and migration fixtures, then F-1 face selection and native glyph fallback coverage.
3. Measure comparable runtime heap/largest-block, stack, page latency and Reader-exit recovery baselines before setting strict device-specific regression gates. Current QEMU boot evidence stops at hardware discovery.
4. Complete the full frozen 1.6.8 matrix, device acceptance, secure Website/Hub contract decisions, OTA/rollback checks and release validation before any release claim.
