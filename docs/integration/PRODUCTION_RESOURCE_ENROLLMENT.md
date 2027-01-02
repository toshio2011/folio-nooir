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

The `firmware-provisioning/` subdirectories contain the exact schema-2 JSON, hash-named payloads, generator provenance and notices. The [final unsigned inventory](../../resources/catalogs/review/final-unsigned/unsigned-resource-inventory.json) fixes the exact managed catalog bytes and manual package hashes. It includes 30 generated UI languages, nine managed CPHY packs and all 20 canonical CPFONT sizes for Bitter, Noto Serif and Lexend Deca. The separate manual inventory includes 15 native TTF faces for the existing S3/Picco file paths and 15 additional CPHY packs, including the alternate Finnish school pack. The native TTFs use the existing `native-font` schema-2 kind and firmware installer; they are not yet part of the reviewed production catalogs. Install only one Finnish variant per device. Use separate SD family directories when choosing native versus bitmap fonts with the same name.

The synthetic StarDict fixture is confined to testing. No distributable dictionary is present in the canonical inventory. Download URLs in the upstream intake index are discovery references. The unsigned candidate carries only payload bytes already checked into the canonical collection or regenerated from its pinned inputs. Keep each package's indexed notices with its download and preserve the linked provenance in the immutable snapshot.

## Owner review of current catalog candidates

The existing unsigned language, hyphenation and bitmap-font catalogs in
`resources/catalogs/review/final-unsigned/` use device mask `0x03` (X3 + Original
X4). The existing native-font review packages name Pro, Classic and Picco and
would use `0x1c`; the S3 native-font production pilot remains unset. These masks
follow `AssetCatalog.h` and `ResourceCatalogDevice.h`; do not infer support for
other profiles from a shared package format.

C3 reports a WordNet 3.0 StarDict candidate with SHA-256
`535bb880828861fbcf929892dfd0a448a2fd8d72c71b1851b9dcf5684eac49f9`. The
candidate is **not yet reviewable or signable** because its bytes, byte count,
retrievable source/revision, license text, bundled notices and exact archive
inventory have not been published to this checkout. If those checks pass, its
owner-review row is `kind=dictionary`, `assetFormat=stardict-zip-v1`,
`devices=3` (`0x03`, X3 + Original X4); the stable code, version and license
must come from the verified package metadata and notice. This row is a
proposed shape only; do not add it to any catalog or inventory yet. The current
installer does not permit online dictionary catalogs on S3/Picco. Malay
availability remains blocked on compatible redistribution rights and a
licensed package.

## Windows signing

Use PowerShell on the owner-controlled signing machine with Git, Python 3.11+ (the `py` launcher), OpenSSL 3 on PATH, and the reviewed `fonttools==4.61.1` package for native-face metadata validation. Keep the private key outside both the checkout and the generated output. From the checkout containing this guide, reproduce the recorded candidate in a new directory. Use a clean checkout with CRLF conversion disabled so the pinned source and license bytes are preserved.

Install the pinned metadata parser before signing (stage its wheel in advance if the signing machine is offline):

```powershell
py -3 -m pip install --disable-pip-version-check fonttools==4.61.1
```

```powershell
$Source = 'C:\Nooir\resource-source'
git -c core.autocrlf=false worktree add --detach $Source ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871
py -3 .\scripts\export_resource_distribution.py --source-root $Source `
  --source-commit ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871 `
  --source-tree 731df297334c253ae9deb28efec907082c4912dd `
  --firmware-version 1.6.8-dev --catalog-version 1.0.0 `
  --published-at 2026-12-18T00:00:00Z --output-dir C:\Nooir\unsigned
```

After reviewing the package inventory and notices, run the wrapper on the offline signing machine. Choose the next unused sequence separately for each category. The example uses sequence 1 only for a channel with no prior issuance.

```powershell
.\scripts\Sign-NooirResources.ps1 -Candidate C:\Nooir\unsigned `
  -OwnerKey D:\offline\production-p256.pem -Output C:\Nooir\signed `
  -LanguageSequence 1 -HyphenationSequence 1 -BitmapFontSequence 1
```

The wrapper checks each JSON against the checked-in review inventory, checks every catalog payload hash and byte count, then signs and verifies every detached signature. For a future batch, pass its independently approved inventory with `-ReviewedInventory`. A partial or failed signing run is not a publication handoff. Publish the three verified sidecar sets only after the approval and publication checks below. The manual inventory is a distribution list and requires no device catalog signatures.

## Owner approval and signing

1. Approve the binary compatibility, source, licensing, canonical URLs, sequence policy and device validation for each category. Retain the notices, source records and checksums. Protect the `resources-production` branch and make published release assets immutable. Keep the P-256 signing key offline.
2. On the signing machine run the existing-format signer for each accepted category. Use a sequence strictly above the last issued sequence for that category and channel. Native fonts use their own durable `NativeFonts` sequence scope. Never sign different bytes with the same sequence.

   ```sh
   python3 scripts/prepare_signed_resource_catalog.py \
     --catalog "$CANDIDATE/$KIND/$KIND.json" \
     --assets "$CANDIDATE/$KIND/assets" \
     --signing-key "$OWNER_KEY" --sequence "$NEXT_SEQUENCE" \
     --output "$SIGNED_HANDOFF"
   ```

   For a native-font candidate, use one schema-2 row per reviewed face: stable codes `lexend-deca-regular|bold|italic|bold-italic`, `bitter-...`, and `noto-serif-...`; `assetFormat` `ttf` (or `otf` for an accepted OpenType face); `license` `OFL-1.1`; S3/Picco `devices` mask `28`; `minPointSize` `8`; `maxPointSize` `22`; and the one-bit `styleMask` for that row. Stage each verified payload as `<sha256>.ttf` or `<sha256>.otf` under the signer’s `--assets` directory. The signer verifies the TTF/OTF signature, exact byte count, digest, family/style identity and range before creating exact-byte detached sidecars. The checked-in native assets and OFL notices are indexed in the final unsigned inventory; the generic PowerShell wrapper currently signs only language, hyphenation and bitmap catalogs, so sign the native-font category with the direct command above:

   ```powershell
   py -3 .\scripts\prepare_signed_resource_catalog.py `
     --catalog C:\Nooir\native-font-candidate\native-font.json `
     --assets C:\Nooir\native-font-candidate\assets `
     --signing-key D:\offline\production-p256.pem `
     --sequence $NativeFontSequence `
     --output C:\Nooir\signed-native-font
   ```

   Set `$NativeFontSequence` to the next unused sequence in the existing durable `NativeFonts` scope. This output is only a signing handoff; it does not enable the S3 pilot or production download path.

3. Upload the digest-named package files to the release tag printed by the signer, `resources-<channel>-<revision>`. Check each exact asset URL and digest before publishing the channel catalogs. Preserve category provenance and notices under `resources/snapshots/<revision>/<kind>/`. Publish each JSON, DER signature and decimal sequence together in one branch commit under `resources/catalogs/<channel>/`. The signed revision binds the immutable release location. Keep earlier published assets and all previously signed production bytes available and unchanged. For an independent category update, use a new approved source revision and advance only that category’s sequence and channel files.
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

## Website and Plugin Hub owner provisioning

Website PR [#4](https://github.com/toshio2011/nooir-website/pull/4) was
reviewed at head `a6d3e27bcfc2fdf216530a9a412ce7ad5d059b41`. The Website owner
must complete its independent review/merge and follow that revision's
[private relay deployment runbook](https://github.com/toshio2011/nooir-website/blob/a6d3e27bcfc2fdf216530a9a412ce7ad5d059b41/docs/LOCAL_RELAY_DEPLOYMENT.md).
The service stays inactive unless its explicit enable flag and owner-only
configuration are supplied. The owner provisions the private HTTPS origin and
certificate, same-origin Website login secret (only its hash in configuration),
durable state/backup path, enrolled per-device public identity, paired-device
capabilities, exact model/board/build/firmware tuple, and accepted inventory
source URLs and key. These are owner-only inputs; none belong in this repository
or a public Website artifact.

For Plugin Hub, approve the canonical signed payload and envelope URLs pinned to
one immutable 40-hex commit, exact-origin allowlist, P-256 SPKI DER trust anchor
and matching SHA-256 key ID, channel, sequence floor, and plugin/device/firmware
compatibility. Website rejects changed key IDs and sequence rollback. The
current contract has no online key rotation; any rotation/revocation requires
an explicit owner decision and a separately reviewed firmware trust-profile
update. Do not set production trust from an unsigned candidate. Keep the S3
pilot unset and remote installs disabled until trust, package acceptance and
physical safety gates are approved.

For WordNet, first obtain the exact C3 ZIP bytes and provenance/license evidence
listed above. If owner-approved, include it only as a `dictionary` / `stardict-zip-v1`
entry with the verified size, hash, code, version and exact license, using mask
`0x03`. Advance only the dictionary category's next unused sequence when it is
signed. Do not infer a license from the product name or modify any previously
signed catalog. Malay remains unavailable until a legal package is identified.
