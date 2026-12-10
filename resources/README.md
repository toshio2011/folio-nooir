# Folio Nooir resources — canonical review collection

One repository, one resource owner. Firmware and Website consume the same future approved catalogs; no independent Website asset inventory. This PR is review-only, with no approved production endpoints, signatures or install enablement.

## Layout

- [catalogs/](catalogs/README.md): [machine-readable review inventory](catalogs/review/inventory.json); stable/RC reserved for approved signed catalogs.
- [fonts/bitmap/](fonts/bitmap/README.md): 20 individual CPFONT v4 files, Bitter, Noto Serif, Lexend Deca. Each available point size is a separate file.
- [fonts/native/](fonts/native/README.md): 12 static TTF faces, three families, with OFL notices.
- [languages/](languages/README.md): 30 individual Nooir-generated YAML review packs.
- [hyphenation/](hyphenation/README.md): 24 CPHY v1 binaries across 23 codes (two Finnish variants, not simultaneous install choices).
- [dictionaries/](dictionaries/README.md): pending licensed dictionaries.
- [snapshots/](snapshots/README.md): reserved for immutable accepted resource revisions.
- [candidate-review/](candidate-review/README.md): original archives, license/provenance, source snapshots and validation evidence; not runtime endpoints.

All five existing review archives have been extracted into individually accessible files, with archive/manifest checksums and source notices preserved. The original 17 transferred blobs from Website PR #3 at a3627a12d49edc29468b2010c29b5d22de44a14a remain intact. Additional CrossInk CPHY output hashes match the upstream CrossPoint release; native CrossInk Bitter/Lexend files match pinned source Git blob IDs. The incomplete offline ZIP stays in the original archive as evidence, not an accepted download. No firmware or build configuration changed.

## Publication gates

Finalize Nooir's English keyset; verify actual board/format/style/coverage compatibility, license terms and notices, bounded catalog and HTTPS transport, signed catalogs and trusted keys, staged install/rollback and runtime/physical acceptance. Maintain current SD paths and manual fallback. Large font collections should use versioned release assets under this same repository, not a separate repository or unbounded binary history. Do not point firmware to draft branch URLs or this unsigned inventory. New compatible resources should not require firmware rebuild.

CrossPoint r14's 400 files (67 families; about 934 MB), additional CrossInk native fonts and dictionary candidates remain future intake, not included or approved. CrossInk source architecture is the reference; master must approve final consumer schema, endpoints and profile identifiers. This directory is organized for review, not a promise of download readiness.

## PR #51 reconciliation

The duplicate Website intake tree from merged PR #51 is reconciled here. See [the migration record](candidate-review/website-pr3-intake.md) for the exact path/blob mapping, byte-equivalence evidence and original intake README. Original evidence remains available in Git history. No runtime assets are enabled.
