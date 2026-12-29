# Folio Nooir 1.6.8 simulator gallery

## Seven distinct themes — current source capture

The seven images in [`themes/`](themes/) were captured from the native `simulator_x4` SDL2 application built from theme implementation commit `21db3d00970dadb0ff9e4969f16a42f13570932d`. The same seeded synthetic EPUB/recent-book record was used for each persisted theme ID. IDs 4–6 enter the Folio bookshelf path; 0–3 show their Classic/Lyra/Rounded home presentation. See the English and Malay guides for the labels and ID-5 upgrade discriminator. These captures are host simulator evidence, not e-paper or physical-device acceptance. Each screenshot is 480×800; `themes/manifest.json` records the individual SHA-256 hashes.

| ID | Theme | Screenshot |
| ---: | --- | --- |
| 0 | Classic | ![Classic](themes/classic.png) |
| 1 | Lyra | ![Lyra](themes/lyra.png) |
| 2 | Lyra Extended | ![Lyra Extended](themes/lyra-extended.png) |
| 3 | RoundedRaff | ![RoundedRaff](themes/roundedraff.png) |
| 4 | Folio Nooir | ![Folio Nooir](themes/folio-nooir.png) |
| 5 | Folio Nooir Lite | ![Folio Nooir Lite](themes/folio-lite.png) |
| 6 | Carousel | ![Carousel](themes/carousel.png) |

These are unaltered screenshots from the native SDL2 application simulator at source revision [`89c76b514d16ab9289eab1d88bb0bf3e8bdc21ba`](https://github.com/toshio2011/folio-nooir/commit/89c76b514d16ab9289eab1d88bb0bf3e8bdc21ba). They were captured by successful GitHub Actions run [47499778842](https://github.com/toshio2011/folio-nooir/actions/runs/47499778842), artifact [15924641992](https://github.com/toshio2011/folio-nooir/actions/runs/47499778842#artifacts), on 2026-12-05.

The simulator used the native SDL2 host HAL (not ESP32 firmware emulation), PlatformIO Core 6.1.19, the CrossPoint simulator dependency at `2b5806df5fbf07389c182540faa7efcf0b2c5b44`, and the C3 FreeInk SDK at `958720659ea289ae325e83db20049d0ea844800d`. Synthetic EPUB, TXT, CBZ, XTC and XTCH files were generated into disposable virtual SD cards. Only screenshot PNGs are stored here; run logs, OCR output and virtual SD data were excluded.

## X3 and Original X4 previews

| View | X3 | Original X4 |
| --- | --- | --- |
| Home with synthetic recent book | ![X3 Home](X3/home_bookish_shelf.png) | ![X4 Home](X4/home_bookish_shelf.png) |
| Library | ![X3 Library](X3/library.png) | ![X4 Library](X4/library.png) |
| EPUB Reader | ![X3 EPUB Reader](X3/reader_EPUB_page1.png) | ![X4 EPUB Reader](X4/reader_EPUB_page1.png) |
| Manga / CBZ Reader | ![X3 CBZ Reader](X3/reader_CBZ_page1.png) | ![X4 CBZ Reader](X4/reader_CBZ_page1.png) |
| Reader menu | ![X3 Reader menu](X3/reader_EPUB_drawer_open.png) | ![X4 Reader menu](X4/reader_EPUB_drawer_open.png) |
| Typography: font size | ![X3 font size](X3/reader_EPUB_font_size_changed.png) | ![X4 font size](X4/reader_EPUB_font_size_changed.png) |
| Dark Mode | ![X3 Dark Mode](X3/reader_EPUB_dark_mode_on.png) | ![X4 Dark Mode](X4/reader_EPUB_dark_mode_on.png) |
| Status bar controls | ![X3 status bars](X3/reader_EPUB_top_status_on.png) | ![X4 status bars](X4/reader_EPUB_bottom_status_off.png) |
| Reader settings | ![X3 Reader settings](X3/settings_reader_section.png) | ![X4 Reader settings](X4/settings_reader_section.png) |

All 116 captured screens are in [X3](X3/) and [X4](X4/). The capture reports recorded 59 X3 screenshots with 71 assertions and 57 X4 screenshots with 68 assertions. The X3 capture also includes simulated tilt page turns. Image names identify each capture stage; [manifest.json](manifest.json) records each image's dimensions and SHA-256.

## Coverage not present in this capture

| Requested view or profile | Current evidence |
| --- | --- |
| Folio Lite and its five shelf layouts | The theme and layouts exist in the source. This SDL2 smoke run uses the Bookish shelf and did not exercise Folio Lite layouts. |
| Book details, Reading Journal, statistics and calendar | The application has Reading Stats and journal code, but this simulator run did not seed or navigate those screens. No screenshot is claimed. |
| Sync and Nearby interfaces | Nearby transfer and stats sync activities exist, but were not opened by this capture. No network operation was attempted. |
| Plugin Hub | No Plugin Hub screen is present in this source revision. |
| X4 Pro, X4 Classic and BOOX Picco visuals | This shared revision's SDL2 workflow builds only `simulator_x3` and `simulator_x4`; it has no S3 SDL2 capture targets for these profiles. The screenshots here therefore represent X3 and Original X4 only. Separate workstream screenshots are not mixed into this same-source gallery. |
| Device-specific controls | X3 tilt is captured. Pro, Classic and Picco controls require profile-specific simulator captures; no physical-device behavior is represented here. |

This gallery documents the current implementation without changing the UI.


## New shared UI acceptance intake — 2026-12-05

This gallery remains an actual native SDL2 capture set for X3 and Original X4 at the source/toolchain revisions recorded above. It is not a touch-device gallery or physical-device evidence. The existing captures were used to identify the Reader drawer clipping/background regression; corrected captures remain pending C3's shared fix.

| Gate | Current gallery evidence | Pending capture/validation |
| --- | --- | --- |
| Reader drawer regression | Existing X3/X4 drawer captures show clipped/overlapping geometry and the Dark Mode white region at the reviewed baseline. | C3 pixel/OCR assertions and corrected actual simulator captures across supported orientations, font scales, themes, selection and scroll. |
| Bookish grayscale | Existing Bookish screenshots predate the requested per-spine multi-shade treatment. | Actual simulator scenes with 1, 5, 10 and 20 synthetic books, stable per-book palette, title contrast, Light/Dark and grayscale fallback. |
| X4 Pro and Picco touch UI | The current gallery workflow only captures `simulator_x3` and `simulator_x4`; there are no Pro/Picco touch captures here. | Actual touch-profile simulator screenshots and interaction tests with exact source/profile/simulator metadata. Do not infer physical acceptance. |
| Cross-screen visual acceptance | Existing screenshots are provenance-bearing references, not assertions for the new fixes. | Add pixel/OCR geometry, contrast, clipping, residue and touch-target/interaction assertions to the C3-owned simulator workflow. Keep incomplete screens explicit. |

C3 owns shared UI rendering and simulator implementation; master curates sanitized images and checks visual/performance compatibility; S3 and Picco owners validate their profiles. Required screenshots are added only after exact-source implementation and validation; no mockups are accepted as evidence.
