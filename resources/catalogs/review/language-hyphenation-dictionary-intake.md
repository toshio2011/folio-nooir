# Language, hyphenation and dictionary intake — review only

Source checkpoint: `2f4e04d73f6b57570d4f39df7ee1e2982f73fb6d`. This is a review reconciliation, not a published catalog. No runtime changes.

## UI translations

All 30 non-English translations must be regenerated from the final integrated source. Existing candidates point to `d47c2952ae49b0d46b60775ef92dc117881ecba0`. The English YAML blob changed from `39a065a35591ee6fab7f009693a800d462f42c50` to `cca0866882816c95d221fe26e70091bed3ff52d8`. A line-based inventory of STR_ keys counts 950 at the candidate source and 966 at the integrated source (16 added, 0 removed). This is a diagnostic count; the actual pack generator's parser, source hash and ordered keyset hash remain authoritative. Do not patch metadata to make stale packs pass.

New keys at this checkpoint:
- `STR_SPINE_REALISTIC`
- `STR_SPINE_FINISH`
- `STR_SPINE_WHITE`
- `STR_SPINE_SHADED`
- `STR_SPINE_COVER_ART`
- `STR_SPINE_MIXED`
- `STR_PLUGIN_HUB`
- `STR_PLUGIN_HUB_NOTICE`
- `STR_PLUGIN_HUB_EMPTY`
- `STR_PLUGIN_HUB_UNAVAILABLE`
- `STR_PLUGIN_HUB_CATALOG_LOADED`
- `STR_PLUGIN_HUB_LIMIT`
- `STR_PLUGIN_HUB_UNVERIFIED`
- `STR_PLUGIN_HUB_VERSION`
- `STR_PLUGIN_HUB_ID`
- `STR_PLUGIN_HUB_INSTALL_DISABLED`


Use a clean checkout of the final approved integration commit, with a separate staging directory:
```sh
python scripts/package_languages.py --output /tmp/nooir-review/languages.zip --pack-dir /tmp/nooir-review/languages
python scripts/package_hyphenation.py --output-dir /tmp/nooir-review/hyphenation --zip-output /tmp/nooir-review/hyphenation.zip
```
Create the staging directory first. Use the existing package tests and actual production parser acceptance; keep source revision, generated manifests, notices and hashes. No production catalog publication.

## Hyphenation

At this checkpoint both scripts/package_hyphenation.py and lib/AssetCatalog/AssetCatalog.cpp list the same nine registered external languages: de, es, fi, fr, it, pl, ru, sv, uk. English remains built in under the existing contract. Inventory contains 24 review entries for 23 distinct codes, including two Finnish variants. Regenerate these nine canonical packs from checked-in trie headers rather than choose a Finnish candidate by name. Keep the other fourteen codes review-only and outside the release catalog until registry, bank capacity, compatibility and licenses are explicitly accepted.

## Dictionary shortlist and intake rules

Start with English monolingual, Malay monolingual and English–Malay/Malay–English if a compatible licensed dataset actually exists. Existing upstream-intake.json names Wiktionary StarDict and FreeDict as discovery leads; no payload or Malay translation direction is confirmed. Keep exact per-dataset license and attribution, provenance and digest. Reject unsupported 64-bit offsets, multiple ambiguous index stems, compressed .idx.gz (decompress in staging), and unavailable redistribution permissions. StarDict requires .idx plus .dict or .dict.dz; .ifo is optional for firmware but retain metadata for review. Verify real lookup, source picker, fallback, indexing and device memory before approving. Do not distribute raw HTML definitions as if rendered text.

The review/stable/RC separation stays intact. Nothing here authorizes remote installation or signed catalog promotion.
