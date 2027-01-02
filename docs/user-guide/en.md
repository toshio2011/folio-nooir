# Folio Nooir 1.6.8 — User Guide (English)

**Internal candidate guide · 2 January 2027 · Not a release announcement or flashing authorization.**

This copy is reconciled against the current 1.6.8 engineering candidate. Simulator and emulator results are labelled as such; they do not establish physical acceptance. Production resource catalogs, Plugin Hub trust, hosted Sync relay, OTA trust and board-specific installation remain gated. See the [completion ledger](../integration/FOLIO_NOOIR_1.6.8_COMPLETION_LEDGER.md) for evidence and owners. The current exact-source 541-image SDL2 gallery and screenshot-only ZIP are preserved in private archive PR [#4](https://github.com/toshio2011/nooir-artifact-archive/pull/4); open `gallery.html` from the internal candidate ZIP for local browsing. Captures are host simulator evidence, not proof of production or physical workflows.

Folio Nooir is a bookshelf-first e-reader firmware: organize your books, make the page comfortable to read, and keep reading even when offline. This manual describes retained 1.6.7 workflows and the intended 1.6.8 experience. A feature described here is not a promise that it has passed acceptance on every device. Sections marked **Pending** must be reconciled with the exact approved release before publication.

[Bahasa Melayu](ms.md) · [Guide index and completion checklist](README.md) · [Current public README](../../README.md)

## 1. Getting started safely

The 1.6.8 development targets are XTEINK X3, Original X4, X4 Classic, X4 Pro and BOOX Picco. A target is not the same as an approved firmware download. The official 1.6.7 release is for the original X4 only.

| Model | Intended input | 1.6.8 installation status |
| --- | --- | --- |
| XTEINK X3 | Physical buttons; byte-mode compatibility is retained | Build/simulator evidence exists; physical acceptance pending |
| XTEINK Original X4 | Physical buttons | Build, QEMU boot and simulator evidence exists; physical acceptance pending |
| XTEINK X4 Classic | Physical buttons; no tilt sensor | Firmware/SDL2 evidence exists; physical acceptance pending |
| XTEINK X4 Pro | Physical buttons and touch | Firmware/simulator evidence exists; physical acceptance pending |
| BOOX Picco | Physical buttons, touch, tilt and function switch | Firmware/QEMU/SDL2 evidence exists; physical acceptance pending |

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

Reader and menu actions are shared; available controls depend on the board. X3, Original X4 and Classic are button-only; Pro has touch; Picco has touch, tilt and its function-switch route. Classic does not support tilt. Exact control response, frontlight, release timing and recovery still require physical acceptance.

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
| ![Original X4 Library, current simulator candidate](https://github.com/toshio2011/nooir-artifact-archive/blob/codex/nooir-1.6.8-native-fonts-20261225/folio-nooir/cross-device/checkpoints/2026-12-27-final-simulator-gallery-a7291d10/screenshots/original-x4-library.png?raw=true) | ![Original X4 EPUB Reader, current simulator candidate](https://github.com/toshio2011/nooir-artifact-archive/blob/codex/nooir-1.6.8-native-fonts-20261225/folio-nooir/cross-device/checkpoints/2026-12-27-final-simulator-gallery-a7291d10/screenshots/original-x4-epub-reader---light.png?raw=true) |

*Current captures are from the exact candidate SDL2 run and are simulator evidence only. Browse the complete 47-image collection from private archive PR [#4](https://github.com/toshio2011/nooir-artifact-archive/pull/4); its provenance and hashes are recorded there.*

## 4. Personalize your bookshelf

The Settings menu now has seven distinct choices. The persisted IDs and current labels are Classic (0), Lyra (1), Lyra Extended (2), RoundedRaff (3), Folio Nooir (4), Folio Nooir Lite (5), and Carousel (6). Folio Nooir and Folio Lite keep separate Recent/Finished layout preferences; standalone Carousel keeps its own 3-cover/5-cover selector. The legacy Carousel and Lite alias is migrated on upgrade: an old ID-5 settings file with `carouselLayout` and neither Lite-specific layout key becomes Carousel ID 6; a Lite file with either Lite-specific key stays ID 5. The saved layout values remain intact after migration and restart.

The following are actual screenshots from the X4 SDL2 host simulator at source `21db3d00970dadb0ff9e4969f16a42f13570932d`. They show the same synthetic recent-book fixture under each theme. They are simulator references, not physical e-paper acceptance.

| Persisted ID | Theme | Simulator screenshot |
| ---: | --- | --- |
| 0 | Classic | ![Classic theme](../development/screenshot-gallery/folio-nooir-1.6.8/themes/classic.png) |
| 1 | Lyra | ![Lyra theme](../development/screenshot-gallery/folio-nooir-1.6.8/themes/lyra.png) |
| 2 | Lyra Extended | ![Lyra Extended theme](../development/screenshot-gallery/folio-nooir-1.6.8/themes/lyra-extended.png) |
| 3 | RoundedRaff | ![RoundedRaff theme](../development/screenshot-gallery/folio-nooir-1.6.8/themes/roundedraff.png) |
| 4 | Folio Nooir | ![Folio Nooir theme](../development/screenshot-gallery/folio-nooir-1.6.8/themes/folio-nooir.png) |
| 5 | Folio Nooir Lite | ![Folio Nooir Lite theme](../development/screenshot-gallery/folio-nooir-1.6.8/themes/folio-lite.png) |
| 6 | Carousel | ![Carousel theme](../development/screenshot-gallery/folio-nooir-1.6.8/themes/carousel.png) |

Five spine decoration styles and four finish styles are implemented in the candidate. The existing planner suite passed 35/35 geometry checks. The current screenshot collection shows selected theme states, not every decoration/finish combination; visual e-paper quality and physical refresh behavior remain unaccepted.

## 5. Read books and manga

| Format | What it is | Typical reading controls |
| --- | --- | --- |
| EPUB | Reflowable books | Font, spacing, contents, bookmarks, footnotes |
| TXT | Plain text | Font, spacing, navigation |
| XTC | Pre-rendered 1-bit image pages | Fit, page/percent navigation, direction |
| XTCH | Pre-rendered 2-bit grayscale pages | Fit, page/percent navigation, direction |
| CBZ | Comic/manga image archive | Fit width/page, landscape, zoom/pan, LTR/RTL |

Controls vary by format. Text styling does not change text already baked into an image page. CBZ is an existing reader; large images may be slower to decode. Start with Fit Width for ordinary manga and choose RTL for right-to-left titles when appropriate. Use compatible conversion tools for unsupported files. Direct PDF and FB2 reading are not currently implemented; conversion is separate from device reading. `.md` remains accepted and opens through the plain-text reader; Markdown syntax is not rendered.

![Original X4 CBZ reader, earlier simulator](../development/screenshot-gallery/folio-nooir-1.6.8/X4/reader_CBZ_page1.png)

*Development reference: source 89c76b5, synthetic CBZ. Final capture pending.*

## 6. Make reading comfortable

From Reader settings, choose the available font family, size, margins, line/word/character spacing, alignment, text darkness, hyphenation, embedded styles and Dark Mode as appropriate to the format. Use global defaults for most books, per-book settings when a particular book needs different typography, and named presets where supported. Changing typography may rebuild pagination; this is normal.

Status-bar layout and top/bottom visibility controls are implemented, including the shared slot assignment and persistence model. Host regression and selected simulator captures exist; every device/layout combination and physical panel appearance are not accepted. Reader settings do not overwrite the book's original file.

Reader presets and per-book preferences are implemented. The native scalable 8–22 pt path is supported by S3/Picco adapters; C3 remains on compatible bitmap sizes. Picco firmware-QEMU exercised all four native styles at 8, 14 and 22 pt and cold-restored a selected family/size. That does not replace Pro/Classic physical rendering acceptance. Legacy C3 12/14/16/18 pt preferences remain subject to the existing settings migration checks.

## 7. Fonts, languages and hyphenation

Use a compatible SD font family with glyphs for the scripts you read. The existing bitmap workflow uses `.cpfont` files under `/.fonts/<family>/` (preferred) or `/fonts/<family>/`. Both roots are supported; the hidden root wins if names collide. Keep matching style files together. Reader and UI font sizes are separate; CJK UI fallback requires suitable size-matched glyphs. See [SD card fonts and custom conversion](../sd-card-fonts.md).

Native font families use the existing local SD staging and renderer; supported profiles expose the shared family chooser and per-book preference path. Bitmap fonts remain available through `.cpfont` packages. The signed remote resource path is gated because no production stable catalog is published. Picco QEMU verified installed Lexend Deca, Bitter and Noto Serif at 8/14/22 pt with all four styles and offline fallback; Pro/Classic firmware and simulator evidence does not replace physical acceptance. C3 remains on compatible bitmap rendering. Do not assume arbitrary, variable or collection fonts are supported.

Language packs translate the interface; hyphenation packs control word breaking in supported text reading. They do not translate books or replace a missing character font. The development C3 resource contract keeps English built in; compatible external YAML language packs use `/.crossink/languages/<code>.yaml` and CPHY hyphenation packs use `/.crossink/hyphenation/hyph-<code>.cphyph`. Follow the accepted package instructions and device compatibility fields before installing. Missing or invalid translations fall back to English; absent optional patterns use the supported generic fallback.

The existing manager and verified installer cover language, hyphenation, bitmap-font, dictionary and native-font categories, with board capability gates. Local SD workflows remain available. The production branch currently states that no stable catalog is published; the native-font candidate is unsigned, and no approved redistributable StarDict package is in the inventory. Remote installation remains disabled until owner-approved catalog trust and provisioning. Do not treat test packages or screenshots as production downloads. See the [resource enrollment procedure](../integration/PRODUCTION_RESOURCE_ENROLLMENT.md) and [completion ledger](../integration/FOLIO_NOOIR_1.6.8_COMPLETION_LEDGER.md).

### Quran and multilingual books

Use a properly encoded EPUB and a font with appropriate Arabic glyph coverage. Check joining, right-to-left order, harakat, verse numbers and symbols; do not rely on a display that omits or misplaces marks. Changing typeface or size may change layout. If a Quran page renders incorrectly, stop using that rendering for recitation and compare against a trusted edition; report the book, device, font, page and settings. On simulator source `21db3d00970dadb0ff9e4969f16a42f13570932d`, all three original EPUB fixtures completed ten page turns and previous-page restoration. The Holy Quran's 118 changed pixels were only the provisional footer estimate (`0/46` versus `0/51`); the page body, glyph positions, RTL shaping, harakat and verse symbols were unchanged. The other two fixtures restored with zero changed pixels. This is host SDL2 evidence, not firmware-QEMU or physical-panel acceptance; see the [ledger](../integration/FOLIO_NOOIR_1.6.8_COMPLETION_LEDGER.md) for fixture hashes and record.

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

The existing engine can fall back to another usable source, show matching sources, retain lookup history and use independent dictionary typography. Local StarDict installation is available; the public catalog does not yet contain an approved downloadable dictionary. Existing limits include unsupported `.idx.gz`, ignored `.syn` synonyms, unsupported 64-bit index offsets and raw HTML markup in definitions. See the [dictionary guide](../dictionary.md).

No production dictionary pack is currently approved. C3 has reported a WordNet 3.0 candidate digest (`535bb880828861fbcf929892dfd0a448a2fd8d72c71b1851b9dcf5684eac49f9`), but its bytes, source and license notice are not yet in the review checkout, so it is not an installable or downloadable resource. Any future pack must reuse a compatible, legally redistributable CrossInk/CrossPoint collection with its license, attribution, provenance and StarDict files verified. Do not install an unverified archive or assume every upstream dictionary works. Malay dictionary availability remains a licensing limitation.

## 9. Keep your reading history

Use bookmarks for places to revisit, clippings/highlights for text passages, and available book actions to review or edit saved items. Reading Summary, Calendar and Statistics show progress, time, sessions, daily activity, streaks and achievements. The intended Journal adds an organized view of your reading history.

Journal, calendar, statistics, annotations and reading records are implemented in the candidate. The 47-image gallery includes Classic journal/statistics/calendar screens but does not show the complete annotation edit/reopen/restart journey. Back up reading data before destructive resets. Full migration preservation and physical use remain acceptance gates.

## 10. Sleep screens, controls and connectivity

Existing sleep modes include Light, Dark, Blank, Custom, Cover, Quick Resume, Page Overlay, Cover + Overlay, reading statistics, calendar/summary, clippings and To-Do.

For a custom screen, copy a supported PNG/BMP to `/sleep.png` or `/sleep.bmp` (BMP wins if both exist); random images can go in `/.sleep/`. Transparent overlay artwork belongs in the documented overlay paths (`/.sleep/`, `/sleep/`, or supported fixed overlay filename). Choose the matching sleep mode. Keep images appropriate for e-ink and your panel. Resume Reader on Wake and Quick Resume are separate settings.

For an optional Bluetooth HID page turner, use the existing Bluetooth settings and compatible controller mapping. BLE remains beta, and the firmware may temporarily suspend it to protect reading memory. Test reconnect and normal page turning; use device buttons if the controller is unavailable. Frontlight, tilt, charging and touch gestures are board-dependent.

Use the reader-owned File Transfer screen to join a trusted network or create a hotspot. Open the address displayed on the reader on your phone or computer; upload files, manage books and use the available web tools. Do not expose the legacy unauthenticated local interface to the public internet. End the transfer session when finished.

Existing local sync/manual handoff and Nearby code remain available. The Website relay is still a development fixture, not a production service. Do not assume that phone-browser compatibility, two-reader radio transfer, relay revocation or every annotation/library file has passed acceptance. Keep manual handoff available until an owner-provisioned relay is approved.

Nooir Tools and Nooir Hub are companion projects, not replacements for a working reader. Conversion and manual handoff remain separate from live device control; hosted direct device access and new remote resource installation are not enabled by the present security contract.

## 11. Plugin Hub and updates

Plugin Hub has a local signed-inventory and transactional lifecycle implementation. A verified companion script can run its bounded render callback in a sandbox; it is not arbitrary device access or native firmware execution. No production trust anchor or production inventory is provisioned, so online catalog actions remain unavailable. The gallery's read-only screen is not proof of a production companion workflow.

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

The final PDF and Website editions must be generated from these reconciled English/Malay sources after source/archive review, production provisioning decisions and physical acceptance. Do not publish this internal candidate guide as a release manual.
