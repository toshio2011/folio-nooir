# Folio Nooir resources — review intake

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
