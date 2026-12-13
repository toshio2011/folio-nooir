# Resource intake evidence — 2026-12-13

Review only. No production publication, direct installation, or release approval.

- Integrated source: `2f4e04d73f6b57570d4f39df7ee1e2982f73fb6d`, tree `7ce83ed5f6ac56c4435dfd8cd33db172de921550`.
- Intake tooling: `84b9c673730b2be3990b46276643cce799c788a0`.
- [Actions run 49108539804](https://github.com/toshio2011/folio-nooir/actions/runs/49108539804), resource-review job 151062715745: generation, generator tests, upstream staging and artifact upload passed.
- Artifact 16673637581: 14,020,926 bytes, SHA-256 `c1604c6f07bc625b037eab66ca73dcf0ba5f533e96d58ef16790876c3f4920d1`. GitHub expiry: 2027-01-12 12:18:26 UTC. Artifact is not permanent repository storage.

Independent inspection of downloaded ZIP: all 94 entries passed ZIP CRC verification; outer SHA-256 matched the Actions artifact digest; all 47 distribution checksum entries matched. Provenance file matches exact source, tree and tooling above. Generator evidence covers 30 UI languages and nine external CPHY packs. The font intake log reports 42/42 pinned upstream byte checks passed; 42 CPFONT entries present totaling 35,221,752 uncompressed bytes.

Basic structural inspection of all 42 fonts against the integrated CPFONT v4 header and TOC layout: valid magic/version, grayscale flag 1, four unique style IDs in range 0–3, and TOC offsets within the file beyond the header/TOC region. This is only a header/TOC sanity check, not complete glyph, interval, compression, kerning or production parser validation. Four style IDs do not establish genuine typeface variants.

Starter collection: 20 pre-existing review entries + 42 new byte-verified candidates = 62/72 planned slots. Ten generation slots remain. Do not mark fonts compatible or redistribute the new files in the canonical resource tree until exact source-font licenses, notices and upstream provenance have been reconciled. Preserve the review artifact while completing those checks; determine approved durable archive location before expiry.

Next: per-family source and redistribution audit; production-backed full CPFONT validation with measured target memory; pinned source generation for missing sizes; regenerate any packs affected by later integrated source changes. Keep catalog signing, actual device installation and physical acceptance separate. No automatic firmware build or publication requested by this evidence note.

Documentation evidence: independently recomputed the four original Pro/Picco Library/Recent action screenshot hashes from the original run artifact ZIP. All match docs/user-guide/evidence-2026-12-12.md.
