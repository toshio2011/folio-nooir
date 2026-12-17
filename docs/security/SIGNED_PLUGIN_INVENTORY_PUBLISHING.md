# Signed Plugin Inventory — Candidate Publishing Procedure

Status: development tooling only. The firmware Plugin Hub imports signed inventories from SD after production trust enrollment. The current production build has no enrolled plugin catalog key.

## Reuse boundary

This publisher uses the existing detached P-256/SHA-256 signing message and key-ID convention from `lib/AssetCatalog/AuthenticatedCatalog`: domain including NUL, format byte `01`, uint64 sequence in big-endian, SHA-256(SPKI DER) as 64 lowercase hex, and the exact UTF-8 JSON bytes. It does not create another crypto format or copy package payloads.

The firmware library uses the alternate signed payload mode of `AuthenticatedParser` to verify the original bytes before validating the v1 inventory. `SignedPluginInventory` requires an enrolled public key, expected channel, exact catalog URL, and same-origin release asset base. HTTPS callers must disable redirects. Use the plugin scope of `PreferencesSequenceBackend` and commit the sequence only after a successful bundle transaction. The publisher's activation field identifies a candidate envelope. Trust comes from the enrolled key and caller configuration.

An adopted CrossPoint package can be included in the signed inventory. The upstream unsigned catalog provides no authorization.

## Inventory input

Create exact JSON bytes with schema `nooir.plugin.inventory.v1`, channel `stable` or `rc`, and a bounded `plugins` array (maximum 128). Each record carries stable ID, version, source (`nooir` or `crosspoint`), exact compatible device and firmware lists, and a list of package files. Each file has a flat filename, immutable repository-relative path, byte length and lowercase SHA-256. The tool rejects duplicate JSON members, duplicate IDs/names, traversal paths, unsupported fields, oversized inputs and mismatched on-disk package bytes. Use unescaped ASCII tokens, URL-safe path segments under 192 bytes and at most 4 MiB total per plugin. Keep package paths immutable and versioned; inventory revision changes get a strictly increasing sequence per channel.

## Candidate generation

Use an isolated, trusted workstation with OpenSSL 3.x and Python 3.10+. The signing key path is read by OpenSSL and is never copied into the output bundle. Keep the key offline and do not invoke this command from GitHub Actions with a production key.

```sh
python3 scripts/prepare_signed_plugin_inventory.py \
  --catalog resources/plugin-catalogs/rc/inventory.json \
  --assets-root resources \
  --signing-key /secure/offline/nooir-plugin-release.pem \
  --sequence 1 \
  --output /tmp/nooir-plugin-inventory-candidate
```

Use a new output path each time. The command validates every referenced package's exact size and digest, signs the original catalog bytes without reserialization, immediately verifies the signature against the derived public key, and writes the exact catalog as `inventory.json`, detached `inventory.sig`, metadata as `inventory.envelope.json`, and the public key as `public-key.spki.der`; it never copies a private key into the bundle. The tool creates a local candidate bundle only; it does not publish an official GitHub Release, mutate trust state, or activate firmware installation. Keep this as an offline owner-operated workflow while the default branch lacks an approved candidate-dispatch route. Do not add production signing to GitHub Actions. Official asset publication remains an owner-gated follow-up after trust enrollment. The signature is randomized ECDSA, so reproducibility applies to the catalog and package inventory, not signature bytes.

Review the catalog diff, compatibility, licenses/provenance, exact asset hashes, monotonic sequence and signature verification. A development key may be generated temporarily for isolated tests, but its private material must be deleted after testing. Never commit a private key, place one in an issue/chat/log/artifact, or use a test key as a production pin.

## SD workflow

With firmware configured for the approved release, place the signed catalog and envelope at `/plugins/inventory.json` and `/plugins/inventory.envelope.json`. Put the matching flat package under `/plugins/import/<id>/`, then select its row in Plugin Hub. An update uses the matching package from the import folder and revokes prior enablement. Disable and Remove revoke enablement independently of catalog availability. Removing a managed package leaves the import folder in place. Enabling stores consent in device preferences for the verified catalog and package ID and grants zero reader permissions.

## Online workflow and companion

The Browse online plugins row uses the existing CA verified HTTP client. Enroll the immutable catalog URL, envelope URL, package base and exact HTTPS host in `PluginHubSession.cpp` with the public key and compatibility IDs. The release host must serve direct HTTPS 200 responses. Redirects are disabled. The signed file list drives bounded downloads into the private transaction stage. The verified bundle replaces the live package only through the existing transaction. A cached catalog is authenticated again whenever it is read.

The device Web UI exposes Plugins at `/plugins`. Enabled packages with a verified `plugin.js` of up to 32 KiB can register a render callback through CrossPoint's `registerPlugin` API. Each plugin runs in a sandboxed frame. The companion provides no reader data, device writes, HTTP relay, jobs, or firmware execution. Disable, remove, or update a plugin to revoke access for subsequent loads. Close existing browser tabs to stop code they already loaded.

The original CrossPoint per-file installer and browser registration/render flow are pinned to `665c2ec29fa3a8d5c0d47a34342d317446b8542b`. See `licenses/CrossPoint-Plugin-Host-MIT.txt`.

## Production key enrollment — owner action required

No production key has been generated, enrolled, or activated by this work.

1. The owner selects two key custodians and an offline signing device or HSM. On a trusted, patched offline workstation, generate an ECDSA P-256 signing key using the custodian-approved procedure. If software key generation is approved, the OpenSSL form is `umask 077; openssl ecparam -name prime256v1 -genkey -noout -out nooir-plugin-release.pem`. Store it encrypted/offline where supported; do not move it into this repository or ordinary CI secrets. Keep two protected recovery copies under separate custody.
2. Derive only the public SubjectPublicKeyInfo DER: `openssl pkey -in nooir-plugin-release.pem -pubout -outform DER -out nooir-plugin-release.spki.der`. Calculate `openssl dgst -sha256 nooir-plugin-release.spki.der`. The enrollment fingerprint is the digest bytes in lowercase hex prefixed by `SHA256:`. Independently recompute and compare the 64 hex digits on two trusted systems.
3. Through the approved owner review, submit the public DER, exact fingerprint, intended channel/scope, custodians, creation date, backup/revocation contact, and recovery procedure. Public key material may be reviewed; the private key never leaves owner custody.
4. Owner approval is required before adding the public key and exact fingerprint to the firmware trust-anchor configuration. The current implementation has direct pins, not a production root/keyset rotation protocol. A pin change or revocation therefore requires a reviewed firmware update and validated rollback/recovery; do not claim online key rotation.
5. Before activation, test valid signatures, wrong key/fingerprint, modified bytes, duplicate JSON fields, wrong schema, incompatible devices/firmware, expired/revoked policy when implemented, replayed/equal sequence, power loss and install failure. The durable sequence must commit only after the existing transactional installer succeeds.
6. Only after separate owner approval may a protected publishing environment upload the reviewed catalog and immutable assets to the official Folio Nooir repository release. CI must never expose the signing key. Publish stable/RC independently of firmware releases and retain the prior approved snapshot for rollback. This repository currently has no approved production signing secret, production pin or authorized publisher workflow; uploading is consequently gated.

The owner must explicitly approve both the trust anchor and the publication mechanism. Until then, only local development fixtures and offline candidate bundles are permitted.
