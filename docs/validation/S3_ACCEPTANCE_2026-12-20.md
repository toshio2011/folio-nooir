# X4 Pro / X4 Classic 1.6.8 acceptance checkpoint

Checkpoint source: unified integration `5fa605e48f6ddabed12b2c24d6c6ad4623293ae6`.
Work branch: `codex/nooir-1.6.8-s3-acceptance-20261220`. This record separates
source/build/host evidence from device runtime and physical acceptance.

## Exact-source build evidence

Actions run [50620245625](https://github.com/toshio2011/folio-nooir/actions/runs/50620245625)
checked out this exact commit and the pinned SDK submodules. The X4 Pro job
`156196034764` passed and uploaded artifact `17364235968`; the X4 Classic job
`156196034760` passed and uploaded artifact `17363808052`. The host job
`156196034788` passed CTest **1219/1219**. Artifact expiry is 2027-03-20.

| Device | Profile | BIN SHA-256 | ELF SHA-256 | BIN size | App slot use |
|---|---|---|---|---:|---:|
| X4 Pro | `unified_x4pro_s3` | `6f6fa47ae862f0e485d74cebe6bb8097a82962af33994c9b3b723640ee898b09` | `0824e77ca6e9f63e856ffbecafdb07ae013c02fed4c5782ed47f2d31071d294a` | 6,491,760 B | 6,491,246 / 6,553,600 B (99.0%) |
| X4 Classic | `unified_x4classic_s3` | `fd1d8dd57cac45c020aaa53fd796da3defb1dd77bd0a7ded7b2a8bb77ef2076c` | `cd7143ddbee4cbc45c6c3eae6dadd6e0a6cbae72b6e29fdc9c7d562e65aa1bd0` | 6,475,232 B | 6,474,719 / 6,553,600 B (98.8%) |

Toolchain: Python `3.12.10`, pioarduino PlatformIO Core `6.1.19`,
`freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`, and
`freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Both profiles
compile `NOOIR_DISABLE_FIRMWARE_FLASHING=1`; neither production profile defines
`NOOIR_RESOURCE_CATALOG_ENABLE_S3_PILOT`. Pro uses the GT911 touch, USB MSC and
frontlight capabilities. Classic compiles button-only with USB MSC and no
frontlight. No partition was changed.

The app-slot margin is now tight: BIN lengths leave 61,840 B on Pro and 78,368 B
on Classic. Linker summaries report dedicated IRAM 16,384/16,384 B (100%) on
both, DIRAM 140,290/341,760 B (41.05%) on Pro and 139,607/341,760 B (40.85%) on
Classic, and static RAM 72,928/327,680 B (22.3%) and 72,720/327,680 B (22.2%).
The build passed, but this headroom must be protected during integration.

The exact per-board BIN/ELF, toolchain/build logs, and the complete host CTest
log are in the private LFS bundle indexed at
[`folio-nooir/s3/validation/2026-12-20-unified-pro-classic-5fa605e4`](https://github.com/toshio2011/nooir-artifact-archive/tree/main/folio-nooir/s3/validation/2026-12-20-unified-pro-classic-5fa605e4).
Fresh depth-one retrieval verified the sidecar, ZIP CRC, and all 10 embedded
file hashes at archive commit `0ea8485`.

## Native typography and lifecycle status

| Requirement | Status | Evidence / remaining acceptance |
|---|---|---|
| Static TTF face/style/size, 8–22 pt | HOST-VALIDATED | Exact-source `S3NativeFontSourceTest.StaticNotoFacesRenderAllStylesAndSizesWithOneStreamedFaceResident` passed all four styles at every integer size from 8 through 22. Only one SD source is resident at a time. This is a host test, not panel rendering. |
| Malformed/short font, source cleanup, identity invalidation and bounded cache | HOST-VALIDATED | Exact-source CTest covered malformed bytes, short reads, changed content identity, repeated family switches, bounded cache and resource reclamation. |
| Publisher-font stage and fallback/cache contract | HOST-VALIDATED | Exact-source CTest covered staged commit/abort, short transfer, failed promotion, shared render-plan identity, measurement/draw consistency and Arabic-run bitmap fallback. Production `S3PublisherFontSession` is wired to the shared Reader CSS run callbacks. The current exact-source host suite does not instantiate the full S3 adapter against an SD-backed EPUB and renderer. |
| Static OTF/CFF | HOST-VALIDATED / FIRMWARE-COMPILED | PR [#93](https://github.com/toshio2011/folio-nooir/pull/93) at `502f384b` passed exact-head host regression, Pro and Classic firmware profile builds, formatting and cppcheck. The native source tests cover all four OpenDyslexic CFF faces at every 8–22 pt size, one-face residency and cleanup. This validates host rendering and profile compilation, not physical panel output. |
| Reader exit, SD ownership/remount and sleep/wake | VALIDATION | Source has Reader/cache release, SD registry dirty/re-discovery, and sleep pressure-release hooks. No current exact-source Pro/Classic end-to-end storage-remount/sleep run or physical lifecycle trace is present. |
| Arabic/Quran fallback and mixed scripts | VALIDATION | Shared host tests reject unsupported Arabic runs to bitmap fallback and native tests cover Arabic glyph access. Original Quran EPUB fixtures, script/mark/bidi rendering and physical panel comparison remain to be exercised on the integrated candidates. |

### PR #93 current-source evidence (2026-12-21)

At PR head `502f384b9511c68b44fb4efc9e995c94a86ad3ff`, exact-head host regression, X4 Pro and Classic firmware profile builds, formatting, cppcheck, generic build/unit tests, and Picco publisher-font QEMU passed. Build artifacts came from PR merge source `edb03f60c2de7d0c8c56f4d8e156f766c7ee8ae9` (base `3647d922691a1657d98d6b97c71d18ea2f3ee122` + PR head `502f384b`). Matching Pro and Classic BIN/ELF files are archived with build/toolchain logs; BIN sizes are 6,493,040 B and 6,476,528 B, app-slot use 99.1% and 98.8%, and dedicated IRAM is 100% on both. The workflow did not upload linker MAP files. Firmware artifact IDs `17440791448` and `17439557511` expire 2027-03-21. The private archive records the bundle hashes and verified fresh-checkout retrieval.

The same exact-head SDL2 artifact `17441406805` passed Picco touch CBZ next/back and the five-format page-navigation checks. Its overall workflow failed later in the Picco Home → Settings harness route; the captured Settings frame still showed the XTC Reader. Picco's shared route correction is being validated in PR #94; no duplicate harness change is made here. Simulator evidence is not physical acceptance.

## Device identity and BLE

The exact-source CTest run passed `ReleaseAssetPolicy` canonical-profile and
unknown-profile rejection tests, including Pro/Classic target mapping without
falling back to the legacy C3 image. The compiled profile identities are
`X4PRO` and `X4CLASSIC`. This validates the host policy and compile-time profile
identity; it does not verify physical board IDs or OTA installation/recovery.
Firmware installation remains disabled.

The same exact-source CTest run passed BLE session timeout, wake/reconnect
readmission, connection-stop race, deferred-failure acknowledgement and memory
admission tests. These are deterministic host state-machine/policy tests, not
radio runtime evidence. Standard S3 profiles still compile with
`FREEINK_CAP_BLE_HID_HOST=0`.

The separately preserved opt-in BLE capacity build (source
`7a92b8597ac6a5872945198efe0293fa95c37726`, Actions `49616519075`) compiled the
existing HID host/Reader coexistence path for both boards but emitted maps and
logs only. It did not create a firmware image or run a radio. Pro reached
6,498,474/6,553,600 B Flash and 80,220/327,680 B static RAM; Classic reached
6,482,539/6,553,600 B and 80,012/327,680 B. This evidence is at
[`folio-nooir/s3/validation/2026-12-15-ble-capacity-diagnostic-7a92b859`](https://github.com/toshio2011/nooir-artifact-archive/tree/main/folio-nooir/s3/validation/2026-12-15-ble-capacity-diagnostic-7a92b859), freshly retrieved and checked at archive commit `0ea8485`.
Runtime HID pairing, reconnect, Reader coexistence and radio/PSRAM pressure
remain open; BLE must not be enabled in the standard profiles on compile-only
evidence.

## Acceptance gates

- Software/build and host test evidence above is separate from emulator and
  physical device acceptance.
- Exact-head SDL2 run [50805251975](https://github.com/toshio2011/folio-nooir/actions/runs/50805251975)
  at `502f384b` passed Picco touch next/back for CBZ and the five-format
  next/back smoke. The overall job then failed later at the Picco Home →
  Settings OCR assertion: its `settings` capture still showed the XTC Reader,
  so the expected `SETTING` text was absent. Artifact `17441406805` is
  downloadable through 2027-03-21. Picco is validating the shared touch-menu
  route correction in PR #94; S3 should consume that correction instead of
  forking the simulator harness. This later harness failure does not invalidate
  the CBZ page-turn assertions, but the full SDL2 workflow remains unaccepted.
- Picco PR #94's later draft run at head `31e8cd12` passed the Settings and
  signed language/dictionary/bitmap-font flows, then stopped before the French
  hyphenation install event. Its screenshot shows the French row and local TSV
  OCR resolves it; the input-event log has no install tap. The observation was
  sent to Picco. S3 is not changing this shared runner while that owner resolves
  the exact failure.
- Classic physical buttons and Pro touch/frontlight, native font panel output,
  PSRAM/cache pressure, SD/USB handoff/remount, sleep/wake, BLE RF coexistence,
  and safe OTA partition/rollback recovery require owner-approved physical
  acceptance. No device was flashed and no OTA write was attempted.
