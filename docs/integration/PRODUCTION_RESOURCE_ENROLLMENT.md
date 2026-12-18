# Folio Nooir production resource enrollment

This checkpoint prepares signed resource delivery for Original X4 and X3. The stock firmware still uses its existing offline and manual paths. The Website and firmware should publish and consume the approved resources from `toshio2011/folio-nooir`.

## Prepare an unsigned candidate

Run the existing exporter against a clean checkout of the reviewed source revision. Use the exact compatibility ID of the target firmware. Select a resource version independently of the firmware version.

```sh
python3 scripts/export_resource_distribution.py \
  --source-root /path/to/clean/checkout \
  --source-commit "$REVIEWED_COMMIT" --source-tree "$REVIEWED_TREE" \
  --firmware-version 1.6.8-dev --catalog-version 1.0.0 \
  --output-dir /path/to/new/unsigned-candidate
```

The `firmware-provisioning/` subdirectories contain the exact schema-2 JSON, hash-named payloads, generator provenance and notices. The first candidate contains 30 generated UI languages, nine existing CPHY packs, and the Lexend Deca 8 pt CPFONT with its upstream and fallback OFL notices. The bitmap package matches the bytes exercised in PR #90 and advertises the supplied Regular and Bold styles. The synthetic StarDict fixture is test data. Publish a dictionary catalog only when an actual distributable, licensed StarDict package passes the existing installer checks. Other device families and native font provisioning retain their separate acceptance gates.

## Owner approval and signing

1. Approve the binary compatibility, source, licensing, canonical URLs, sequence policy and device validation for each category. Retain the notices, source records and checksums. Protect the `resources-production` branch and make published release assets immutable. Keep the P-256 signing key offline.
2. On the signing machine run the existing-format signer for each accepted category. Use a sequence strictly above the last issued sequence for that category and channel. Never sign different bytes with the same sequence.

   ```sh
   python3 scripts/prepare_signed_resource_catalog.py \
     --catalog "$CANDIDATE/$KIND/$KIND.json" \
     --assets "$CANDIDATE/$KIND/assets" \
     --signing-key "$OWNER_KEY" --sequence "$NEXT_SEQUENCE" \
     --output "$SIGNED_HANDOFF"
   ```

3. Upload the digest-named package files to the release tag printed by the signer, `resources-<channel>-<revision>`. Check each exact asset URL and digest before publishing the channel catalogs. Preserve category provenance and notices under `resources/snapshots/<revision>/<kind>/`. Publish each JSON, DER signature and decimal sequence together in one branch commit under `resources/catalogs/<channel>/`. The signed revision binds the immutable release location. Keep earlier published assets available. For an independent category update, use a new approved source revision and advance only that category’s sequence and channel files.
4. Independently verify the public SPKI DER fingerprint and use it to create the approved build profile. Keep any test key out of this profile. Set `NOOIR_RESOURCE_CATALOG_PROFILE_HEADER` to the header name in the provisioned build. The header supplies the following values using the owner’s public DER bytes and verified fingerprint.

   ```cpp
   // kResourcePublicDer contains only the independently verified P-256 SPKI DER.
   inline constexpr AssetCatalog::TrustAnchor kResourceTrust{
       "<64-character lowercase SPKI SHA-256>", kResourcePublicDer, sizeof(kResourcePublicDer)};
   inline constexpr auto kResourceChannel = AssetCatalog::Channel::Stable;
   inline constexpr char kResourceFirmware[] = "1.6.8-dev";
   inline constexpr uint64_t nooirResourceMinimumSequence(AssetCatalog::Kind kind) {
     switch (kind) {
       case AssetCatalog::Kind::Translation: return 1;  // Replace with the approved enrollment floor.
       case AssetCatalog::Kind::Hyphenation: return 1;
       case AssetCatalog::Kind::BitmapFont: return 1;
       default: return 0;  // Category stays disabled until its first approved sequence.
     }
   }
   ```

5. Validate the provisioned build on X3 and Original X4 against the actual signed publication. Confirm installation, cancellation, interrupted writes, rollback rejection, unavailable network fallback, and first enrollment from the approved sequence floor. Settings uses the existing Wi-Fi selector for the resource session. Metadata requests restrict HTTPS to `raw.githubusercontent.com` without redirects. Asset requests restrict GitHub HTTPS redirects to `github.com` and `release-assets.githubusercontent.com`.

The signer covers the catalog bytes exactly using the existing detached signature domain. Firmware reads the sidecars, streams the catalog into `VerifiedInstallSession` and commits the sequence only after the existing category transaction succeeds. Each category and channel has its own durable monotonic state. A mismatched catalog and sidecar fetched during a publication update fails closed and can be retried.

Routine compatible catalog updates use the existing enrolled public key and require no firmware rebuild. A key rotation or revocation requires an owner-approved firmware profile update over the existing trusted firmware delivery path. Carry forward sequence state and advance the sequence when rotating keys. Removing a compromised key from the current catalog does not revoke it from devices with the old trusted firmware.
