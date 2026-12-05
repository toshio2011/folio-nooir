# Nooir firmware AssetCatalog v1

**Status:** C3 firmware-side discovery metadata. This is not the Workstream E website distribution catalog and it does not authenticate a publisher.

## Wire format

The parser in `lib/AssetCatalog` accepts one bounded JSON object for either `translation` or `hyphenation` resources:

```json
{
  "schema": 1,
  "kind": "hyphenation",
  "channel": "stable",
  "revision": "<40 lowercase hex source commit>",
  "format": 1,
  "requires": 0,
  "notices": "notices.json",
  "sources": "sources.json",
  "entries": [
    {"code": "fi", "bytes": 1274, "sha256": "<64 lowercase hex>"}
  ]
}
```

Translation catalogs also require `source` and `keyset`, each an exact 64-character lowercase SHA-256 matching the firmware's compiled English source and ordered keyset. Translation entries require a `name`. Any entry may include `previous`, which must be a distinct SHA-256. Unknown and duplicate fields fail closed. `schema` and `format` must be `1`; `requires` must be `0`; the notice/source list paths must be the fixed `notices.json` and `sources.json` names.

## Discovery and bounds

`catalogPath()` returns these firmware-relative paths:

| Resource | Stable path | RC path |
|---|---|---|
| Hyphenation catalog | `catalogs/stable/hyphenation.json` | `catalogs/rc/hyphenation.json` |
| Finnish legacy supplement | `catalogs/stable/hyphenation/fi.json` | `catalogs/rc/hyphenation/fi.json` |
| Translation catalog | `catalogs/stable/translation/<source-sha>/<keyset-sha>.json` | `catalogs/rc/translation/<source-sha>/<keyset-sha>.json` |

The Finnish supplement remains as a one-entry compatibility path for older catalogs. Current Nooir CPHY catalogs include Finnish in the normal nine-entry list.

The parser consumes chunks incrementally, rejects catalogs over 8 KiB, limits a catalog to 48 entries and each asset to 262,144 bytes, and supports at most nine hyphenation entries. Allocate `Catalog` and `Parser` off the device task stack; their combined size is statically constrained below 16 KiB. The caller may consume output only after `finish()` succeeds.

The supported Nooir CPHY v1 language registry is exactly `de`, `es`, `fi`, `fr`, `it`, `pl`, `ru`, `sv`, and `uk`. English stays built in. Portuguese is not a Nooir CPHY v1 asset. Translation entries are filtered through the firmware's language registry callback after every entry has been validated.

## Pack formats and immutable asset paths

The catalog only describes assets. It does not parse pack payloads:

- Translation packs are UTF-8 YAML accepted by `LanguageCache`; they carry source-template and ordered-keyset hashes. The cache validates the language identity, key names, format strings, UTF-8, and the 64 KiB slot bound.
- Hyphenation packs use CPHY v1: a 24-byte little-endian header, trie payload, and CRC32. The pack store performs full trie validation before staged publication.

After a catalog entry is selected, `immutableAssetPath()` produces `snapshots/<revision>/<translation|hyphenation>/<sha256>.<yaml|cphyph>`. The digest-qualified filename is immutable for the selected source revision. `classifySource()` reports whether an installed asset matches the current hash, its declared previous hash, or neither.

The current Nooir resource formats remain available through the existing SD paths: `/.crossink/languages/<lowercase-code>.yaml` and `/.crossink/hyphenation/hyph-<code>.cphyph`. Existing settings and local installation behavior remain authoritative.

## Website catalog boundary

Workstream E's [`RESOURCE_CATALOG_CONTRACT.md`](https://github.com/toshio2011/nooir-website/blob/280dd96fe07b2c9d2bcf52b1a6e29092b7a5d892/docs/RESOURCE_CATALOG_CONTRACT.md) defines a separate website envelope with category, package ID/version, compatible device/firmware tags, size, digest, license, instructions, and `resources/packs/<category>/<id>/<version>/<filename>` paths. It accepts files up to 128 MiB and includes an `offline-bundle` category. The firmware parser above accepts only individual translation or hyphenation assets up to 256 KiB. A device client must not feed website JSON directly to `AssetCatalog::Parser` or buffer a whole offline ZIP as a firmware asset.

For the C3 development candidate, website compatibility is exact: devices `x3` and `x4`, firmware `1.6.8-dev`. Candidate asset filenames include their SHA-256 beneath the proposed versioned directory. Individual pack downloads can be adapted to the C3 parser only after a bridge explicitly validates device/firmware compatibility, pack source/keyset or CPHY format, exact byte size, and hash. Offline ZIPs remain manual downloads.

`AssetCatalog` validates bounded metadata, expected source/keyset, format fields, language registry, and declared hashes. It does not verify a signature, select a trusted host, enforce HTTPS redirect policy, or install a downloaded asset. A SHA-256 comparison detects transfer corruption but does not authenticate the catalog. Online installation remains disabled until the signed website envelope, trust-anchor/key rotation and revocation, allowed origins/redirects, staged writes, and rollback behavior are agreed and implemented.

## Distribution authenticity and installer requirements

The website distribution envelope and the firmware `AssetCatalog` remain separate formats. The website envelope may describe browser downloads and installation instructions; firmware must consume it only through a versioned adapter that checks an exact device/firmware match and maps each entry to an already supported resource format. The offline ZIP is manual-only, is never a firmware asset entry, and must retain its `complete: false` state until its declared resource kinds are actually present.

Before the firmware enables network installation, C3 and Workstream E must publish one signed-index profile that specifies canonical bytes, signature representation and algorithm, key identifier, trust-anchor source, and key rotation/revocation behavior. Signature verification must use a trust anchor provisioned independently of the catalog; a catalog cannot introduce its own trusted key. The signed bytes must cover every field that affects delivery or installation: schema/profile version, catalog revision and validity window, exact device IDs and firmware versions, immutable asset paths, format and resource ID, byte size, SHA-256, install destination, notices, and provenance. SHA-256 alone remains transfer-integrity metadata, not publisher authentication. This document does not choose an algorithm, key, or canonicalization rule on behalf of the release owners.

Each distributable pack must record its source commit and tree, generator identity/version and digest, exact input hashes, output hash and size, license, and required notices. The offline bundle must also identify each included pack and whether the bundle is complete. Reproduction must start from a clean published source tree and produce the same asset bytes and inventory. These provenance fields are published metadata; private signing keys and archive credentials must never enter source, manifests, or issues.

The firmware adapter must use HTTPS and a firmware-owned origin allowlist. Catalog-provided hosts, arbitrary absolute URLs, and cross-origin redirects are rejected; redirects may be followed only when every hop remains within an agreed allowlist. The adapter streams an individual bounded asset, checks the exact declared size and SHA-256, then runs the existing language or CPHY validator against a staged inactive bank. It atomically publishes only after every check succeeds and retains the previous committed bank for rollback. Cancellation, truncation, hash mismatch, parse failure, power loss, and storage exhaustion must leave the previous resource selection usable. The current website package-size ceiling does not override the smaller firmware asset limits.

For the current development candidate, compatibility is exact: `x3` and original `x4` with firmware `1.6.8-dev`; no S3, X4 Pro, X4 Classic, or Picco compatibility is implied. The official catalog remains empty and all online installation remains disabled until the signed-index profile, trust anchors, compatibility rules, origin/redirect policy, and rollback implementation are agreed and validated.
