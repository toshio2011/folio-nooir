# Source lineage evidence — 2026-12-18

Supplement to DISTRIBUTION.md; not production approval.

## Hypher

The pinned firmware [update script](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/scripts/update_hyphenation.sh) sets HYPHER_SOURCE_REV to 181f0a97bdb938b42f5557cf48cd57a38d24ae77. The [complete upstream tree](https://github.com/typst/hypher/tree/181f0a97bdb938b42f5557cf48cd57a38d24ae77) was verified through GitHub's tree API. It includes NOTICE, licenses, original pattern files and compiled tries.

| Code | Pattern Git blob SHA-1 | Trie Git blob SHA-1 | Trie bytes |
|---|---|---|---:|
| ru | 207e39bc0834f2262bf131006149eedc8f992930 | e75a3a8ddb00c212981374082df5d62fe766992c | 33344 |
| sv | 120ca24ed603e3dfc3e88b5abf6516d3a5f60e4f | b54b0e6053bc90627e65fbfb51081d4423c8c83c | 23595 |
| uk | 2e1c8ce852ab5a065cdbd1b571d0ee019cb68df7 | 3a0bae93940333c8423c71d37ae6507704291407 | 21312 |

Upstream source revision and source availability established. Remaining: compare reconstructed upstream trie bytes against the pinned generated headers, reconcile upstream NOTICE (83126 bytes) with bundled notice (83060 bytes), and verify complete LPPL distribution obligations. Do not equate tree metadata with byte verification.

## CPFONT names

[Pinned converter](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/lib/EpdFont/scripts/fontconvert_sdcard.py) lines 817–819 writes a 32-byte v4 header (magic, version, flags, style count, reserved bytes); lines 977–1013 use the name for output directory and filename. This establishes header structure, not an exhaustive inspection of all upstream binaries.

Reviewed names: Bitter vs reserved Bitter Pro; LexendDeca vs reserved RevReading Lexend; NotoSerif with no reserved name identified in reviewed notice. No exact reserved-name match. Do not rename or regenerate solely on this evidence. Confirm OFL naming interpretation and CrossPoint converter/package provenance before approval.

[Lexend candidate manifest](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/resources/fonts/bitmap/LexendDeca/candidate-manifest.json) pins google/fonts 1179807583d55291a13604e30b6affd988d08bb4, source blob e200445d9b2ca77e07d4ac09c5d41f71946b5a02, and converter baseline b74db7b7ab85e67308ed6c28688eee0c4ba9053d. Regular and bold only; Noto Sans fallback attribution required.

Publication HOLD remains. No payload or signature changes.
