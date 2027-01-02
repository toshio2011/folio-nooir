# Folio Nooir 1.6.8 — User guide preparation

**Status: internal candidate documentation, reconciled 2 January 2027. Not final release documentation.**

- [English user guide](en.md)
- [Panduan Bahasa Melayu](ms.md)
- [Existing font documentation](../sd-card-fonts.md) and [dictionary documentation](../dictionary.md)
- [Current 541-image SDL2 gallery and candidate download](https://github.com/toshio2011/nooir-artifact-archive/blob/codex/nooir-1.6.8-native-fonts-20261225/folio-nooir/cross-device/checkpoints/2027-01-02-final-1.6.8-candidate-870186b4/README.md) (private review archive; open `gallery.html` from the candidate ZIP)
- [Historical source-gallery provenance](../development/screenshot-gallery/folio-nooir-1.6.8/README.md)
- [Authoritative integration and pre-flash acceptance plan](../integration/FOLIO_NOOIR_1.6.8_UNIFIED_INTEGRATION.md)
- [Consolidated 1.6.8 completion ledger](../integration/FOLIO_NOOIR_1.6.8_COMPLETION_LEDGER.md)
- [Consolidated physical acceptance checklist](../validation/FOLIO_NOOIR_1.6.8_PHYSICAL_ACCEPTANCE_CHECKLIST.md)
- [Completion matrix](../roadmaps/FOLIO_NOOIR_1.6.8_CROSSINK_ENHANCEMENT_CHECKLIST.md)

The current 47-image actual simulator collection is retained in private archive PR [#4](https://github.com/toshio2011/nooir-artifact-archive/pull/4). Older screenshots under `../development/screenshot-gallery/folio-nooir-1.6.8/` are historical references and must not be presented as final 1.6.8 captures.

These Markdown files are the reconciled bilingual candidate source for future GitHub, Nooir Website and downloadable PDF editions. Do not copy the internal candidate's installation, resource, Plugin Hub or relay status into public release pages as an available production service. Keep existing 1.6.7 documentation intact until its replacement is reviewed and versioned. C3/S3/Picco supply device evidence, Master coordinates acceptance, and Website publishes an accepted edition only after owner approval.

## Chapter readiness

All thirteen English/Malay chapters are reconciled to the candidate. Current 47-image screenshots are linked from the private gallery; older embedded images are explicitly historical references. This internal guide is not a public release manual and does not turn unprovisioned production routes into available user features.

| Chapter | Text draft | Final evidence needed |
| --- | --- | --- |
| 1. Getting started safely | EN/MS drafted | Approved device matrix, artifact/checksum, recovery and installation instructions |
| 2. Navigate your reader | EN/MS drafted | Exact default button mappings and supported gestures for each model |
| 3. Add and organize books | EN/MS drafted | Current Library, Recent, Finished, context menus |
| 4. Personalize your bookshelf | EN/MS reconciled | Seven theme values; backward-compatible Lite/legacy Carousel migration; five spine decorations and four finishes; all combinations not visually accepted |
| 5. Read books and manga | EN/MS reconciled | EPUB/TXT/XTC/XTCH/CBZ; `.md` is retained plain text; no Markdown syntax renderer |
| 6. Make reading comfortable | EN/MS reconciled | Shared reader settings, presets, status bars; physical layout acceptance remains open |
| 7. Fonts, languages and hyphenation | EN/MS reconciled | Native and bitmap paths documented; production catalogs and three-fixture Quran comparison remain gated |
| 8. Look up words offline | EN/MS reconciled | Existing StarDict lookup/history and local install documented; C3 WordNet candidate is not yet retrievable or license-verified; Malay package unavailable under current licensing |
| 9. Keep your reading history | EN/MS reconciled | Journal, statistics, calendar and annotations documented; complete annotation journey remains unaccepted |
| 10. Sleep, controls and connectivity | EN/MS reconciled | Existing sleep and device-specific capabilities documented; production relay and physical coexistence remain gated |
| 11. Plugin Hub and updates | EN/MS reconciled | Local verified lifecycle and sandboxed companion described; no production trust/catalog or OTA activation |
| 12. Troubleshooting | EN/MS drafted | Final known limitations and exact-board recovery links |
| 13. Credits and verification | EN/MS drafted | Final provenance, license inventory and approved release references |

## Screenshot intake checklist

Use accepted actual simulator/device screenshots, not generated mockups or inaccurate recreations. Reference older captures for planning only; replace them with applicable accepted images before final publication. Reuse validated captures rather than repeat CI just to make documentation. Store a source SHA, board/profile, simulator or hardware origin, relevant settings, fixture, capture date and hash for each accepted image. Use synthetic books and remove personal information; do not publish private books, credentials or private reading history. Guide images and visual acceptance evidence are distinct from actual hardware functionality.

| ID | Required visual coverage | Status |
| --- | --- | --- |
| G01 | Five model control diagrams, supported buttons/gestures, orientation | Board capabilities documented; physical controls/orientation acceptance pending |
| G02 | Library, Recent, Finished, search, book actions, featured details | Library/reader screenshots in gallery; remaining views and final publication review pending |
| G03 | Theme visual samples | 47-image gallery has selected light/dark theme states; not every theme/layout matrix |
| G04 | Spine decorations × finishes | Source and 35/35 planner geometry evidence exist; visual combination matrix pending |
| G05 | EPUB, TXT, XTC, XTCH, CBZ, direction, navigation and fit/zoom | Simulator/firmware regressions cover formats; gallery does not show every format/setting |
| G06 | Reader action menu, quick settings, full Settings, touch and button variants | Reader-drawer screenshots exist; full per-profile visual matrix is incomplete |
| G07 | Font choice, size range on capable hardware, bitmap size selection, presets, per-book settings, margins, spacing | Native Picco QEMU and selected screenshots exist; all-board visual/physical acceptance pending |
| G08 | Status-bar options, page numbers and refresh behavior | Existing source gallery shows status-bar settings; current candidate all-profile matrix pending |
| G09 | Language/hyphenation/font manager and offline resource workflows | Selected Resource Manager screens in the 47-image gallery; test data only, not production catalogs |
| G10 | Quran/mixed scripts: representative correct Arabic and diacritics vs 1.6.7 | Three original EPUB fixtures are retained; exact-candidate all-three comparison pending |
| G11 | Dictionary word selection, definition, source picker, history, index preparation | X3 lookup/definition captures exist; history and licensed production pack acceptance pending |
| G12 | Journal/statistics/calendar, achievements, bookmark/clipping/highlight lists | Classic journal/statistics/calendar captures exist; full annotation workflow capture pending |
| G13 | Sleep screen modes, custom/random/overlay, supported frontlight/tilt | Source/tests cover mode policy; profile screenshot and physical lifecycle coverage pending |
| G14 | BLE, local Web UI, File Transfer, Sync and Nearby | Classic Nearby/status and unprovisioned Sync captures; relay/mobile/physical transfer acceptance pending |
| G15 | Plugin Hub inventory/lifecycle/companion | Read-only empty-state captures exist; production inventory and companion execution acceptance pending |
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
