# Folio Nooir 1.6.8 firmware footprint

> **Current accepted font-externalization candidate:** [native-font externalization acceptance](native-font-externalization-acceptance-1.6.8.md) records exact-source PR #108 results, final combined five-device firmware sizes/headroom, and Picco QEMU runtime measurements. The historical source-specific measurements below predate C3/S3 font externalization and are retained as baseline evidence.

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

PR #105's exact-source build now preserved maps, BINs, ELFs and logs from Actions run `51326505746`. The workflow checked out merge snapshot `2d20fd4a4865bd6cf9cbf20a466538caf9856e23`; its firmware tree is the `1979c594` integration source plus the map-retention workflow change. The run passed C3, Pro, Classic, Picco, host regression and C3 QEMU boot. The maps report these flash sections:

| Profile | `.flash.text` | `.flash.rodata` | `src/main.cpp.o` mapped input sections |
| --- | ---: | ---: | ---: |
| C3 (X3 and Original X4) | 3,388,348 B | 2,767,452 B | 2,015,835 B |
| X4 Pro | 3,255,124 B | 3,156,396 B | 2,014,256 B |
| X4 Classic | 3,236,384 B | 3,159,324 B | 2,014,192 B |
| Picco | 3,254,904 B | 3,167,288 B | 2,014,302 B |

`main.cpp.o` contains the embedded font arrays. Its roughly 2.01 MB mapped contribution is consistent across profiles. Other large input-section contributors include `Wire` (about 316–321 KB), `Epub` (234–273 KB), Arduino wolfSSL (195–224 KB), and FreeInkFont (about 135 KB). These are link-map input-section sums, not standalone BIN deltas; merged constants and section alignment mean they must not be added together to predict a final image size.

The bundled Noto Serif resources are not superseded by the external packs in the current binary: external TTF files are loaded from storage, while the bitmap family remains linked for the default and fallback path. `Noto Sans 8` is used throughout UI status labels, and Ubuntu 10/12 faces are used across menus and activity UI; neither is an unused duplicate. Removing either without a replacement would alter existing UI coverage/layout. The full Noto Serif fallback likewise remains needed to retain the existing offline size/style behavior until a compact scalable built-in fallback is accepted and validated.

One safe duplicate was confirmed and removed in commit `fb4a68b1`: 27 identical interval-table definitions are now four shared immutable tables (Roman Noto Serif, italic Noto Serif, Ubuntu and Arabic). The existing font resources, metrics and registrations are unchanged. Source table sizes predicted 6,996 B; the measured BIN reduction is 6,992 B per profile after image alignment. The Arabic 12-point regular interval table is distinct and remains separate. No partition or data format changed.

### Matched before/after firmware size

The before values are from source `1979c594`; after values are from candidate `fb4a68b1` in exact-source build run `51482513405`. The same pinned toolchains and unchanged partition tables were used. X3 and Original X4 share one C3 image.

| Device | BIN before | BIN after | BIN delta | Flash used before → after | App headroom before → after | Static RAM before → after |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| X3 | 6,281,344 B | 6,274,352 B | −6,992 B | 6,267,187 → 6,260,195 B | 286,413 → 293,405 B | 70,396 → 70,396 B |
| Original X4 | 6,281,344 B | 6,274,352 B | −6,992 B | 6,267,187 → 6,260,195 B | 286,413 → 293,405 B | 70,396 → 70,396 B |
| X4 Pro | 6,522,928 B | 6,515,936 B | −6,992 B | 6,522,418 → 6,515,426 B | 31,182 → 38,174 B | 72,928 → 72,928 B |
| X4 Classic | 6,506,528 B | 6,499,536 B | −6,992 B | 6,506,027 → 6,499,035 B | 47,573 → 54,565 B | 72,720 → 72,720 B |
| BOOX Picco | 6,533,664 B | 6,526,672 B | −6,992 B | 6,533,154 → 6,526,162 B | 8,605,662 → 8,612,654 B | 75,016 → 75,016 B |

Build-time RAM summaries above do not measure free heap, largest block, minimum heap, PSRAM allocation or fragmentation at runtime. Existing emulator runs are not a substitute for board runtime measurements. No runtime heap value is inferred here.

## Decision

The interval-table deduplication is implemented and measured across the four firmware profiles, covering all five devices. Candidate validation passed C3, Pro, Classic and Picco firmware compilation, host regression, formatting, cppcheck and C3 QEMU boot; the Linux SDL2 workflow is still running. No font face or resource pack was removed. Noto Serif, Arabic/Quran fallback, Ubuntu UI and Noto Sans UI remain embedded to preserve first-boot/offline fallback, current point sizes/styles and approved UI behavior. Full Noto Serif externalization still needs a compact scalable built-in default that preserves these behaviors across C3 and S3; the existing S3 native engine alone cannot replace C3's bitmap path.

## Evidence

- Source: `1979c59475c49fae310e2ca51aa5d17f07d295d4`.
- Current candidate maps and firmware pairs: [Actions run 51482513405](https://github.com/toshio2011/folio-nooir/actions/runs/51482513405); artifact IDs `17727430861` (C3), `17725048782` (Pro), `17725129782` (Classic), and `17724849214` (Picco).
- Earlier linker maps: [Actions run 51326505746](https://github.com/toshio2011/folio-nooir/actions/runs/51326505746); artifact IDs `17662271275` (C3), `17661440180` (Pro), `17660706330` (Classic), and `17659079845` (Picco).
- Earlier build baseline: [Actions run 51307154504](https://github.com/toshio2011/folio-nooir/actions/runs/51307154504); artifacts `17654110931` (C3), `17652741359` (Pro), `17652995433` (Classic), and `17653105282` (Picco).
- Candidate map symbols show one shared Noto Serif roman table, one shared Noto Serif italic table, one Ubuntu table and one Arabic table in each linked profile ELF.
