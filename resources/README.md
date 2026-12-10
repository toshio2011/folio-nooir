# Folio Nooir resources

Canonical resource collection, owned by this repository. Website and firmware consume the same approved inventory. This PR is review-only: no production endpoint, signature, release or installation enablement.

## Layout

- [catalogs/](catalogs/README.md): review inventory and reserved stable/RC channels.
- [fonts/bitmap/](fonts/bitmap/README.md): CPFONT family and point-size assets.
- [fonts/native/](fonts/native/README.md): static TTF/OTF family folders and notices.
- [languages/](languages/README.md): Nooir-compatible editable YAML.
- [hyphenation/](hyphenation/README.md): individual CPHY files.
- [dictionaries/](dictionaries/README.md): licensed dictionary candidates.
- [snapshots/](snapshots/README.md): immutable accepted revisions reserved for future publication.
- [candidate-review/](candidate-review/README.md): exact original archives, sources and verification evidence; not download endpoints.

Individual review payloads are grouped by type and family. Git reuses the original blob IDs; no binary data changes. Large bitmap collections belong in versioned release assets in this same repository. Do not interpret the unsigned review inventory as a runtime manifest.


This is the canonical repository location for the resource inventory: UI languages, hyphenation, fonts and dictionaries. These transferred files are **review-only** candidates, not approved downloads or production catalog entries. The companion Website is a client of this inventory; no independent asset repository is required.

## Candidate inventory

- [Languages and hyphenation](candidate-review/1.6.8-dev-c3-resources-d47-20261208/README.md): 30 UI language packs, nine CPHY v1 packs, incomplete offline bundle; X3/original X4 development candidate. Recheck final English source/keyset and device compatibility.
- [Bitmap fonts](candidate-review/crosspoint-sd-fonts-m1-b4-r14/README.md): Bitter and Noto Serif CPFONT v4 archives, upstream manifest and notices. A later Lexend Deca base64 archive is also preserved; the older README and index do not describe it, so verify its contents and coverage before acceptance.
- [Native fonts](candidate-review/native-noto-serif-ttf-c5f82709/README.md): four-face Noto Serif TTF review archive, with manifest, OFL and checksums. S3/Picco acceptance remains pending; do not offer it to C3.
- [Dictionaries](dictionaries/README.md): no verified distributable production dictionary pack in this intake.

## Provenance and safeguards

Copied byte-for-byte from [Website PR #3](https://github.com/toshio2011/nooir-website/pull/3) at source commit `a3627a12d49edc29468b2010c29b5d22de44a14a`. All 17 transferred Git blob IDs were matched between repositories. The existing archived checksums and licenses are preserved; archive internals were not independently revalidated in this transfer. The older 7a81 language candidate stays at its source for historical evidence; use the newer d47 candidate as the review input, not as final release output.

No firmware, build configuration, runtime endpoint, production catalog, release or publication workflow is changed. Do not enable download or installation based solely on this intake. Before distribution, verify exact firmware/board/format compatibility, source and licenses, archive integrity, hashes, size limits, signed catalog and trust anchors, staged installation and rollback. Publish accepted versioned assets under the existing Folio Nooir GitHub repository; the Website should link to the same assets. Preserve manual SD fallback and the existing compatible font downloader until replacement acceptance. Adding a compatible optional asset should not require a firmware rebuild.

## Adding packs

Use pinned upstream sources, review redistribution terms, record immutable source revision and license notices, verify format and target profiles, generate checksums and compatibility metadata, then submit for review. Keep unsupported or unsigned candidates out of the production catalog. Do not overwrite immutable published asset versions. Exact release hosting and signed-catalog layout remain integration work.

## CrossInk-first expansion (2026-12-10)

- [Additional hyphenation candidates](candidate-review/crossink-hyphenation-extra-d53849e1/README.md): 15 real CPHY v1 files plus exact pinned patterns/tries and notices. All 15 committed payloads match the SHA-256 digests in CrossPoint's hyphenation-v1-d81cc50 release; header, length, code, root bounds and CRC checks passed. Total inventory now 24 distinct CPHY candidates (9 earlier + 15 new). Finnish is recognized by baseline registry; other languages require profile/registry/store and case-fold acceptance. Local SD support and managed install differ. No device tests or production publication.
- [Native Bitter](candidate-review/crossink-native-bitter-d53849e1/README.md) and [native Lexend Deca](candidate-review/crossink-native-lexend-d53849e1/README.md): four scalable TTF faces each, copied byte-for-byte from pinned CrossInk d53849e1 with OFL notices. Together with existing native Noto Serif archive, three native family candidates; no C3 native-font claims. Font coverage and exact profile/runtime acceptance still pending.
- CrossInk v1.4.0 Bitter, ChareInk and Lexend Deca release ZIPs and CrossPoint r14 (400 CPFONT files, 67 families, 934207170 bytes) are further upstream candidates, not mirrored in this intake. Use release assets rather than bloating firmware Git history for the large collection; binary release asset transfer and per-family notices/compatibility review are outstanding. CrossInk translations need Nooir's final keyset rather than wholesale replacement.

All additions remain review-only. Do not enable endpoints or installers, or treat this inventory as a signed production catalog. Master owns one consumer contract; resource collection and licensing stay centralized.
