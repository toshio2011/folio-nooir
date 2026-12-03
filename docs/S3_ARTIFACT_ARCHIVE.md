# Folio Nooir S3 artifact archive and recovery

**Policy:** preserve each meaningful firmware checkpoint outside the temporary Cloud workspace. Keep source, technical records, inventory, checksums, manifests, tool versions and validation logs in the reviewed Nooir repository. Keep BIN/ELF bundles and other large generated files in a private GitHub repository using Git LFS; do not add them to ordinary source history or publish them as firmware releases.

## Checkpoint 2756113f

- Source repository: `toshio2011/folio-nooir`.
- S3 branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Exact firmware baseline: `2756113f2ebd9e8c05cf33e817655f1883fa338f`.
- S3-only CFF profile change: `e0f24c22fdf4ce9199f43bb400f16065dac80909`.
- Latest persistent documentation checkpoint: `595c807ef39fd29f2db50ef889de0c62672466e7`.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Toolchain: Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, esptool 5.1.2, Xtensa 14.2.0+20251107. TLS verification used the system CA store.
- Sanitized bundle: `FolioNooir_S3_checkpoint-2756113-sanitized.zip`, 176 MiB, SHA-256 `cfffa836bd8bc831a99c0070640716a7c0d3233216b7595d5d84b9a912cfbb5a`.

The bundle contains the exact-checkpoint Pro and Classic BIN/ELF pairs, a distinct CFF Pro probe and an integrated CFF Pro/Classic pair, per-image manifests, SHA256SUMS, sanitized compiler and dependency logs, regression logs, QEMU reports/logs/screenshots, heap snapshots, memory reports and source provenance. The per-file lists from the bundle are also checked in as [`S3_checkpoint_2756113_SHA256SUMS.txt`](artifacts/S3_checkpoint_2756113_SHA256SUMS.txt) and [`S3_CFF_integrated_SHA256SUMS.txt`](artifacts/S3_CFF_integrated_SHA256SUMS.txt); each list is relative to its bundle subdirectory. The 2026-12-03 regression refresh passed 42/42 FreeInk font checks (including a static OTF fixture), two 7/7 option suites, S3 raster adapter 3/3, artifact contracts 5/5 and firmware-write safeguard contract 1/1. `docs/validation/S3_MEMORY_ATTRIBUTION_2026-12-03.md` explains the linker metrics. All images remain app-only experiments with `NOOIR_DISABLE_FIRMWARE_FLASHING=1`, `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1`, `flash_performed=false` and `is_for_flashing=false`. No physical validation is claimed.

### Exact-checkpoint pairs

| Target | BIN SHA-256 | ELF SHA-256 | App use |
|---|---|---|---|
| X4 Pro | `9f61f58e5f5e3db6ce02d259ff4f80758a4ae8d2446497bf58b87b7556709475` | `eaf1f32d7063e4852d4682b74f75b0d721635ed031ceffc7567b613f4499e966` | 94.7% |
| X4 Classic | `5227ce398cc50fac1284e3b0bcce4efbf039fe27b13a40a8f8264b98a5261ec4` | `20b55b855407c624c38523f5ffcad64e8eb414c95379fa3528bc265b2fa3cc6a` | 93.6% |

### CFF candidates

| Candidate | Target | BIN SHA-256 | ELF SHA-256 | App use | Runtime evidence |
|---|---|---|---|---|---|
| Separate CFF probe / integrated S3 Pro profile (byte-identical image) | Pro | `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08` | `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445` | 94.7% | Static OTF passed Pro QEMU render, page turn, exit/reopen; emulator-only |
| S3 CFF profile integrated candidate | Classic | `875091e16ec795afc813a410b8f45d02c1eaff1d8340c21e428ff742d78ebddd` | `aac7a3de2c8d9b99b99989dd2b94db8832eebe6c06d6720080ebbd1583e88eab` | 94.6% | Compiled; Classic SDL2 CFF runtime remains pending |

The Pro CFF probe and integrated-profile image are byte-identical, so they are one artifact with two provenance descriptions rather than separate binary payloads. The integrated Classic build added the CFF define only to the S3 profile. It was built from the exact baseline plus that S3-only profile change, later recorded in checkpoint `e0f24c22`; it is not a shared C3 profile change. The 100% metric is the dedicated 16 KiB instruction-only IRAM region: 15,356 bytes of `.text` plus 1,028 vector bytes. The larger 341,760-byte DIRAM region contains another 84,787 bytes of instruction text and static data/BSS. The largest dedicated-IRAM symbols are ESP-IDF platform routines; see the memory attribution report for limits and reproduction.

## Durable storage status

The source repository is public, so firmware binaries must not be uploaded there. Creation of the intended private repository `toshio2011/folio-nooir-s3-artifact-archive` was attempted on 2026-12-03 and rejected by the GitHub connection with `Resource not accessible by integration`. No binary upload or public release was made. The sanitized bundle currently remains in the Cloud workspace and **is not yet independently downloadable**. Do not call it durably archived until the retrieval check below passes.

Once the owner provisions a private GitHub repository or grants the existing connection permission to create it:

1. Configure Git LFS and upload the sanitized ZIP under `checkpoints/2756113f/` with a small README and this inventory. Keep the repository private; never create a release for these experimental binaries.
2. Commit an immutable, dated archive pointer and preserve the archive SHA-256 in this public technical record. Avoid rewriting or force-pushing an existing archive ref.
3. From a fresh temporary checkout with private-repository access, run `git lfs pull`, verify the ZIP SHA-256, inspect the embedded `SHA256SUMS`, and run `sha256sum -c SHA256SUMS` after extraction.
4. Record the private archive URL, Git commit, LFS object OID, upload date, retrieval date, and verification result here and in `PORT_HANDOFF.md`. A metadata-only Git clone is not a successful recovery test.
5. For each later meaningful firmware milestone, archive matching BIN/ELF files, sanitized logs, maps/reports, QEMU or SDL2 evidence, source/submodule pins, dependency versions, safeguards and limitations. Keep every candidate distinct and never replace a prior checkpoint.

## Recovery from a fresh Cloud session

First check out the exact S3 source ref and initialize the two pinned SDK gitlinks using `docs/S3_CLOUD_BUILD.md`. Then fetch the matching private archive ref, run `git lfs pull`, verify the outer ZIP SHA-256 above, extract it into a disposable directory, verify its `SHA256SUMS`, and compare each image's sidecar manifest against the source commit and device profile. Keep recovered artifacts under the new session's `.cloud/firmware/` directory. If private archive access or LFS retrieval is unavailable, stop artifact restoration and report that explicitly; do not substitute a public release or ordinary Git blob.
