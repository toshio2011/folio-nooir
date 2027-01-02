# Schema 2 resource install fixtures (simulator/test only)

These fixtures exercise the existing schema 2 verifier and the PR #83 `VerifiedResourceInstall::publishVerifiedSelection(session, context)` callback with valid category payload bytes. They are not production resources or downloadable release assets.

## Trust and transport boundary

- `public-key.der` and `key-id.txt` are a test-only P-256 SPKI trust anchor. Its ephemeral private key was used only to sign these vectors and was deleted after generation. The key is not a production trust root.
- Load the anchor from this fixture only in host tests or a simulator build guarded by `#if defined(SIMULATOR)`. Do not link the public key into a production build or add it to `PreferencesSequenceBackend`.
- The exact URLs below are the URLs that `ResourcePackageBridge::buildReleaseAssetUrl()` derives from each signed catalog entry. They are immutable release asset names, but these assets are **not published**. The simulator fixture transport maps each exact URL to the corresponding local payload under `packages/`; it must not contact GitHub.
- The only allowed URL host in the test request is `github.com`. Do not relax production TLS, host, redirect, signature, compatibility, digest, byte-count, package-validator, transaction, or rollback checks.
- All catalogs use schema 2, stable channel, firmware `1.6.8-dev`, and X3/original X4 device mask. Each catalog has sequence 1 and an independent in-memory test ledger. Do not share one stable/RC sequence ledger among these category-specific catalogs: the current `SequenceStore` key is channel-only. Production installation must keep independent durable anti-rollback state per resource catalog/category (or use a single signed catalog sequence); production authorization stays disabled until that is resolved.

## Packages and exact selection metadata

| Kind | Test sequence | Selected ID | Version | Format | Bytes | SHA-256 | Immutable URL |
|---|---:|---|---|---|---:|---|---|
| bitmap-font | 1 | `LexendDeca` | 1.0.0 | cpfont-v4 | 111126 | `8bf14959b00382167f75b899648438f2db34bb7558c1965fe3c23f7d8c697360` | `https://github.com/toshio2011/folio-nooir/releases/download/resources-stable-d47c2952ae49b0d46b60775ef92dc117881ecba0/8bf14959b00382167f75b899648438f2db34bb7558c1965fe3c23f7d8c697360.cpfont` |
| language | 1 | `fr` | 1.0.0 | yaml-v1 | 13325 | `2b5d60f608a51a07d5843eee2fb0261c91c72fb8d4917b04e78a4e53c810353a` | `https://github.com/toshio2011/folio-nooir/releases/download/resources-stable-d47c2952ae49b0d46b60775ef92dc117881ecba0/2b5d60f608a51a07d5843eee2fb0261c91c72fb8d4917b04e78a4e53c810353a.yaml` |
| hyphenation | 1 | `fr` | 1.0.0 | cphyph-v1 | 7008 | `d4f720ce0bd3ac6c728584e1f76726db71f58699f476a82c1a0dd5cb9bc5e203` | `https://github.com/toshio2011/folio-nooir/releases/download/resources-stable-d47c2952ae49b0d46b60775ef92dc117881ecba0/d4f720ce0bd3ac6c728584e1f76726db71f58699f476a82c1a0dd5cb9bc5e203.cphyph` |
| dictionary | 1 | `english-basic` | 1.0.0 | stardict-zip-v1 | 575 | `e6d5d8100c37b6f1206e8ee629f26edc532545879d85f1559a05fad411972894` | `https://github.com/toshio2011/folio-nooir/releases/download/resources-stable-d47c2952ae49b0d46b60775ef92dc117881ecba0/e6d5d8100c37b6f1206e8ee629f26edc532545879d85f1559a05fad411972894.zip` |

- Bitmap font: selected `LexendDeca`, `pointSize=8`, `styleMask=15`; payload is a real CPFont v4 package from the existing review inventory.
- Language: selected `fr`; payload was regenerated from the current pinned English/keyset inputs at source `9c839aa52eeac5d2a7b8bebe2af526be039eb445`. Its current source/keyset hashes are embedded in the package and signed catalog; this is a simulator fixture only.
- Hyphenation: selected `fr`; payload is the real CPHY v1 package from the existing review archive. Its upstream licensing notice remains applicable.
- Dictionary: selected `english-basic`; payload is a small, valid, uncompressed StarDict ZIP built from the existing `test/stardict_package/StarDictZipPackageTest.cpp` valid-file fixture (two synthetic words). It is a package-format fixture, not a redistributable dictionary.

Provenance and package SHA-256 values are recorded in `metadata.json`. The bitmap, language, and hyphenation payloads remain review candidates; this fixture does not approve or promote them for public distribution.

## C3 activity/session injection point

The existing activity seam is `VerifiedResourceInstall::publishVerifiedSelection(session, context)` in `lib/ResourceTransfer/AuthenticatedResourceInstall.{h,cpp}`. The activity keeps its existing `ResourceDownload::Pipeline` and category dispatcher and fills the caller-owned context:

```cpp
VerifiedResourceInstall::Context context{};
context.pipeline = &pipeline;  // same pipeline whose dispatcher is &routes
context.selectedId = selectedId;
context.deviceId = "x3";
context.firmware = "1.6.8-dev";
context.cancel = &cancel;
context.categoryInstallers = &routes;
context.progress = onResourceProgress;
context.progressContext = this;
if (selectedKind == AssetCatalog::Kind::BitmapFont) {
  context.selectedPointSizes = &selectedPointSize;
  context.selectedPointSizeCount = 1;
}

// With the fixture loaded only by a simulator/host test:
AssetCatalog::VerifiedInstallSession session(options, testSequenceStore,
                                             AssetCatalog::Channel::Stable);
if (session.begin(testAnchor, 1, signatureDer, signatureBytes) !=
    AssetCatalog::AuthenticationResult::READY) return failure;
for (size_t offset = 0; offset < catalogBytes; offset += kChunk) {
  const size_t count = std::min(kChunk, catalogBytes - offset);
  if (!session.feed(catalogJson + offset, count)) return failure;
}
if (session.finish() != AssetCatalog::AuthenticationResult::OK) return failure;
const auto status = VerifiedResourceInstall::publishVerifiedSelection(session, context);
if (status != AssetCatalog::SequenceStatus::Ok) return failure;
```

Set `options.schema=2`, the exact `expectedKind`, stable channel, `expectedFirmware="1.6.8-dev"`, and X3/original X4 device mask. For the language case, bind `expectedSource` and `expectedKeyset` from the signed catalog. The fixture host integration test compiles the production `VerifiedResourceInstall` callback, `ExistingCategoryInstallerRoutes`, catalog verifier, URL builder, and download pipeline against isolated storage/installer test adapters. It feeds the signed catalogs and exact package bytes through bounded staging, hash verification, category dispatch, and sequence commit. The format-specific parser and transaction implementations remain covered by their existing focused tests; the fixture test adapters do not replace or activate production validators. The simulator transport maps only the exact signed fixture URLs to local files and never makes a network request.
