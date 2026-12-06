# Folio Nooir 1.6.8 visual acceptance matrix

## Reviewed reference capture

The complete checked-in gallery was visually reviewed: 116 original SDL2 screenshots across X3 (59) and Original X4 (57). They come from source `89c76b514d16ab9289eab1d88bb0bf3e8bdc21ba`, workflow run `47499778842`, artifact `15924641992`; see [README](README.md) and [manifest](manifest.json). I also inspected all 205 PNGs in exact simulator run `47591154869`, source `91b5adb1dde9b4745c0116a82970b477feac882f`, artifact `15962988482` (SHA-256 `16a140fc6df76c5c8683cf9b99deff1c638f396bb686c94929991ed903697a28`). That artifact adds X4 Pro and Picco touch profiles, Reader menu/drawer screens, and 1/5/10/20 Bookish shelf captures in Light and Dark Mode. Both captures are prior-source references, not current PR #13 acceptance evidence.

CrossInk reference: `EpubReaderDrawerActivity.cpp` at `d53849e1` uses a partial reader sheet (about 50% in portrait, adaptive in landscape) while leaving the reading page visible above it. Metalio-E-INK4 reference: `book_reader_overlay.cc` and `book_settings_sheet.cc` preserve the reader underneath settings overlays, repaint the sheet independently, and restore/re-layout the page only when needed. No code or assets were copied from either reference.

## Findings from all existing screenshots

- Home, Bookish shelf, Library, five reader formats, page navigation, Reader settings, Dark Mode EPUB, and status-bar toggles are present for X3 and Original X4; run `47591154869` also has X4 Pro/Picco touch menus and reader pages.
- The 1/5/10/20 Bookish captures compare only the Bookish decoration in Light and Dark Mode. No Balanced/Subtle/Expressive comparison, three-finish matrix, actual cover-art sample, or Lite layout is present.
- Touch screenshots show a partial-screen Reader Options sheet with the reading page visible above it. The separate action menu in the same run replaces the reading page with a full-screen list, which is not the intended overlay. Button-only X3/Original X4 drawer captures also cover the full display; the clipped bottom drawer from source `89c76b5` is present in the checked-in gallery. PR #13 source `8474e46` used full-screen button geometry for Reader Options; both surfaces now require page-preserving partial overlays.
- The touch Dark Mode drawer is readable in the reviewed capture, but Dark Mode Bookish screenshots are visibly defective: the featured-book panel is blank white, backgrounds are inconsistent, spine contrasts are harsh, and bottom navigation controls render as an unreadable/blank white strip. Dark spine labels and statistics need an exact-source recheck after correction.
- Settings screenshots show the top-level Settings page, Reader tab, and Text Settings preview. They do not cover every setting group, dialog, or all six themes.
- No reviewed capture covers all six themes, Folio Nooir Lite, all Main/Lite shelf layouts, or feature screens for journal/calendar, statistics, annotations, Sync/Nearby, Plugin Hub, OTA, and resource management.
- Reading statistics, journal/calendar, annotations, Sync/Nearby, Plugin Hub, OTA, and resource-management screens are absent.

## Acceptance matrix

Status terms: **Reference reviewed** means the existing screenshot was inspected; **Pending** means current exact-source visuals are still required; **Blocked** means the needed feature/profile is absent from this capture. None of the rows below is accepted solely because a workflow passes.

| Screen family / profile | Expected appearance | Observed in reviewed capture | Acceptance status |
| --- | --- | --- | --- |
| Home and Bookish shelf — X3 / Original X4, Main | Stable spine identity, readable titles and featured-book details in theme-aware Light/Dark Mode | Light and dark 1/5/10/20 Bookish-only captures; Dark Mode featured panel and navigation strip are defective | Regression confirmed; pending correction and exact-source recheck |
| Bookish variants — Main / Lite | All four decorations × Classic/Shaded/Illustrated × All Spines/Spines and Covers/Covers Only, deterministic identities, real cover artwork with graceful no-cover fallback | Only Bookish decoration; finishes/appearance modes and cover artwork are absent | Pending exact-source screenshots |
| Library and selection | Clear selected state, readable details and navigation at supported list layouts | Library, format-selection and previous/next screenshots for X3/X4 | Reference reviewed; themes, Lite, touch and large-list states pending |
| Reader action menu | Distinct bottom overlay around 50% portrait / adaptive landscape; underlying page stays visible; actions remain scrollable and selectable by touch/buttons | Run `47591154869` shows the action menu as a full-screen list and hides the page | Regression confirmed; partial overlay correction and exact-source four-profile captures pending |
| Reader quick-settings drawer — button profiles | Bottom overlay around 50% portrait / adaptive landscape; page remains visible above; categorized controls, values, scroll and button hints | Current PR13 button geometry is full-screen; source `8474e46` screenshots obscure the page | Regression confirmed; shared geometry correction and exact-source capture pending |
| Reader quick-settings drawer — touch profiles | Partial sheet with category tabs, adequate touch targets, direct page visibility, swipe and outside-close behavior | X4 Pro/Picco touch menus/drawers captured in run `47591154869` | Reference reviewed; current exact-source screenshots and geometry assertions pending |
| Full detailed Reader settings | Separate screen with controls and live preview; returning preserves reading state | Text Settings preview and Reader settings page captured in Main X3/X4 | Reference reviewed; full settings parity/theme sweep pending |
| EPUB / TXT / CBZ / XTC / XTCH reader | Legible content, stable page/status geometry and correct format-specific controls | All five formats captured on X3/X4 | Reference reviewed; theme, orientation, size, overlay and touch coverage pending |
| Reader Dark Mode | Consistent page, drawer, selection, status and navigation contrast | EPUB page and touch drawer captured; touch controls readable, X3/X4 button drawer was full-screen | Button geometry correction pending; broader theme sweep pending |
| Bookshelf Dark Mode | Readable featured details, titles, navigation, statistics and theme-aware spine contrast | Actual Picco touch screenshots show blank featured panel and unreadable white navigation strip | Visual regression confirmed; implementation and retest pending |
| Six themes (Classic, Lyra, Lyra Extended, RoundedRaff, Folio Nooir, Folio Nooir Lite) | Retain each identity while shared menus and reader behavior stay consistent | Only Folio Nooir Main is represented | Five themes/Lite blocked from visual acceptance |
| Settings, controls and dialogs | Consistent menu hierarchy, clear values, readable hints, correct capability visibility | Three settings pages; no complete settings/dialog tour | Pending source/runtime parity audit and exact-source visuals |
| Status bars, orientation and navigation | Independent top/bottom controls, readable orientation-aware hints, no clipping | EPUB status changes and X3 tilt included | Reference reviewed; all themes/orientations and touch/button parity pending |
| Journal, statistics, calendar, annotations, Sync/Nearby, Plugin Hub, OTA/resources | Clear shared UI and recoverable workflows | No screenshots in this capture | Pending implementation/profile evidence |

## Exact-source correction gate

The PR #13 correction must be captured from its own commit on X3, Original X4, X4 Pro, and Picco. Both the action menu and quick settings drawer screenshots must detect a bounded panel boundary below visible synthetic EPUB content. Drawer assertions also check category/header and settings-row geometry, selection contrast and footer hints; action-menu assertions check visible action labels and non-overlapping rows. Reports include profile, orientation, UI scale and Reader dark-mode state. The four-profile artifact must be downloaded and visually inspected before either overlay is accepted. Physical-device acceptance is separate.
