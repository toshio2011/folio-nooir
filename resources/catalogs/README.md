# Resource catalogs

`review/inventory.json` is an unsigned review index, not the firmware catalog schema. No public endpoints, no approved entries. `stable/` and `rc/` are reserved for release-owner-approved signed manifests. Follow CrossInk's separation of catalog and immutable snapshots, preserve exact format/profile/translation-keyset constraints and use approved HTTPS endpoints. Consumer schema, signature and redirect allowlist remain Master alignment gates. Large catalogs must be bounded/paged for C3. Never use branch URLs or review paths as production download URLs.
