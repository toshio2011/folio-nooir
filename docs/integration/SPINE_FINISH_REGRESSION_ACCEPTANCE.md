# Spine Finish regression and visual acceptance

This is the regression gate for independent bookshelf customization in Folio
Nooir 1.6.8 and later. It applies to Folio Main and Folio Lite wherever spine
layouts are available. Decoration, finish, and appearance are separate saved
preferences; changing or temporarily hiding one must not overwrite another.

| Preference | Stable values | Persisted key | Requirement |
| --- | --- | --- | --- |
| Spine Decoration | Balanced `0`, Subtle `1`, Expressive `2`, Bookish `3` | `spineDecorationStyle` | All four retain their existing identities and defaults. |
| Spine Finish | Classic `0`, Shaded `1`, Illustrated `2` | `spineFinish` | All finishes work with every decoration. Classic is the default for new and 1.6.7 settings. |
| Spine Appearance | All Spines `0`, Spines and Covers `1`, Covers Only `2` | `spineAppearanceMode` | The selection policy remains independent of decoration and finish. |

## Functional combination gate

Automated planner and settings coverage must exercise all **36 independent
combinations**: four decorations × three finishes × three appearances. Repeat
the layout geometry and slot-selection assertions for every supported one-row,
two-row, and three-row layout in Main and Lite. Every finish must leave layout
rectangles, selection hit bounds, paging, and cover selection unchanged.

- All Spines contains only spine slots.
- Covers Only contains only face-out slots; a missing thumbnail uses the
  existing bounded fallback.
- Spines and Covers contains both slot types when the fixture is large enough.
- Finish and decoration changes do not alter the saved appearance value.
- Switching away from and back to Bookish preserves all three values.
- Illustrated panels are identity-stable, fit inside each spine, and reserve
  title space. Non-Bookish decorations receive the same finish options and a
  generic panel; Bookish retains its paper, binding, and title-face geometry.
- Cover data is reused from the existing cache. Drawing must not add an SD
  lookup, cover decode, per-book heap allocation, persistent field, or full
  screen refresh to the spine-only setting path.

## Settings compatibility gate

Verify fresh settings, a 1.6.7-shaped file with no `spineFinish`, legacy device
profiles, incomplete profiles, malformed JSON, invalid enum values, explicit
defaults, reset, save/reload, theme switching, and repeated save/reload cycles.
The 1.6.7 upgrade path defaults only the new field to Classic and preserves
`spineDecorationStyle`, `spineAppearanceMode`, and every other inherited
preference. Missing profile keys retain inherited values. Invalid finish values
fall back to Classic without changing the neighboring fields. The temporary,
unpublished `bookishStyle` key is accepted only as a read alias and is rewritten
as `spineFinish` on save.

Main exposes the three choices in Visual Preview. Lite exposes the same shared
choices in Settings with no duplicate renderer or new heavyweight preview
path. Visual Preview must show the same finish/decoration/appearance values as
the production renderer and retain saved values when irrelevant controls are
hidden.

## Visual matrix

Publish actual simulator images and a manifest. Include each of the 12
decoration × finish pairs in both Light and Dark Mode. Across that set, sample
all three appearance modes; Folio Main and Lite one-row, two-row, and three-row
layouts where supported; 1, 5, 10, and 20 synthetic books; portrait and
landscape; representative small and large display/UI scales; and all supported
themes: Classic, Lyra, Lyra Extended, RoundedRaff, Folio Nooir, and Folio Nooir
Lite. Use additional images where necessary to make each coverage dimension
reviewable without requiring a screenshot for every Cartesian product.

Include representative settings screens, Reader menus, touch interfaces,
selection states, and the Dark Mode bookshelf, Featured Book information,
navigation tabs/icons, dialogs, statistics, journal, and calendar. Preserve the
distinct inherited CrossPoint identities while applying shared functionality.

Review the actual screenshots before accepting renderer changes. Check readable
title contrast, balanced light-to-medium shaded bodies, restrained dark
accents, deterministic book-to-book variation, illustration fallback for
coverless books, row spacing, selection contrast, consistent furniture, and
theme-aware Dark Mode backgrounds. Compare with the previous stable Reader and
the CrossInk menu quality reference without replacing Nooir styling.

The manifest records source SHA, build/profile, UI theme, Light/Dark Mode,
orientation, layout, decoration, finish, appearance, display/UI scale, and book
count. Screenshot evidence is separate from functional tests and physical
acceptance.

## Full firmware parity gate

Every release must also pass the permanent source-and-runtime parity audit in
[`FIRMWARE_PARITY_AUDIT_ACCEPTANCE.md`](FIRMWARE_PARITY_AUDIT_ACCEPTANCE.md).
The bookshelf change cannot silently hide, remove, or degrade an existing
setting or action. Host, firmware, simulator, integration, and physical-device
acceptance statuses must be recorded separately.

## Current evidence state

The simulator workflow now runs `scripts/cloud/run_spine_visual_matrix.sh` for
both X3 and X4 after its format/navigation smoke run. The matrix script writes
42 real SDL captures per profile: every decoration × finish pair in Light and
Dark Mode (with five books), the 1/10/20 book count variants in both modes, and
all six theme identities in both modes. It writes a SHA-256 manifest and fails
if the expected capture count changes. The planner/settings tests cover all 36
decoration × finish × appearance values.

This matrix does not yet cover every appearance/layout/orientation/scale
Cartesian combination, nor does script completion equal visual acceptance.
The exact-head run on `b939e061` failed before building because four new English
spine labels were absent from that merged commit; the labels and matrix rerun
are included in its follow-up. Firmware, simulator screenshot review, master
integration, and physical acceptance remain separate pending gates.
