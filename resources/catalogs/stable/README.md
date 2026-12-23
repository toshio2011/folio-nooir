# Stable production resource catalogs — staged for owner review

This candidate contains the three exact detached-signed production catalogs for source revision `ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871` and stable sequence `1` (language, hyphenation, bitmap-font). All signatures were independently verified against the bundled P-256 SPKI DER. Its SHA-256 key ID is `0df836983ea03a9258775c80967c36f14f9acee4ca46b3068b829a2cf0babbfe`.

All 59 content-addressed catalog assets match the existing draft release `resources-stable-ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871` by asset name, GitHub SHA-256 digest, and byte count. The existing five notice assets are retained. This source change does not modify or publish the draft release and does not enroll a trust key or enable installation.

**Publication ordering:** do not merge this catalog update while the referenced release is still a draft. The release owner must first review and publish the existing release (without replacing its assets); then review and merge this protected-branch change. Firmware key enrollment and device installation remain separately gated by the reviewed provisioning profile and device acceptance.
