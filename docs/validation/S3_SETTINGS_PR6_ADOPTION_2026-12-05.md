# S3 Reader settings PR #6 adoption — 2026-12-05

## Source and integration provenance

- S3 branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- S3 source: `aecd8fb66503550cc8026b38dc94e9a9db9ad371`.
- Unified integration branch review: `afb790f9f99c5a791c42e5fd6d764a9c173b4751`; code matches PR #6 merge base `6a599ddcb66c97068862bd362c405670a5d0ff7c`, with later documentation-only commits.
- Settings PR #6 source: `90f28064c7a0f51eb86adfa176f16c9d575f50af`. S3's production `PersistableStore`, `ReaderPersonalizationStore`, and production-backed persistence test source are byte-identical to this PR source. S3 supplies the shared `Epub/WordSpacing.h` unchanged from unified integration and a CMake dependency-discovery stanza matching existing settings test suites.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Toolchain: Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0; system CA verification and TLS remain enabled.

## Exact-source validation

GitHub Actions run [47513244324](https://github.com/toshio2011/folio-nooir/actions/runs/47513244324) passed all jobs for source `aecd8fb`:

- Pro app-only firmware build and Classic app-only firmware build.
- S3 host CTest: 834/834 passed. The production-backed personalization store suite includes older/incomplete C3/S3/Picco profile defaults, explicit zero/false/empty overrides, unknown-field preservation, malformed/unsupported and oversized profiles, repeated save/reload, failed atomic replacement and backup recovery.
- Classic SDL2: button smoke; EPUB, TXT, XTC, XTCH and CBZ lifecycle/page-turns; Reader font-size 14→16 pt reflow; reading position and preference persistence after simulator restart; static OTF/CFF rendering; native UI font/fallback, Arabic sample, and malformed-font fallback.
- Pro firmware-QEMU using the exact current BIN/ELF: temporary settings validation and atomic promotion, backup-only recovery, and cold-restart persistence. The settings SHA-256 before/after restart was `0c83c81bfccb4dc349ee221599235f13a0aa3b4406878c26b19ad9ac0a5bdc99`.

### Firmware identities and resource reports

| Device | BIN SHA-256 | ELF SHA-256 | MAP SHA-256 | App flash | Static RAM |
|---|---|---|---|---:|---:|
| X4 Pro | `fc5d91c34aba1a70ff6e2d049c1767b25bd67f402d3ef1adfa726638695dc034` | `7c021833b007da73e128c15e6dca0481544f75a1bf7eb8128f4d271f38286dc8` | `9f304dec692a4ecead5f46755687ab626f102d7d59b3c96f149f99b9cd283dcf` | 5,682,446 / 6,553,600 B (86.7%) | 101,484 / 327,680 B (31.0%) |
| X4 Classic | `e552878fb7fa8c9782a087e439aa39f9e57bb1bb5773d9d79e9731fc9cbce8c1` | `7d6425490123ffe289ca3ceaa45f16ae39803f3c2a939facdf063827cd3bfbd2` | `2cd5538db37072b2655fa1dea3b63004fb38a38ac548a6c228831ec3255a1980` | 5,679,319 / 6,553,600 B (86.7%) | 101,324 / 327,680 B (30.9%) |

The Pro QEMU build folder needed bootloader and partition support files; the exact-source Actions artifact exports app BIN/ELF/MAP only. The harness used the previously built Pro bootloader and partition binary from source `3faf4da184ea234276bcb5a8136676b8e16daa16`, with matching SDK gitlinks and the same partition CSV SHA-256 `8eab8ddac3fe3b14ab1f5b3a108b8982ac7a6851d7e3e28d1848d37f9a62d2ed`. Their hashes are `09c6a477ac9b33721e9ea455fda1e29dc5b2f35c85d0b858b693defcab6f19fb` (bootloader) and `bd0f7954aca2ef7d925ee21aaa1f3dc8822d1d6ce5cbbd26a135e5886bfff6ce` (partition binary). QEMU evidence is emulator-only.

## Ownership, archive and limits

PR #6's common schema and migration behavior are adopted without an S3-specific settings model. C3 retains ownership of Reader settings, shared menus, chooser UI, and per-book behavior; S3 retains hardware storage and rendering adapters. The publisher chooser callback, CSS weight/style face request and generic script fallback remain master-owned follow-ups in PR #5. Shared drawers/previews/presets and other 1.6.8 UI/service flows remain integration gaps listed in [`S3_C3_FEATURE_PARITY.md`](../S3_C3_FEATURE_PARITY.md).

The matching firmware pairs/maps, Actions logs, 834-test report, Classic SDL2 evidence and Pro QEMU evidence are archived in the private LFS checkpoint [README](https://github.com/toshio2011/nooir-artifact-archive/blob/main/folio-nooir/s3/checkpoints/2026-12-05-reader-settings-pr6-aecd8fb/README.md). Bundle size is 107,923,975 bytes, SHA-256/LFS OID `275bb3368a99022305ca31218b6726c0fc7ec811875a3bcb3f223eef14666f5e`. Fresh depth-one retrieval at archive payload commit `945c7fda79c2ae92f15eb88baf29629df229ca46` verified LFS materialization, sidecar checksum, ZIP integrity and all 141 inner hashes.

Classic results are SDL2 host simulation, not firmware QEMU or physical acceptance. Pro QEMU and host tests do not qualify physical display, touch, storage, PSRAM, radios, tilt or power behavior. `NOOIR_DISABLE_FIRMWARE_FLASHING=1` remained enabled; no device was flashed, partition changed, stable merge performed, or public release created.
