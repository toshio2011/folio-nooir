# Nooir private artifact archive policy

Repository: `toshio2011/nooir-artifact-archive` (private GitHub repository, ID `1481560591`). Keep this central archive private. Do not store credentials, signing keys, personal information, private reference media, personal libraries, or personal simulator fixtures.

## Shared directory layout

```text
ARTIFACT_INDEX.md
ARCHIVE_POLICY.md
folio-nooir/c3/checkpoints/YYYY-MM-DD-<source-short-sha>/
folio-nooir/s3/checkpoints/YYYY-MM-DD-<source-short-sha>/
folio-nooir/cross-device/checkpoints/YYYY-MM-DD-<source-short-sha>/
mihonnooir/android/checkpoints/YYYY-MM-DD-<source-short-sha>/
mihonnooir/windows/checkpoints/YYYY-MM-DD-<source-short-sha>/
mihonnooir/backend/checkpoints/YYYY-MM-DD-<source-short-sha>/
nooir-web-emulator/checkpoints/YYYY-MM-DD-<source-short-sha>/
experiments/<project>/checkpoints/YYYY-MM-DD-<source-short-sha>/
```

This matches the S3 archive's current structure, `folio-nooir/s3/checkpoints/YYYY-MM-DD-<source-short-sha>/`. Put profile-specific metadata under `profiles/` and keep byte-identical shared bundles in one canonical location. Each checkpoint directory contains the sanitized manifest, SHA-256 checksum file, source commit and branch, submodule revisions, SDK/dependency pins, build or simulator logs, memory report, and validation evidence. The central `ARTIFACT_INDEX.md` links those checkpoint records.

Use the archive's committed `.gitattributes` policy for Git LFS. ZIP, BIN, ELF, map, PNG, PCAP and compressed archive payloads are LFS objects; small README files, manifests, checksums, indexes and logs remain ordinary Git files. Keep finite-retention Actions artifacts until fresh-clone LFS recovery and checksum validation succeed.

The archive currently has a completed S3 checkpoint. `ARTIFACT_INDEX.md` records a fresh checkout, actual `git lfs pull`, ZIP integrity, and checksum verification for its 183,887,976-byte LFS object. At archive main `c3fc02586ed1af43f7a6d163358c133a337bb360`, the C3 row still says “Awaiting first reviewed bundle.”

## Index record

The central `ARTIFACT_INDEX.md` is a concise table of workstream, date/source revision, profiles, payload link and recovery status. A checkpoint README or machine-readable manifest alongside each payload records fields such as:

```json
project: folio-nooir-c3
checkpoint: 1.6.8-development-candidate
source_repository: toshio2011/folio-nooir
source_branch: codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02
source_commit: <full-commit-sha>
workflow_run_id: <github-actions-run-id>
workflow_artifact_id: <github-actions-artifact-id>
profiles: [original-x4]
files:
  - path: firmware.bin
    bytes: <verified-integer>
    sha256: <verified-lowercase-hex>
    lfs_oid: sha256:<verified-lowercase-hex>
  - path: firmware.elf
    bytes: <verified-integer>
    sha256: <verified-lowercase-hex>
    lfs_oid: sha256:<verified-lowercase-hex>
sdk_revisions: {}
dependencies: {}
validation: []
flash_performed: false
is_for_flashing: false
recovery_verified: false
```

Do not replace unknown values with guessed hashes, sizes or pins. When a binary SHA-256 already exists in the index, reuse one canonical Git LFS payload path and let other records reference it; do not add duplicate payloads.

## Git LFS and recovery gate

1. Clone the private repository fresh with an account that has read access.
2. Run `git lfs install`, then `git lfs pull`.
3. Confirm files are materialized, not LFS pointer text.
4. Run `sha256sum -c SHA256SUMS` from the milestone directory and compare byte counts with the manifest.
5. Set `recoveryVerified` to `true` only after all files pass in that fresh checkout; record the verifier date and archive commit.
6. Keep the source Actions artifacts until this gate passes.

The initial C3 candidate source is Actions run `46844624822`, firmware artifact `15587382938`, and host-log artifact `15587372335`, source `45a9f2cb44059e44e075a058a75ed2241d22b3bc`. The firmware artifact is still awaiting archive recovery. Its ZIP size, GitHub-reported digest and expiry are available in the source run metadata; the host-log ZIP was retrieved and its SHA-256 matched GitHub's digest. Record no file-level firmware hash until its manifest and matching BIN/ELF bytes have been retrieved and independently checked. The source firmware artifact expires on 2027-03-02; preserve it until the LFS fresh-checkout gate passes.
