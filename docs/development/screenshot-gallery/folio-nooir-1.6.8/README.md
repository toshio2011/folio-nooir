# Folio Nooir 1.6.8 simulator gallery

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
