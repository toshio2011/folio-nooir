# Folio Nooir 1.6.8 — User Guide (English)

**Development draft · 8 December 2026 · Not a release announcement or flashing authorization.**

Folio Nooir is a bookshelf-first e-reader firmware: organize your books, make the page comfortable to read, and keep reading even when offline. This manual describes retained 1.6.7 workflows and the intended 1.6.8 experience. A feature described here is not a promise that it has passed acceptance on every device. Sections marked **Pending** must be reconciled with the exact approved release before publication.

[Bahasa Melayu](ms.md) · [Guide index and completion checklist](README.md) · [Current public README](../../README.md)

## Contents

- [1. Getting started safely](#1-getting-started-safely)
- [2. Navigate your reader](#2-navigate-your-reader)
- [3. Add and organize books](#3-add-and-organize-books)
- [4. Personalize your bookshelf](#4-personalize-your-bookshelf)
- [5. Read books and manga](#5-read-books-and-manga)
- [6. Make reading comfortable](#6-make-reading-comfortable)
- [7. Fonts, languages and hyphenation](#7-fonts-languages-and-hyphenation)
- [8. Look up words offline](#8-look-up-words-offline)
- [9. Keep your reading history](#9-keep-your-reading-history)
- [10. Sleep screens, controls and connectivity](#10-sleep-screens-controls-and-connectivity)
- [11. Plugin Hub and updates](#11-plugin-hub-and-updates)
- [12. Troubleshooting](#12-troubleshooting)
- [13. Credits and release verification](#13-credits-and-release-verification)

Use the chapter links to find a task. Screen names remain provisional until the final integrated build. The figure-slot notes are editorial placeholders for real screenshots, not examples of unavailable functionality.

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

> **Figure slot (pending):** G01, G16 — approved model/control diagrams, Device Info and model-specific setup/recovery reference

## 2. Navigate your reader

On button-driven devices, follow the visible navigation hints to select an item, confirm, return, move between pages or open actions. A short press and a long press may do different things. Button mappings and power actions can be configurable. On touch-capable profiles, tap an item and use supported gestures alongside the physical controls; don't assume every model has touch, tilt or a frontlight.

Use the Reader action menu for book actions, the quick-settings overlay for reading adjustments, and the full Settings screen for broader preferences.

**Pending:** per-device button diagram, default mappings, gesture/long-press table, touch lock, and final menu labels. Verify on each approved hardware profile.

> **Figure slot (pending):** G01 — physical button mappings, touch controls, lock and navigation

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

### Everyday book tasks

- Add a book: copy a supported file to the SD card, open Library and select the file.
- Resume: open Recent and choose the book. Use the existing book action if you need details instead of opening it.
- Organize: distinguish changing a book's status or removing a shelf entry from deleting its original file. Confirm the action before proceeding.
- For a large library: allow initial metadata/cover preparation to complete when convenient; do not repeatedly rebuild caches.

> **Figure slot (pending):** G02 — Library, Recent, Finished, search, selected-book details and long-press actions

## 4. Personalize your bookshelf

Choose among the existing themes: Classic, Lyra, Lyra 3-Cover, Rounded Raff, Folio Nooir and Carousel. Folio Nooir Main provides the familiar bookshelf experience; Folio Lite emphasizes lighter, faster shelf layouts. Recent and Finished can keep independent layout preferences. The 3/5-cover Carousel and one/two/three-row Spine layouts depend on the chosen theme.

Spine decorations, finishes, cover-based artwork and Light/Dark behavior are being reconciled for 1.6.8. **Pending:** final appearance, decoration and finish controls, exact labels, layout comparison and accepted screenshots of all six themes and Lite. The Realistic decoration, White/Shaded/Cover Art/Mixed finishes and full-spine artwork are under development in [PR #31](https://github.com/toshio2011/folio-nooir/pull/31); verify the accepted legacy options and actual resulting counts rather than freezing a draft count. Do not infer the final appearance from historical screenshots.

### Choosing a look

Start with the theme, then choose the Recent/Finished layout and available spine or cover options. Appearance controls the book arrangement; decoration controls the spine design; finish controls its surface. The final controls and combinations must match the accepted build. Use Folio Lite when you prefer a lighter shelf. Keep the default if customization is not needed.

> **Figure slot (pending):** G03, G04 — all theme previews, Main/Lite layouts, appearance, decoration and finish comparisons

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

> **Figure slot (pending):** G05 — EPUB, TXT, XTC, XTCH and CBZ; format-specific navigation, fit/zoom and reading direction

## 6. Make reading comfortable

From Reader settings, choose the available font family, size, margins, line/word/character spacing, alignment, text darkness, hyphenation, embedded styles and Dark Mode as appropriate to the format. Use global defaults for most books, per-book settings when a particular book needs different typography, and named presets where supported. Changing typography may rebuild pagination; this is normal.

Status bars can show supported reading and device information; top/bottom visibility and layout options are under development for 1.6.8. Reader settings should not overwrite the book's original file.

**Pending:** exact overlay geometry, settings locations, all status-bar fields, preview behavior and final per-format controls. The intended scalable range is 8–22 pt in 1 pt steps on capable profiles; C3 uses the sizes actually supplied by compatible bitmap families. Existing 12/14/16/18 pt settings should migrate without unwanted size changes. Do not advertise the new range as available until integration is verified.

### Choosing a reading setting

Adjust the current book from the Reader settings, choose the relevant setting and check the actual page. Use the full Settings screen for a global preference. Where supported, save a named preset for reuse, and distinguish a per-book override from the global default. Raster formats use image-specific controls rather than changing embedded text. Record the exact accepted apply/save/reset routes during screenshot intake.

> **Figure slot (pending):** G06–G08 — Reader action menu, settings drawer, full Settings, typography, presets and status bars

## 7. Fonts, languages and hyphenation

Use a compatible SD font family with glyphs for the scripts you read. The existing bitmap workflow uses `.cpfont` files under `/.fonts/<family>/` (preferred) or `/fonts/<family>/`. Both roots are supported; the hidden root wins if names collide. Keep matching style files together. Reader and UI font sizes are separate; CJK UI fallback requires suitable size-matched glyphs. See [SD card fonts and custom conversion](../sd-card-fonts.md).

Existing installation methods include Manage Fonts, the reader-owned web Fonts page, and manual SD copy. **Pending:** validate the actual 1.6.8 font download endpoints and per-device availability, supported static TTF/OTF families and publisher-font chooser. Do not assume variable fonts, collections, arbitrary font files or bitmap scaling are supported.

Language packs translate the interface; hyphenation packs control word breaking in supported text reading. They do not translate books or replace a missing character font. The development C3 resource contract keeps English built in; compatible external YAML language packs use `/.crossink/languages/<code>.yaml` and CPHY hyphenation packs use `/.crossink/hyphenation/hyph-<code>.cphyph`. Follow the accepted package instructions and device compatibility fields before installing. Missing or invalid translations fall back to English; absent optional patterns use the supported generic fallback.

The intended resource collection is hosted through the existing Folio Nooir repository, with compatible font, language, hyphenation and dictionary downloads plus optional offline bundles. Resources remain independent of firmware updates where compatible. **Pending:** final versioned catalogue, licenses, checksums, download links, package availability and all-board acceptance. The current 30-language/nine-hyphenation C3 development candidate is unsigned and not a public catalogue. New remote installation is disabled pending trust and transport requirements. See [resource contract](../integration/FOLIO_NOOIR_RESOURCE_PACK_CONTRACT_2026-12-04.md).

### Quran and multilingual books

Use a properly encoded EPUB and a font with appropriate Arabic glyph coverage. Check joining, right-to-left order, harakat, verse numbers and symbols; do not rely on a display that omits or misplaces marks. Changing typeface or size may change layout. If a Quran page renders incorrectly, stop using that rendering for recitation and compare against a trusted edition; report the book, device, font, page and settings. The three existing Quran fixtures are mandatory release regression cases, not proof the current candidate has passed.

> **Figure slot (pending):** G09, G10 — font/language/hyphenation managers, SD installation and accepted multilingual/Quran rendering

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

> **Figure slot (pending):** G11 — dictionary setup, word selection, definition, alternate source and lookup history

## 9. Keep your reading history

Use bookmarks for places to revisit, clippings/highlights for text passages, and available book actions to review or edit saved items. Reading Summary, Calendar and Statistics show progress, time, sessions, daily activity, streaks and achievements. The intended Journal adds an organized view of your reading history.

Back up reading data before using destructive reset functions. Clearing a per-book reading cache is different from clearing reading data or deleting the book. Read the exact confirmation dialog. **Pending:** final journal, annotation and reset behavior and screenshots; verify migration and preservation on the exact release.

### Finding your reading information

Open the relevant bookmark or clipping action for a specific book. Use the summary, calendar or statistics views for overall activity, and Journal for the organized history when accepted. Check whether a reset changes reading progress, cached data or actual saved notes before confirming. Book annotations and sync are distinct: locally stored notes are not necessarily synchronized.

> **Figure slot (pending):** G12 — summary, calendar, statistics, journal, bookmarks, clippings, annotations and book actions

## 10. Sleep screens, controls and connectivity

Existing sleep modes include Light, Dark, Blank, Custom, Cover, Quick Resume, Page Overlay, Cover + Overlay, reading statistics, calendar/summary, clippings and To-Do.

For a custom screen, copy a supported PNG/BMP to `/sleep.png` or `/sleep.bmp` (BMP wins if both exist); random images can go in `/.sleep/`. Transparent overlay artwork belongs in the documented overlay paths (`/.sleep/`, `/sleep/`, or supported fixed overlay filename). Choose the matching sleep mode. Keep images appropriate for e-ink and your panel. Resume Reader on Wake and Quick Resume are separate settings.

For an optional Bluetooth HID page turner, use the existing Bluetooth settings and compatible controller mapping. BLE remains beta, and the firmware may temporarily suspend it to protect reading memory. Test reconnect and normal page turning; use device buttons if the controller is unavailable. Frontlight, tilt, charging and touch gestures are board-dependent.

Use the reader-owned File Transfer screen to join a trusted network or create a hotspot. Open the address displayed on the reader on your phone or computer; upload files, manage books and use the available web tools. Do not expose the legacy unauthenticated local interface to the public internet. End the transfer session when finished.

KOReader-compatible progress sync supports explicit local/remote choices in existing workflows. Keep matching filenames or identical file content according to the configured identity method; review the direction before applying progress. CrossPoint Sync and Nearby transfer/position/stats features are pending consolidated acceptance. Avoid assuming synchronization includes every annotation or library file.

Nooir Tools and Nooir Hub are companion projects, not replacements for a working reader. Conversion and manual handoff remain separate from live device control; hosted direct device access and new remote resource installation are not enabled by the present security contract.

### Task walkthroughs to illustrate

- Custom sleep image: prepare a supported local image, copy it to a documented location, select the matching sleep mode, and test sleep/wake.
- BLE page turner: connect through the Bluetooth settings, select the supported mapping and check page turns before relying on the remote. Reconnect behavior is device-dependent and beta.
- File Transfer: start the reader-owned session, join the same trusted network, open the displayed address, transfer a supported file, then end the session.
- Progress sync: verify matching book identity, inspect the local/remote choice and apply only the intended direction. CrossPoint/Nearby steps, stats and other sync actions must be filled from the final accepted flow, not copied verbatim from upstream.

> **Figure slot (pending):** G13, G14 — sleep styles, device controls, BLE, transfer, Web UI, sync and Nearby

## 11. Plugin Hub and updates

The current development baseline is local read-only plugin metadata inspection, with unverified status. The broader 1.6.8 compatibility plan includes upstream SD plugins, catalog/discovery and install/update/removal subject to trust, isolation, compatibility and recovery gates. These operations are not yet authorized or described as available. Document only the accepted feature subset and exact route after verification. See the [1.6.8 enhancement checklist](../roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md).

Check the official release information for your exact board. Do not treat a generic firmware filename or a browser tool as proof of compatibility. Device-aware OTA, release notes and recovery require the final board-specific acceptance instructions.

> **Figure slot (pending):** G15, G16 — accepted Plugin Hub and update/recovery routes only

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

> **Figure slot (pending):** G16 — representative safe error/recovery screens

## 13. Credits and release verification

Folio Nooir builds on CrossPoint and reuses compatible upstream work, including CrossInk/FreeInk where applicable. Resource redistribution must preserve the actual licenses and attribution. The final user guide will link to the approved release, accepted screenshots and resource packages once available.

### Nooir ecosystem and community

Folio Nooir works independently. [MihonNooir (Nooir Hub companion project)](https://github.com/toshio2011/mihon-nooir) is an optional project for preparing and converting reading material, including manga, into compatible formats. See its own release page for available Android/Windows versions and supported features. [Nooir Website & Tools](https://github.com/toshio2011/nooir-website) is the companion web project; consult its documentation for currently supported workflows. Neither companion is required to read books on Folio Nooir.

Follow MsNooyool for reading experiences, tutorials and project updates on [TikTok (@nuyul91)](https://www.tiktok.com/@nuyul91) and [Threads (@nurul.fatihah91)](https://www.threads.com/@nurul.fatihah91). For firmware downloads, bug reports and verified compatibility information, use the official [Folio Nooir repository](https://github.com/toshio2011/folio-nooir) and [releases](https://github.com/toshio2011/folio-nooir/releases), not an unofficial download from a social post.

**Draft completion:** [Guide index and screenshot checklist](README.md). The PDF and website editions must be generated from the accepted English/Malay source, not an independent outdated copy.

> **Figure slot (pending):** No screenshot required; verify release links, licenses and credits.
