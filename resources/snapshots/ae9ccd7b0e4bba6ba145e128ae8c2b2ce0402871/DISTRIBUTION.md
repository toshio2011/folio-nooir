# Initial resource distribution record — publication HOLD

Firmware source: ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871. Initial batch: 20 bitmap fonts, 30 language packs, nine CPHY packs. This record is supplementary; it does not approve candidates, modify signed catalogs, or authorize publication.

## Notices to accompany the release

- Language: [MIT license](language/LICENSE.txt), [provenance](language/sources.json).
- Hyphenation: [complete Typst Hypher notice](hyphenation/LICENSE.txt), [provenance](hyphenation/sources.json). Preserve the notice verbatim. de, es, fi, fr, it, pl: MIT; ru, sv, uk: LPPL-1.3c, as classified by the bundled notice.
- Bitmap fonts: [provenance](bitmap-font/sources.json), [notice hashes](bitmap-font/notices.json). Include the full pinned [combined font notice](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/resources/fonts/bitmap/LICENSE), [Lexend OFL](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/resources/fonts/bitmap/LexendDeca/OFL.txt), and [Noto Sans OFL](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/lib/EpdFont/builtinFonts/source/NotoSans/OFL.txt). Verify embedded names and any additional source notices before approval.

Release and offline bundle must provide the applicable complete notices alongside payloads, not merely hashes. Keep the original license texts unchanged.

## Hyphenation transformation disclosure

Nooir embeds precompiled Hypher binary tries as C++ arrays using [generate_hyphenation_trie.py](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/scripts/generate_hyphenation_trie.py): it removes the four-byte big-endian root address and adjusts the root offset. [package_hyphenation.py](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/scripts/package_hyphenation.py) extracts the array and wraps it in a CPHY v1 header containing language, root offset, length and CRC32. Nooir does not claim upstream maintenance or support.

Pinned generated headers: [Russian](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/lib/Epub/Epub/hyphenation/generated/hyph-ru.trie.h), [Swedish](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/lib/Epub/Epub/hyphenation/generated/hyph-sv.trie.h), [Ukrainian](https://github.com/toshio2011/folio-nooir/blob/ae9ccd7b0e4bba6ba145e128ae8c2b2ce0402871/lib/Epub/Epub/hyphenation/generated/hyph-uk.trie.h).

LPPL clauses 6–7 require change disclosure and sufficient access to the original and derived work where applicable. The above establishes the immediate transformation, not the exact upstream Hypher revision or complete upstream work. HOLD those three packs until the upstream source and transformation lineage are verified.

## Release gates

- [ ] Confirm upstream LPPL source lineage and sufficient source availability.
- [ ] Confirm OFL reserved-name compliance and production approval for all 20 review-only fonts.
- [ ] Attach complete notices to release and offline bundle; verify hashes and access.
- [ ] Coordinate repository-wide immutable releases with firmware owner.
- [ ] Publish approved payload release, then existing signed catalogs; verify public endpoints and trust enrollment.
- [ ] Complete target compatibility and installation acceptance.

Do not regenerate or re-sign unless a specific correction requires it. Do not publish partial catalogs without an explicitly approved revised signing plan.
