# Folio Nooir device-aware OTA contract

**Owner:** C3 shared application workstream
**Status:** Canonical asset names, compatibility rules, and updater integrity checks are defined. The signed-manifest trust root and S3/Picco integration remain owner-coordination gates.
**Scope:** X3, Original X4, X4 Pro, X4 Classic and Picco. This document does not change another device branch.

## Release assets

Each release has one semantic version and publishes these model-specific firmware assets:

| Device identity | Required asset |
| --- | --- |
| X3 and Original X4 (shared C3 image) | `firmware.bin` |
| X4 Pro | `firmware-x4pro.bin` |
| X4 Classic | `firmware-x4c.bin` |
| Picco | `firmware-picco.bin` |

Filenames identify the device family, not the software version. Release tags and the authenticated manifest identify the version. X3 and Original X4 share the C3 `firmware.bin`; X4 Pro, X4 Classic and Picco require their own fixed filenames and must never fall back to the C3 image. Releases older than 1.6.8 may omit the GitHub asset digest only on the X3/Original X4 compatibility path. New releases require an authenticated manifest and SHA-256 for every firmware image.

## Signed manifest payload

The canonical UTF-8 JSON payload uses lexicographically sorted object keys, no insignificant whitespace and LF-only file endings. A detached signature covers the exact payload bytes; the artifact is an envelope so the signature never needs to be reserialized. The algorithm must be selected after confirming C3, S3 and Picco verifier support and pinning one implementation:

```json
{
  "keyId": "folio-nooir-release-2026-01",
  "algorithm": "<reviewed-signature-algorithm>",
  "payload": "<base64 of canonical manifest payload bytes>",
  "signature": "<base64 signature over decoded payload bytes>"
}
```

The decoded payload has schema version 1 and binds the project, release and exact per-device binaries:

```json
{
  "schemaVersion": 1,
  "product": "folio-nooir",
  "version": "1.6.8",
  "channel": "stable",
  "assets": [
    {
      "device": "x3-x4",
      "file": "firmware.bin",
      "size": 6080800,
      "sha256": "<64 lowercase hex characters>",
      "minBootloader": "<declared compatibility floor>",
      "partition": "ota_0"
    }
  ]
}
```

Every device entry requires a unique device ID, canonical filename, positive byte size, SHA-256, minimum bootloader and supported partition/layout identity. The same release version and project identifier apply to all entries. The release pipeline must generate `SHA256SUMS.txt` from the exact bytes, include the manifest envelope and all firmware images, and reject duplicate names or conflicting manifest/checksum rows.

## Public Website & Tools metadata

The official Website & Tools repository, `toshio2011/nooir-website`, was confirmed empty on 2026-12-04. Until it is initialized, this file is the shared public metadata contract for that workstream. This section contains only public release metadata and installer requirements; it contains no signing material, credentials, or archive locations.

The website and device updater should consume the same authenticated release record. Release highlights are generated from the `## Highlights` section in the common `docs/releases/<version>.md` source; do not maintain a second hand-edited highlights list. The release-notes payload is the same document rendered as plain UTF-8 text. A proposed optional presentation block is:

```json
{
  "presentation": {
    "highlights": ["Short change summary", "Another reader-facing improvement"],
    "releaseNotes": {
      "file": "release-notes.md",
      "size": 4096,
      "sha256": "<64 lowercase hex characters>"
    }
  }
}
```

The highlights and release-notes bytes must be covered by the authenticated manifest. The website renders the highlights before offering a download. The device updater presents the same highlights before installation, pages through the verified notes, and can retain the verified plain-text notes for offline viewing under **Settings → System → Release Notes**. Notes should be fetched to a temporary file, size-checked and hashed in bounded chunks, and renamed into the per-version cache only after verification. Pagination must not require loading the full notes into RAM. The updater must reject unsigned or hash-mismatched presentation content and must not use a website-provided firmware URL as an authority.

This `presentation` block is a proposal for release-owner review and does not change the current schema version until the website, C3, S3, and Picco owners accept it. All device rows keep the canonical filenames above; the tag and signed `version` field identify the release. Asset URLs remain bound to the canonical GitHub release and TLS identity unless a separately reviewed manifest-origin change is agreed.

## Device updater requirements

1. Determine an exact supported device identity from the board/HAL contract. Unknown or ambiguous identity stops the update check.
2. Require the manifest from the canonical `toshio2011/folio-nooir` GitHub release for the selected tag. TLS certificate and hostname checks remain enabled, including the GitHub asset redirect. Never accept an arbitrary URL from manifest content.
3. Verify the manifest signature against a compiled-in public trust key selected by `keyId`. Unknown keys, malformed envelopes, bad signatures, unsupported schema, wrong product, wrong device, duplicate model rows, incompatible partition/bootloader, invalid version, missing hash, or mismatched filename stop the update.
4. Require the exact target asset from the signed manifest; do not substitute another device's image. S3 and Picco must have no code path to the C3 `firmware.bin`.
5. Compare versions with SemVer precedence. Invalid versions fail closed. Do not install the running version or a downgrade unless a separately reviewed recovery path explicitly permits it.
6. Stream the asset to the inactive OTA partition. Reject bytes beyond or below the signed size, compute SHA-256 during transfer, compare before `esp_ota_end`, and select the boot partition only after image validation succeeds. On any failure, abort the OTA handle and leave the active boot partition unchanged.
7. Retain pre-1.6.8 digest-optional compatibility for `firmware.bin` on C3 devices only. This path remains protected by exact repository URL/TLS identity. New releases require the signed manifest and a digest; no legacy exception applies to any S3 or Picco target.

## Current C3 implementation boundary

The continuation work in `ReleaseAssetPolicy` and `ReleaseJsonParser` selects the approved fixed filename for each device identity, rejects unknown targets and duplicate candidates, checks the canonical GitHub repository/tag/asset URL, parses GitHub SHA-256 metadata, and applies a strict version gate. `OtaUpdater` hashes streamed firmware before selecting the boot partition and checks the announced asset size. At source checkpoint `b4b50b6b88ff3912038fca937a126c5110842bd9`, host CTest passed 903/903 and the Original X4 C3 build plus QEMU boot passed in Actions run [47274367648](https://github.com/toshio2011/folio-nooir/actions/runs/47274367648). That result validates the existing C3 integrity path, not cryptographic manifest authentication or S3/Picco integration.

The current C3 hardware can identify X3 versus Original X4; it does not claim X4 Pro, X4 Classic or Picco device integration. This branch defines and tests the common policy boundary only. Cryptographic manifest verification is **not enabled yet** because no reviewed release public key/key-rotation policy has been supplied. Until that key contract is agreed, the manifest path is not ready for production OTA and no signed-authentication claim is made.

## Coordination needed

- S3 owner: confirm the exact X4 Pro and X4 Classic identity strings, bootloader/partition compatibility fields, and consume this shared contract without editing the C3-owned branch.
- Picco owner: confirm its device identity, canonical artifact and layout requirements using the same manifest envelope and asset table.
- Release owner: generate and protect the signing key in release automation; provide only the public key, key ID, rotation/revocation rules and test vectors for code review. Do not put the private key in source control or this environment.
- Cross-device integrator: verify the versioned C3 alias is byte-identical, each model updater selects only its row, valid signatures pass, invalid/unknown keys fail, all integrity/compatibility failures preserve the active partition, and old C3 releases still update through the legacy path.

## Validation gates

Host tests must cover each target/asset mapping, alias boundary, SemVer prerelease/build behavior, unknown-device rejection, URL identity, digest parsing, signature fixtures, duplicates, missing fields, wrong product/device/version/partition, truncation/overrun, hash mismatch and rollback behavior. Actions must build the C3 profile and run host tests. S3/Picco owners must run their own build and simulator/QEMU checks. One consolidated physical session remains the final hardware gate; no physical flashing is part of this work.
