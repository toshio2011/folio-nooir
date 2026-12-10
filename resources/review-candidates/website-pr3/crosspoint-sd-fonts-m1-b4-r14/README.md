# CPFONT v4 review handoff — CrossPoint r14 candidates

Review-only materials supplied to C3 for the open/scan/style/glyph-fallback and firmware-size review requested on Website PR #3. These are the exact previously validated archives; they were copied without rebuilding or modifying their contents.

## Existing candidate packages

| Family | Archive bytes | SHA-256 | Included CPFONT sizes |
|---|---:|---|---|
| Bitter | 1,786,303 | `8fb4b1b591b6d37a78a6ce15f2d8e2e1f47a6af0eb1acd413d9dae26b7460379` | 8, 10, 12, 14, 16, 18 |
| Noto Serif (`NotoSerif`) | 1,085,376 | `75ee013c87a2ff8fb4e62224999b31b8e64c298cfdc93056d66a5777ea770bd6` | 8, 10, 12, 14, 16, 18 |

`CANDIDATE-INDEX.json` lists the six per-size asset paths, sizes, CRC32 values and SHA-256 values for each family. `fonts.json` is the exact upstream release manifest (SHA-256 `7b6adaaede219a77260968c953257f9a907ddd2f205034cdb9b6b3d8b93065bb`); `LICENSE` is its adjacent license (SHA-256 `ef1e25c2dc9f40a8c6db81073ed4633942a78c1d4e484dc52e198a5dc42cb4a6`). Source release: https://github.com/crosspoint-reader/crosspoint-fonts/releases/tag/sd-fonts-m1-b4-r14.

These are CPFONT v4 bitmap assets, not scalable TTF/OTF. Candidate output sizes are discrete and do not cover the S3/Picco 8–22 pt, one-point-step contract. The archives and release metadata do not establish Nooir device compatibility; C3/S3/Picco acceptance is pending.

## Lexend Deca style coverage metadata

`LEXEND-DECA-COVERAGE.json` records the pinned Google Fonts source and exact source/license metadata. The source is one upright variable TTF with `wght` 100–900 (default 400), and it supplies no italic face. The JSON does not claim that a CPFONT output exists. C3's existing converter may materialize regular/bold upright axis instances; italic and bold-italic are unavailable and must not be synthesized or advertised. The original OFL and pinned `METADATA.pb` are included. No Lexend font binary or generated CPFONT files are included in this handoff.

## Verification and restrictions

`SHA256SUMS.txt` covers every file in this review handoff. The two ZIPs were only copied from the existing reproducible review bundles. No font generator or archive creation ran for these packages. This handoff is unsigned candidate material, not a production catalog, download endpoint, compatibility approval or installation authorization.
