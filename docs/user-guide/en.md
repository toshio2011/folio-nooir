# Folio Nooir 1.6.8 — User Guide (English)

**Development draft · 8 December 2026 · Not a release announcement or flashing authorization.**

Folio Nooir is a bookshelf-first e-reader firmware: organize your books, make the page comfortable to read, and keep reading even when offline. This manual describes retained 1.6.7 workflows and the intended 1.6.8 experience. A feature described here is not a promise that it has passed acceptance on every device. Sections marked **Pending** must be reconciled with the exact approved release before publication.

[Bahasa Melayu](ms.md) · [Guide index and completion checklist](README.md) · [Current public README](../../README.md)

## 1. Getting started safely

The 1.6.8 development targets are XTEINK X3, Original X4, X4 Classic, X4 Pro and BOOX Picco. A target is not the same as an approved firmware download. The official 1.6.7 release is for the original X4 only.

| Model | Intended input | 1.6.8 installation status |
| --- | --- | --- |
| XTEINK X3 | Physical buttons; additional capabilities depend on board revision | Pending exact-board acceptance |
| XTEINK Original X4 | Physical buttons | Pending exact-board acceptance |
| XTEINK X4 Classic | Physical buttons | Pending exact-board acceptance |
| XTEINK X4 Pro | Physical buttons and touch | Pending exact-board acceptance |
| BOOX Picco | Physical buttons and touch | Pending exact-board acceptance |

Before updating:

1. Identify the exact model and hardware revision. Similar-looking devices are not interchangeable.
2. Back up the entire SD card, including hidden directories, and retain a known-good recovery method and firmware for your own board. A copy of books alone is not a complete backup.
3. Wait for a board-specific approved download, checksum, image type and installation/recovery instructions. Do not substitute a BIN, offset or procedure from another device.
4. Ensure adequate power and a reliable connection. Stop if the identity, checksum or recovery prerequisites do not match.
5. After an authorized update, verify boot, input, storage and a test book before relying on the device.

**Pending:** exact validated artifacts, board-specific flash/update methods, supported revisions, restore procedures and known limitations. The guide intentionally provides no experimental flash offsets or erase instructions. Follow the [release page](https://github.com/toshio2011/folio-nooir/releases) and the [internal acceptance gate](../integration/FOLIO_NOOIR_1.6.8_UNIFIED_INTEGRATION.md) for status. Do not flash a candidate just because it compiled.

## 2. Navigate your reader

On button-driven devices, follow the visible navigation hints to select an item, confirm, return, move between pages or open actions. A short press and a long press may do different things. Button mappings and power actions can be configurable. On touch-capable profiles, tap an item and use supported gestures alongside the physical controls; don't assume every model has touch, tilt or a frontlight.

Use the Reader action menu for book actions, the quick-settings overlay for reading adjustments, and the full Settings screen for broader preferences.

**Pending:** per-device button diagram, default mappings, gesture/long-press table, touch lock, and final menu labels. Verify on each approved hardware profile.

## 3. Add and organize books

Copy your legally obtained books to the SD card, using folders if you like. With the card safely mounted in the reader, open **Library**, navigate to a file and open it. When you return, check **Recent** to continue. Books reaching 100% can move to **Finished** automatically.

| View | Purpose |
| --- | --- |
| Library | Browse folders/files and search by filename |
| Recent | Resume books you have opened |
| Finished | Revisit completed books |

Use the context menu (long press on supported controls) for book details, status, progress reset, cache refresh and other available actions. Removing a book from a shelf is not necessarily the same as deleting its file; read the confirmation before accepting. In a large library, prepare missing book details when convenient rather than repeatedly rebuilding the whole library. Use **Stop for now** if available.

| Reference: Library | Reference: EPUB reading |
| --- | --- |
| ![Original X4 Library, earlier simulator](../development/screenshot-gallery/folio-nooir-1.6.8/X4/library.png) | ![Original X4 EPUB reader, earlier simulator](../development/screenshot-gallery/folio-nooir-1.6.8/X4/reader_EPUB_page1.png) |

*Actual development simulator images from 5 December 2026, source 89c76b5, synthetic books. Not final 1.6.8 screens or physical acceptance. See [gallery provenance](../development/screenshot-gallery/folio-nooir-1.6.8/README.md).*

## 4. Personalize your bookshelf

Choose among the existing themes: Classic, Lyra, Lyra 3-Cover, Rounded Raff, Folio Nooir and Carousel. Folio Nooir Main provides the familiar bookshelf experience; Folio Lite emphasizes lighter, faster shelf layouts. Recent and Finished can keep independent layout preferences. The 3/5-cover Carousel and one/two/three-row Spine layouts depend on the chosen theme.

Spine decorations, finishes, cover-based artwork and Light/Dark behavior are being reconciled for 1.6.8. **Pending:** final four-decoration/three-finish controls, exact labels, layout comparison and accepted screenshots of all six themes and Lite. Do not infer the final appearance from historical screenshots.

## 5. Read books and manga

| Format | What it is | Typical reading controls |
| --- | --- | --- |
| EPUB | Reflowable books | Font, spacing, contents, bookmarks, footnotes |
| TXT | Plain text | Font, spacing, navigation |
| XTC | Pre-rendered 1-bit image pages | Fit, page/percent navigation, direction |
| XTCH | Pre-rendered 2-bit grayscale pages | Fit, page/percent navigation, direction |
| CBZ | Comic/manga image archive | Fit width/page, landscape, zoom/pan, LTR/RTL |

Controls vary by format. Text styling does not change text already baked into an image page. CBZ is an existing experimental reader; large images may be slower to decode. Start with Fit Width for ordinary manga and choose RTL for right-to-left titles when appropriate. Use compatible conversion tools for unsupported files. Direct PDF and FB2 reading are not currently implemented; conversion is separate from device reading. Markdown is a retained workflow to recheck before release.

![Original X4 CBZ reader, earlier simulator](../development/screenshot-gallery/folio-nooir-1.6.8/X4/reader_CBZ_page1.png)

*Development reference: source 89c76b5, synthetic CBZ. Final capture pending.*

## 6. Make reading comfortable

From Reader settings, choose the available font family, size, margins, line/word/character spacing, alignment, text darkness, hyphenation, embedded styles and Dark Mode as appropriate to the format. Use global defaults for most books, per-book settings when a particular book needs different typography, and named presets where supported. Changing typography may rebuild pagination; this is normal.

Status bars can show supported reading and device information; top/bottom visibility and layout options are under development for 1.6.8. Reader settings should not overwrite the book's original file.

**Pending:** exact overlay geometry, settings locations, all status-bar fields, preview behavior and final per-format controls. The intended scalable range is 8–22 pt in 1 pt steps on capable profiles; C3 uses the sizes actually supplied by compatible bitmap families. Existing 12/14/16/18 pt settings should migrate without unwanted size changes. Do not advertise the new range as available until integration is verified.

## 7. Fonts, languages and hyphenation

Use a compatible SD font family with glyphs for the scripts you read. The existing bitmap workflow uses `.cpfont` files under `/.fonts/<family>/` (preferred) or `/fonts/<family>/`. Both roots are supported; the hidden root wins if names collide. Keep matching style files together. Reader and UI font sizes are separate; CJK UI fallback requires suitable size-matched glyphs. See [SD card fonts and custom conversion](../sd-card-fonts.md).

Existing installation methods include Manage Fonts, the reader-owned web Fonts page, and manual SD copy. **Pending:** validate the actual 1.6.8 font download endpoints and per-device availability, supported static TTF/OTF families and publisher-font chooser. Do not assume variable fonts, collections, arbitrary font files or bitmap scaling are supported.

Language packs translate the interface; hyphenation packs control word breaking in supported text reading. They do not translate books or replace a missing character font. The development C3 resource contract keeps English built in; compatible external YAML language packs use `/.crossink/languages/<code>.yaml` and CPHY hyphenation packs use `/.crossink/hyphenation/hyph-<code>.cphyph`. Follow the accepted package instructions and device compatibility fields before installing. Missing or invalid translations fall back to English; absent optional patterns use the supported generic fallback.

The intended resource collection is hosted through the existing Folio Nooir repository, with compatible font, language, hyphenation and dictionary downloads plus optional offline bundles. Resources remain independent of firmware updates where compatible. **Pending:** final versioned catalogue, licenses, checksums, download links, package availability and all-board acceptance. The current 30-language/nine-hyphenation C3 development candidate is unsigned and not a public catalogue. New remote installation is disabled pending trust and transport requirements. See [resource contract](../integration/FOLIO_NOOIR_RESOURCE_PACK_CONTRACT_2026-12-04.md).

### Install an approved offline resource pack

Choose a package that explicitly lists your device and firmware version. Back up your SD card and check the published SHA-256 before copying. Extract the package on a computer first; do not copy the entire download ZIP into a font or dictionary directory.

| Resource | SD card location | Important requirement |
| --- | --- | --- |
| Bitmap font | `/.fonts/Bitter/Bitter_14.cpfont` | CPFONT v4, correct family and point size; one file bundles the styles |
| UI language | `/.crossink/languages/<lowercase-code>.yaml` | Exact firmware English source/keyset compatibility |
| Hyphenation | `/.crossink/hyphenation/hyph-<code>.cphyph` | CPHY v1; supported codes de, es, fi, fr, it, pl, ru, sv, uk |
| Dictionary | `/dictionaries/<name>/` | Matching uncompressed IDX and DICT/DICT.DZ files |

On X3 and Original X4, use bitmap fonts at available installed sizes; a TTF/OTF file alone is not a C3 font. On native-font-capable X4 Pro, X4 Classic and Picco builds, compatible static TTF/OTF sources and complete style sets can use scalable sizes from 8 to 22 pt. Native support depends on the exact firmware capability; it does not approve every font or EPUB embedded face. Keep the file names prescribed by the package. The bitmap registry selects an available size rather than scaling a bitmap to an arbitrary size.

Safely eject the card, reopen the reader, and use the relevant resource manager. For fonts, the existing path is **Settings → System → Manage Fonts**; select a family in Reader settings and open a sample book. Use the on-device language or hyphenation manager to select/install a compatible pack, following any restart prompt. If a resource fails validation, retain the previous working selection or built-in fallback. Do not rename a content-addressed download arbitrarily; use its declared SD filename and destination.

**Current development evidence (13 December 2026):** 30 language packs and nine hyphenation packs were regenerated from the integrated source. The 42 newly downloaded bitmap candidates passed byte checks and offline structural checks of their v4 tables. They are not yet approved for installation: redistribution licenses, actual loader/render tests and device memory acceptance remain open. The generated language/hyphenation catalog is C3-only (X3/Original X4, 1.6.8-dev); do not infer compatibility on other devices or on 1.6.7. See [resource intake evidence](../../resources/catalogs/review/intake-evidence-2026-12-13.md). No public download is promised here.

### Quran and multilingual books

Use a properly encoded EPUB and a font with appropriate Arabic glyph coverage. Check joining, right-to-left order, harakat, verse numbers and symbols; do not rely on a display that omits or misplaces marks. Changing typeface or size may change layout. If a Quran page renders incorrectly, stop using that rendering for recitation and compare against a trusted edition; report the book, device, font, page and settings. The three existing Quran fixtures are mandatory release regression cases, not proof the current candidate has passed.

## 8. Look up words offline

Nooir's existing dictionary engine accepts StarDict data. Install a compatible dictionary per folder, for example:

```text
/dictionaries/example/example.idx
/dictionaries/example/example.dict.dz
/dictionaries/example/example.ifo
```

The hidden `/.dictionaries/` root is also accepted. The `.idx` must be uncompressed; `.dict` or `.dict.dz` is required, and `.ifo` is optional. Keep matching file stems and one dictionary per folder.

1. Open **Settings → Reader → Dictionary** (existing route; final label to verify).
2. Choose a preferred dictionary. If no usable files exist, this setting may be absent.
3. In an EPUB, open the Reader menu and select **Look Up**, or use the configured dictionary long-press shortcut where supported.
4. Highlight a word and confirm the lookup. Return to the reader after reading the definition.
5. Index preparation can take time on the first use. Existing **Prepare Dictionary Indexes** supports bounded preparation; `.qidx` sidecars are rebuildable without modifying original dictionary data.

The existing engine can fall back to another usable source, show matching sources, retain lookup history and use independent dictionary typography. Existing limits include unsupported `.idx.gz`, ignored `.syn` synonyms, unsupported 64-bit index offsets and raw HTML markup in definitions. See [dictionary guide](../dictionary.md).

**Pending:** Nooir catalogue packages will initially reuse compatible, legally redistributable CrossInk/CrossPoint collections only. Additional datasets are deferred. Do not install an unverified archive or assume every upstream dictionary works.

## 9. Keep your reading history

Use bookmarks for places to revisit, clippings/highlights for text passages, and available book actions to review or edit saved items. Reading Summary, Calendar and Statistics show progress, time, sessions, daily activity, streaks and achievements. The intended Journal adds an organized view of your reading history.

Back up reading data before using destructive reset functions. Clearing a per-book reading cache is different from clearing reading data or deleting the book. Read the exact confirmation dialog. **Pending:** final journal, annotation and reset behavior and screenshots; verify migration and preservation on the exact release.

## 10. Sleep screens, controls and connectivity

Existing sleep modes include Light, Dark, Blank, Custom, Cover, Quick Resume, Page Overlay, Cover + Overlay, reading statistics, calendar/summary, clippings and To-Do.

For a custom screen, copy a supported PNG/BMP to `/sleep.png` or `/sleep.bmp` (BMP wins if both exist); random images can go in `/.sleep/`. Transparent overlay artwork belongs in the documented overlay paths (`/.sleep/`, `/sleep/`, or supported fixed overlay filename). Choose the matching sleep mode. Keep images appropriate for e-ink and your panel. Resume Reader on Wake and Quick Resume are separate settings.

For an optional Bluetooth HID page turner, use the existing Bluetooth settings and compatible controller mapping. BLE remains beta, and the firmware may temporarily suspend it to protect reading memory. Test reconnect and normal page turning; use device buttons if the controller is unavailable. Frontlight, tilt, charging and touch gestures are board-dependent.

Use the reader-owned File Transfer screen to join a trusted network or create a hotspot. Open the address displayed on the reader on your phone or computer; upload files, manage books and use the available web tools. Do not expose the legacy unauthenticated local interface to the public internet. End the transfer session when finished.

KOReader-compatible progress sync supports explicit local/remote choices in existing workflows. Keep matching filenames or identical file content according to the configured identity method; review the direction before applying progress. CrossPoint Sync and Nearby transfer/position/stats features are pending consolidated acceptance. Avoid assuming synchronization includes every annotation or library file.

Nooir Tools and Nooir Hub are companion projects, not replacements for a working reader. Conversion and manual handoff remain separate from live device control; hosted direct device access and new remote resource installation are not enabled by the present security contract.

## 11. Plugin Hub and updates

The current intended Plugin Hub scope is local read-only metadata inspection, with unverified status; it is not permission to execute arbitrary packages or use network install/update/remove. Exact Settings route and final availability are pending acceptance.

Check the official release information for your exact board. Do not treat a generic firmware filename or a browser tool as proof of compatibility. Device-aware OTA, release notes and recovery require the final board-specific acceptance instructions.

## 12. Troubleshooting

| Symptom | Safe first check |
| --- | --- |
| Book not in Library | Check path, readable SD card, extension and search scope |
| Missing characters | Try a compatible font with required glyphs; report persistent shaping errors |
| Dictionary unavailable | Check one folder/stem, uncompressed index, valid definition file |
| Wrong text wrapping | Check font, spacing, embedded styles and hyphenation pack; allow reflow |
| Slow large comic/first chapter | Allow initial decode/index preparation; use smaller compatible source if necessary |
| BLE page turner disconnected | Check battery, supported mapping and reconnect behavior; use buttons meanwhile |
| Ghosting | Use the supported refresh setting; report persistent display artifacts |
| Transfer unavailable | Check same trusted network/hotspot and displayed reader address |
| Device will not boot after update | Stop further writes; use only the verified exact-board recovery procedure or seek maintainer help |

When reporting an issue, include model/revision, firmware version and source if known, reproduction steps, book format, input method, theme, resource/font settings, relevant logs and a sanitized screenshot. Never post private books, network credentials or personal reading data unnecessarily.

## 13. Credits and release verification

Folio Nooir builds on CrossPoint and reuses compatible upstream work, including CrossInk/FreeInk where applicable. Resource redistribution must preserve the actual licenses and attribution. The final user guide will link to the approved release, accepted screenshots and resource packages once available.

**Draft completion:** [Guide index and screenshot checklist](README.md). The PDF and website editions must be generated from the accepted English/Malay source, not an independent outdated copy.
