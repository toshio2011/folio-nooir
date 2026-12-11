# Shared resource catalog and compatibility contract

The review inventory is not a production manifest. One catalog contract is shared by C3, S3, Picco and Website; clients filter its typed resource entries by declared capabilities. Review-only data remains unsigned and non-installable.

## Channels and immutable assets

- Publish independent `stable` and `rc` resource channels under `resources/catalogs/`; channel discovery is independent of firmware releases and firmware version tags.
- Each channel manifest identifies an immutable snapshot under `resources/snapshots/<snapshot-id>/`. Firmware must resolve the channel manifest and then the exact immutable snapshot; it must never rely on a firmware `latest` release or `latest/download` asset.
- Large payloads use versioned assets on Folio Nooir's own GitHub Releases. A manifest entry names the exact release/tag and asset, byte length, and SHA-256. Adding a compatible pack must not require a firmware rebuild.
- Website reads this same catalog and links to the same immutable resource assets. Upstream CrossInk/CrossPoint are intake/provenance sources, never runtime download dependencies.

## Typed entries and compatibility

Every entry carries a stable resource ID, kind, resource version, format/version, byte length, SHA-256, license, provenance/source revision, immutable asset reference, and SD install path. Compatibility is explicit and fail-closed: supported profile/capability IDs (`x3`, `x4`, `x4-pro`, `x4-classic`, `picco`), format support, and applicable device/firmware constraints. Kind-specific metadata includes:

- bitmap fonts: family, one independently selectable entry per point size, style/coverage;
- native fonts: family, available static styles, supported point-size range, and native-font capability;
- languages: locale, translation keyset/version hash and supported UI capability;
- hyphenation: language/variant and CPHY version;
- dictionaries: language, format/version, license and lookup-engine requirements.

An absent profile or capability is unsupported, never “all devices”. Device-local SD fallback paths stay compatible with existing installs.

## Activation gates

Production manifests must use the approved signature and trusted-key envelope. Clients enforce HTTPS/redirect allowlisting, catalog signature, compatibility, content length, SHA-256, staged validation, atomic promotion and rollback. A failed update preserves the prior installed resource. The current review inventory, source archives and draft catalogs do not authorize device installation or Website publication.
