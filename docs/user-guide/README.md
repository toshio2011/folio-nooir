# Folio Nooir 1.6.8 — User guide preparation

**Status: internal development draft, 8 December 2026. Not final release documentation.**

- [English user guide](en.md)
- [Panduan Bahasa Melayu](ms.md)
- [Existing font documentation](../sd-card-fonts.md) and [dictionary documentation](../dictionary.md)
- [Current simulator gallery](../development/screenshot-gallery/folio-nooir-1.6.8/README.md)
- [Authoritative integration and pre-flash acceptance plan](../integration/FOLIO_NOOIR_1.6.8_UNIFIED_INTEGRATION.md)
- [Completion matrix](../roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md)

These Markdown files are the bilingual draft source for the future GitHub, Nooir Website and downloadable PDF guide. Do not copy draft installation claims into public release pages. Keep existing 1.6.7 documentation intact until its replacement is reviewed and versioned. Documentation coordination is independent of production coding: C3/S3/Picco supply verified feature/input evidence, Master coordinates acceptance, documentation maintainer prepares the guide, Website publishes the accepted edition only after approval.

## Guide layout and publication plan (8 December 2026)

The English and Bahasa Melayu drafts now have linked contents, matching chapter order, practical task walkthroughs and visible figure-slot IDs at the relevant chapters. Prepare text and layout first; replace the figure-slot notes with actual accepted captures later. Keep all sixteen capture categories below as the shared checklist across both languages.

| Deliverable | Layout / source | Readiness |
| --- | --- | --- |
| Main user manual (EN/MS) | 13 chapters, task walkthroughs, tables, matching figure slots | Text structure prepared; acceptance pending |
| Quick start (EN/MS) | Extract chapters 1–3 and relevant first-reading steps; one model-specific control/setup card per accepted board | Planned; exact-board instructions withheld |
| Bookshelf and customization guide | Chapter 4 plus illustrated theme/appearance/decoration/finish comparisons | Text prepared; screenshots pending |
| Reader and format guide | Chapters 5–6; per-format controls, font settings and status-bar walkthroughs | Text prepared; exact routes pending |
| Fonts, languages and dictionary guide | Chapters 7–8 and existing specialist docs; resource compatibility/download index | Text prepared; approved packages pending |
| Reading history and annotations | Chapter 9; stats, journal, calendar, clippings and bookmarks | Text prepared; accepted feature routes pending |
| Sleep, connectivity and sync | Chapter 10; individual how-to workflows | Text prepared; sync/connection evidence pending |
| Plugin Hub and firmware update | Chapter 11; accepted plugin operations and device-aware update only | Text prepared; trust/board gates pending |
| Troubleshooting and recovery | Chapter 12; symptom, safe action and verified support/recovery links | Text prepared; final device instructions pending |

Publish the same reviewed source as GitHub Markdown, a mobile-friendly Nooir Website guide and downloadable EN/MS PDFs. Use section anchors, readable screenshots and captions, consistent menu terminology, and board/format-specific callouts rather than duplicate full manuals per model. Do not present figure slots as completed captures. If a capability is absent or not accepted, retain an explicit limitation rather than inventing an illustration. No new build needed for documentation alone; harvest accepted existing evidence.

For each figure, record G-ID (sub-ID for multi-image sequences), chapter, intended action, board/profile, source SHA, capture origin/date, settings/fixture, checksum, reviewed image path, alt text in both languages and approval state. Use one approved image set across languages when the UI is identical; label actual UI language and collect translated variants when necessary. Insert images at matching chapter slots, remove placeholder notes after acceptance, check mobile and print legibility. Keep screenshot files with the accepted source manifest; no broken links or mockups substituted for firmware evidence.

## Chapter readiness

All thirteen chapters have initial English and Malay prose, not just placeholders. Existing workflows are sourced from the README and linked specialist documentation; new 1.6.8 behavior is explicitly provisional. Three historical simulator images (Library, EPUB and CBZ on Original X4) are embedded in both languages and labelled as development references. They are not independently visually inspected or final-approved as part of this draft.

| Chapter | Text draft | Final evidence needed |
| --- | --- | --- |
| 1. Getting started safely | EN/MS drafted | Approved device matrix, artifact/checksum, recovery and installation instructions |
| 2. Navigate your reader | EN/MS drafted | Exact default button mappings and supported gestures for each model |
| 3. Add and organize books | EN/MS drafted | Current Library, Recent, Finished, context menus |
| 4. Personalize your bookshelf | EN/MS drafted | All themes, Main/Lite, spine decorations and finishes, Light/Dark |
| 5. Read books and manga | EN/MS drafted | Five format reader screens, format-specific controls; retained Markdown behavior |
| 6. Make reading comfortable | EN/MS drafted | Action/quick settings/full settings, base font sizes, presets, status bars |
| 7. Fonts, languages and hyphenation | EN/MS drafted | Final packages/catalogue/endpoints, supported font and language lists, Quran results |
| 8. Look up words offline | EN/MS drafted | Source picker, history, indexing, actual available licensed packs |
| 9. Keep your reading history | EN/MS drafted | Journal, summary, calendar, achievements, annotations, reset semantics |
| 10. Sleep, controls and connectivity | EN/MS drafted | Sleep modes, device hardware controls, BLE, file transfer, sync/Nearby |
| 11. Plugin Hub and updates | EN/MS drafted | Accepted upstream-compatible Plugin Hub subset, exact route and approved per-device update instructions |
| 12. Troubleshooting | EN/MS drafted | Final known limitations and exact-board recovery links |
| 13. Credits and verification | EN/MS drafted | Final provenance, license inventory and approved release references |

## Screenshot intake checklist

Use accepted actual simulator/device screenshots, not generated mockups or inaccurate recreations. Reference older captures for planning only; replace them with applicable accepted images before final publication. Reuse validated captures rather than repeat CI just to make documentation. Store a source SHA, board/profile, simulator or hardware origin, relevant settings, fixture, capture date and hash for each accepted image. Use synthetic books and remove personal information; do not publish private books, credentials or private reading history. Guide images and visual acceptance evidence are distinct from actual hardware functionality.

| ID | Required visual coverage | Status |
| --- | --- | --- |
| G01 | Five model control diagrams, supported buttons/gestures, orientation | Pending board verification |
| G02 | Library, Recent, Finished, search, book actions, featured details | Historical Library image embedded; final pending |
| G03 | All six themes in supported Light/Dark states; Folio Nooir Main and all five Lite layouts | Existing partial gallery only |
| G04 | All accepted decoration × finish combinations, including Realistic and White/Shaded/full-spine Cover Art/Mixed if accepted from PR #31; coverless/cover-derived artwork, representative shelf sizes and Dark Mode | Pending accepted comparison |
| G05 | EPUB, TXT, XTC, XTCH, CBZ, direction, navigation and fit/zoom | Historical EPUB/CBZ images embedded; final pending |
| G06 | Reader action menu, quick settings, full Settings, touch and button variants | Pending corrected exact-source visuals |
| G07 | Font choice, size range on capable hardware, bitmap size selection, presets, per-book settings, margins, spacing | Pending integrated validation |
| G08 | Status-bar options, page numbers and refresh behavior | Pending final menu verification |
| G09 | Language and hyphenation manager, font manager, offline resource installation | Pending validated packages/screens |
| G10 | Quran/mixed scripts: representative correct Arabic and diacritics vs 1.6.7 | Pending mandatory regression; use permitted excerpts and fixtures |
| G11 | Dictionary word selection, definition, source picker, history, index preparation | Pending capture |
| G12 | Journal/statistics/calendar, achievements, bookmark/clipping/highlight lists | Pending capture |
| G13 | Sleep screen modes, custom/random/overlay, supported frontlight/tilt | Pending profile coverage |
| G14 | BLE pairing/mapping, local Web UI, File Transfer, Sync and Nearby | Pending accepted scope; sanitize connection data |
| G15 | Plugin Hub discovery and any accepted operations (current local read-only baseline; broader 1.6.8 upstream compatibility remains pending), update/What's New where accepted | Pending acceptance; no unsupported install claims |
| G16 | Device Info, approved backup/recovery instructions and common error dialogs | Pending pre-flash gate and board-specific review |

The detailed UI matrix remains C3's existing visual acceptance matrix; this guide checklist is for reader-facing documentation, not a competing engineering acceptance plan.

## Finalization checklist

- [ ] Verify feature inventory against final integrated source and 1.6.7 carryover.
- [ ] Replace provisional terminology with exact menu names and behavior; distinguish format- and board-dependent options.
- [ ] Confirm every hardware-specific procedure against the authoritative pre-flash safety gate. Do not release instructions for unaccepted models.
- [ ] Verify all resource packages, endpoints, checksums and licenses; initially reuse compatible redistributable upstream dictionary collections only.
- [ ] Select and visually review representative screenshots with exact source/provenance; update both guides together.
- [ ] Check that English and Malay instructions, warnings, screenshots and section numbering stay equivalent.
- [ ] Add approved release links, known limitations, credits, and support/recovery contacts; validate relative links and image paths.
- [ ] Produce a readable downloadable PDF for each language from the same reviewed text; visually inspect all pages.
- [ ] Publish the matching website guide after accepted firmware and publication approval; retain version-specific documentation for older users.

No new firmware work, remote install, flashing, release or public website deployment is authorized by this guide draft.
