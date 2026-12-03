# Folio Nooir centralized artifact archive

Use one **private** GitHub repository with Git LFS for large, generated Nooir artifacts. Keep source, architecture records, manifests, checksums, validation summaries and recovery instructions in the reviewed source repositories. Keep BIN/ELF files, emulator images, screenshots, large logs, linker maps and evidence bundles in the archive. Do not put experimental firmware in ordinary source history or create a public firmware release.

## Archive organization

Repository: [toshio2011/nooir-artifact-archive](https://github.com/toshio2011/nooir-artifact-archive) (private; verified accessible 2026-12-03). The root `README.md`, `ARCHIVE_POLICY.md` and `ARTIFACT_INDEX.md` define the shared layout and contribution rules. Workstream roots are `folio-nooir/{c3,s3,cross-device}`, `mihonnooir/{android,windows,backend}` and `nooir-web-emulator`. Add dated immutable checkpoint directories under the owning workstream and update the central index. Preserve previous commits; do not force-push or replace an earlier candidate. Use Git LFS for large bundles and avoid storing byte-identical images twice.

## Durable S3 checkpoint: source 2756113f

- Source repository: `toshio2011/folio-nooir`.
- S3 branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Exact firmware source baseline: `2756113f2ebd9e8c05cf33e817655f1883fa338f`.
- S3-only CFF profile change: `e0f24c22fdf4ce9199f43bb400f16065dac80909`.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Toolchain: Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, esptool 5.1.2, Xtensa 14.2.0+20251107. TLS verification used the system CA store.
- Archive GitHub index commit: `dc6364a2a6c18f4ec4c8b7bc3802880b83ed12dc` (payload first added in `8472c1ee08e618e23cc446198cb64f89a9737321`; checksum correction in `500ffa9e8489aa749d289d8f15bd7356969c151d`).
- LFS object: `sha256:329b7c9f9bdc3be66b9ec7538f907d810c3c9cbe40bc158831e42be759b93e55`.
- Payload: `folio-nooir/s3/checkpoints/2026-12-03-2756113f/bundle.zip`, 183,887,976 bytes; outer SHA-256 `329b7c9f9bdc3be66b9ec7538f907d810c3c9cbe40bc158831e42be759b93e55`.

The ZIP includes exact-checkpoint Pro and Classic BIN/ELF pairs, the separate Pro CFF probe and integrated Pro/Classic CFF candidates, per-image manifests and checksums, sanitized compiler/dependency/regression logs, QEMU reports/logs/screenshots, heap snapshots, memory/linker analysis and source provenance. The byte-identical Pro CFF probe and integrated-profile BIN/ELF are stored once. Embedded verification lists are also preserved in this source repository as [`S3_checkpoint_2756113_SHA256SUMS.txt`](../artifacts/S3_checkpoint_2756113_SHA256SUMS.txt) and [`S3_CFF_integrated_SHA256SUMS.txt`](../artifacts/S3_CFF_integrated_SHA256SUMS.txt).

### Firmware inventory

| Candidate | Device | BIN SHA-256 | ELF SHA-256 | App flash | Runtime evidence |
|---|---|---|---|---:|---|
| Exact checkpoint | X4 Pro | `9f61f58e5f5e3db6ce02d259ff4f80758a4ae8d2446497bf58b87b7556709475` | `eaf1f32d7063e4852d4682b74f75b0d721635ed031ceffc7567b613f4499e966` | 93.7% | Compiled; image not represented as physically validated |
| Exact checkpoint | X4 Classic | `5227ce398cc50fac1284e3b0bcce4efbf039fe27b13a40a8f8264b98a5261ec4` | `20b55b855407c624c38523f5ffcad64e8eb414c95379fa3528bc265b2fa3cc6a` | 93.6% | Compiled; image not represented as physically validated |
| CFF probe / integrated Pro profile (one identical payload) | X4 Pro | `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08` | `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445` | 94.7% | Static OTF passed Pro firmware QEMU render, page-turn, exit/reopen; emulator-only |
| Integrated S3 CFF profile | X4 Classic | `875091e16ec795afc813a410b8f45d02c1eaff1d8340c21e428ff742d78ebddd` | `aac7a3de2c8d9b99b99989dd2b94db8832eebe6c06d6720080ebbd1583e88eab` | 94.6% | Firmware compiled; Classic SDL2 CFF runtime still open |

The CFF Classic app has 355,485 bytes remaining in its app slot. CFF adds 64,352 bytes on Classic and 64,520 bytes on Pro relative to the corresponding no-CFF image. Static RAM, DIRAM and dedicated IRAM linker figures are unchanged. The 100% dedicated-IRAM line means 15,356 bytes `.text` plus 1,028 vector bytes fill the dedicated 16 KiB region; another 84,787 bytes `.text` is charged to the 341,760-byte DIRAM region. See [`S3_MEMORY_ATTRIBUTION_2026-12-03.md`](validation/S3_MEMORY_ATTRIBUTION_2026-12-03.md) for symbol attribution and QEMU heap/cache/timing observations.

The package sidecars retain `NOOIR_DISABLE_FIRMWARE_FLASHING=1`, `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1`, `flash_performed=false` and `is_for_flashing=false`. No physical device was flashed, and no firmware release was published.

## Recovery from a fresh Cloud workspace

1. Clone the private archive with the user's existing GitHub authorization. Do not request or copy tokens into the workspace.
2. Install/configure Git LFS, checkout the desired immutable archive commit, and run `git lfs pull`.
3. From `folio-nooir/s3/checkpoints/2026-12-03-2756113f`, run `sha256sum -c bundle.sha256`; the expected ZIP size and hash are listed above.
4. Extract into a disposable directory, then verify the embedded checkpoint and CFF manifests with `sha256sum -c` from each manifest's documented root. Compare each BIN/ELF sidecar's source, SDK and target fields to this inventory.
5. Keep recovered build artifacts under the new workspace's ignored `.cloud/` directory. Never upload or flash them as part of recovery.

This recovery was performed on 2026-12-03 from a fresh repository checkout: Git LFS delivered the 183,887,976-byte object; outer SHA-256 matched, `unzip -t` passed, and all 61 exact-checkpoint entries plus all 16 CFF entries matched their embedded SHA-256 manifests. The archive index records the private object path and verification outcome. A metadata-only clone is not considered a successful recovery test.

## Durable Actions validation evidence — 2026-12-03

- Source branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`; source commit `9913b482a0511824982c3930e3839a54321b073f`.
- GitHub Actions run: `47029144961`, all jobs passed. CTest built 200 targets and passed 725/725 checks. Classic SDL2 compiled `simulator_nooir167_x4classic`, ran scripted button/menu smoke, and saved two screenshots.
- Private archive index commit: `a0b73acc4289482c3d02e2b6c2052bf99e143d1a` (runner and SDK provenance recorded there). Payload: `folio-nooir/s3/validation/2026-12-03-actions-47029144961/evidence.zip`, 131,929 bytes, SHA-256/LFS OID `33920c4b6b91f2e2afcf651cb491ba2f0715098a1c83c2173649ecb7369a2e3c`.
- A fresh clone at the archive commit ran `git lfs install --local` and `git lfs pull`; both this payload and the checkpoint bundle passed sidecar SHA-256, `unzip -t`, and all embedded checksums (10 validation files, 61 checkpoint files, 16 CFF files).
- The evidence ZIP contains sanitized logs, CTest cost data, screenshots and embedded checksums. The menu screenshot is a Classic host simulator smoke; this does not claim book reading, format parity, firmware emulation, persistence/restart, visual-diff or physical validation.

## Future milestone retention

For every meaningful firmware milestone, create a dated directory with paired BIN/ELF, SHA-256 list, sanitized source/toolchain/SDK provenance, build and regression evidence, memory report and maps, emulator/simulator evidence, known limitations and firmware-write safeguard state. Validate the bundle before upload; review privacy and ensure no credentials, signing keys, personal paths or private user data. Use Git LFS and add only one copy of byte-identical artifacts. Update the central archive index and this source branch's artifact record with archive commit, LFS object SHA-256/OID, object path and recovery test. Monitor Git LFS storage/bandwidth; never prune historical checkpoints without the repository owner's explicit decision.
