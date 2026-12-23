# Folio Nooir 1.6.8 firmware footprint

This report uses the exact merged integration source `1979c59475c49fae310e2ca51aa5d17f07d295d4` and its preserved PlatformIO build logs, BINs and ELFs from cloud run `51307154504`. X3 and Original X4 use the same C3 profile/image. The capacities below are the configured 16 MiB flash capacity and source partition tables; physical chip capacities still need device confirmation.

## Per-profile image and static memory

`Flash used` and `RAM used` are PlatformIO linker summaries. App headroom is partition capacity minus `Flash used`. BIN size is listed separately because the emitted image includes its own padding/alignment. RAM used is statically allocated linker RAM, not free runtime heap.

| Device | Profile | Configured flash | App partition | BIN bytes | Flash used | App headroom | Static RAM used | Runtime heap |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| X3 | `gh_release_nooir168_dev_x4` | 16 MiB | 6,553,600 B | 6,281,344 B | 6,267,187 B (95.6%) | 286,413 B | 70,396 / 327,680 B | Not measured by these build artifacts |
| Original X4 | `gh_release_nooir168_dev_x4` | 16 MiB | 6,553,600 B | 6,281,344 B | 6,267,187 B (95.6%) | 286,413 B | 70,396 / 327,680 B | Not measured by these build artifacts |
| X4 Pro | `unified_x4pro_s3` | 16 MiB | 6,553,600 B | 6,522,928 B | 6,522,418 B (99.5%) | 31,182 B | 72,928 / 327,680 B | Not measured by these build artifacts |
| X4 Classic | `unified_x4classic_s3` | 16 MiB | 6,553,600 B | 6,506,528 B | 6,506,027 B (99.3%) | 47,573 B | 72,720 / 327,680 B | Not measured by these build artifacts |
| BOOX Picco | `unified_picco_s3` | 16 MiB | 15,138,816 B | 6,533,664 B | 6,533,154 B (43.2%) | 8,605,662 B | 75,016 / 327,680 B | Not measured by these build artifacts |

The C3 image size/headroom is shared by X3 and Original X4; it is not two distinct builds. Picco's larger headroom comes from its existing stock app partition and does not imply a larger firmware image.

## Embedded resource evidence

ELF symbol-size inspection (`nm -S`, data symbols only) found the same resources and byte totals in all four built profile ELFs. The two C3 devices share one result.

| Linked resource family | Bytes | Interpretation |
| --- | ---: | --- |
| Noto Serif bitmap data and metrics | 1,080,268 | Still embedded, while Noto Serif is also present as an external font pack. This is actual duplication, retained for current offline/default and compatibility behavior. |
| Arabic fallback data and metrics | 556,417 | Embedded and retained for Arabic/Quran operation. |
| Ubuntu UI bitmap data and metrics | 305,830 | Embedded UI resources. |
| Noto Sans bitmap data and metrics | 53,920 | Embedded compatibility/UI resources. |
| **Total of named font symbols above** | **1,996,435** | Exact linked symbol-size sum; it is not a predicted removable BIN delta. |

Large language or hyphenation pack payload arrays were not found in the four ELFs. The largest matching language-named data symbol was a 1,024-byte CRC table. This supports that external language/hyphenation payloads are no longer duplicated as large embedded data. The C3 workstream previously reported a matched net reduction of 322,838 B from its external language/hyphenation resource change. The current S3 and Picco images also lack large embedded language/hyphenation payloads, but no preserved matched pre/post profile pair was found to attribute a per-profile reduction to them. These ELFs do still embed Noto Serif alongside downloadable fonts, so external font packs have not reduced firmware size for that family.

## Attribution and runtime limits

The current Actions artifacts preserved BIN and ELF but omitted linker maps. The small workflow change in this branch now requires and uploads `firmware.map` for the C3, Pro, Classic and Picco release profiles. A new exact-source build is needed to obtain the map artifacts; the existing BIN/ELF and their hashes remain unchanged. The map will attribute sections to objects and archives so later optimization can distinguish code, read-only data, embedded resources and linker overhead.

Build-time RAM summaries above do not measure free heap, largest block, minimum heap, PSRAM allocation or fragmentation at runtime. Existing emulator runs are not a substitute for board runtime measurements. No runtime heap value is inferred here.

## Decision

No resource was removed in this checkpoint. The Noto Serif duplication is confirmed, but deleting it now would remove the accepted offline/default and compatibility path before replacement packs have passed the required compatibility gates. Arabic/Quran fallback remains embedded. No partition table or firmware behavior was changed. The next safe decision point is after current map attribution and replacement-pack acceptance; report actual BIN deltas for each affected profile before any removal.

## Evidence

- Source: `1979c59475c49fae310e2ca51aa5d17f07d295d4`.
- Cloud build: [Actions run 51307154504](https://github.com/toshio2011/folio-nooir/actions/runs/51307154504); artifacts `17654110931` (C3), `17652741359` (Pro), `17652995433` (Classic), and `17653105282` (Picco).
- Existing artifacts contain the exact-source BIN, ELF, build log and toolchain record. Linker maps will be available from the first successful run of the updated workflow.
