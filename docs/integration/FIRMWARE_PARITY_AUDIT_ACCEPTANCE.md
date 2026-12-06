# Firmware feature parity audit acceptance

This source-level and runtime audit is a permanent acceptance gate for every
Folio Nooir release. It compares the complete firmware with official Folio
Nooir 1.6.7, previously approved enhancements, and the approved 1.6.8 roadmap.
It covers all themes and supported hardware profiles, not only the visible
Reader settings page.

## Required inspection

For every feature, setting, shortcut, menu action, and navigation route, inspect
the actual implementation: source definition, persisted key, default, load and
save behavior, migration, reset behavior, menu/navigation path, conditional
visibility, capability gate, and runtime action. Screenshots and labels alone
do not establish parity. Compare release source and settings fixtures, then
exercise settings save/reload, upgrade, reset, and relevant runtime workflows.

Record each item with exactly one current state:

| State | Meaning |
| --- | --- |
| Preserved | Existing behavior and access remain available. |
| Enhanced | Existing behavior remains and gains approved capability. |
| Relocated | Existing behavior remains available at a documented new path. |
| Device-specific | Behavior is intentionally provided or restricted by a documented hardware capability/adapter. |
| Missing | Baseline behavior or approved functionality is absent. |
| Regressed | Behavior, preference, access, safety, or compatibility has degraded. |

Missing and Regressed items block acceptance until fixed or explicitly approved
as an intentional removal or incompatible change. Every state must cite source
paths, persisted keys where applicable, focused test or runtime evidence, and
the source revision that was validated. Integration, simulator validation, and
physical acceptance are tracked separately.

## Permanent coverage matrix

Each row is a minimum audit area. Split broad rows into individual setting and
action records in the maintained release parity matrix.

| Area | Required coverage | State / evidence |
| --- | --- | --- |
| Home and bookshelf | Home actions, Bookish decoration/finish/appearance, all shelf layouts, Featured Book fields, Library entry, selection, navigation, organization | Pending per release |
| Library | Search, sorting, filters, folders, collections, favorites, ratings, reviews, book details, metadata, large-library behavior | Pending per release |
| Reader personalization | Fonts, publisher fonts, font fallback, typography, presets, per-book settings, format-specific options, reading direction, page fit | Pending per release |
| Reader modes | Focus Reading (`focusReadingEnabled`, bold-prefix rendering) and its existing behavior, overlays, drawers, menus, bookmarks, progress, all supported format workflows | Pending per release |
| Status and controls | Six-position status-bar editor, progress indicators, button mapping, physical keys, touch, gestures, touch lock, tilt, navigation hints | Pending per release |
| BLE | Page turner settings, profiles, mappings, reconnect, coexistence, memory policy, failure recovery | Pending per release |
| Connectivity | Wi-Fi, Web UI, Sync, Nearby discovery/transfers/position/stats, controls, conflicts, offline behavior | Pending per release |
| Sleep and power | Sleep-screen modes, random/custom images, overlays, timeouts, wake paths, battery and power options | Pending per release |
| Display | Dark Mode, refresh and ghosting settings, grayscale/dither, orientation, display size/scale, partial refresh | Pending per release |
| Reader records | Reading statistics, journal, streaks, heatmaps, annotations, highlights, clippings, bookmarks, calendar | Pending per release |
| Language and resources | UI language, dictionary, hyphenation, resource packs, fonts, catalogs, licenses, install/recovery behavior | Pending per release |
| System and maintenance | Storage, diagnostics, reset, backups, updates, OTA, release notes, What's New, maintenance and recovery | Pending per release |
| Plugin Hub | Trust boundaries, bounded capabilities, install/disable/remove paths, resource and runtime ceilings | Pending per release |
| Themes | Classic, Lyra, Lyra Extended, RoundedRaff, Folio Nooir, Folio Nooir Lite identities and shared feature access | Pending per release |
| Device capabilities | X3, Original X4, X4 Pro, X4 Classic, BOOX Picco: supported controls, adapters, visibility, safe unsupported fallbacks | Pending per release |

The detailed comparison must include every persisted key and default, not just
the category label. Keep existing enum IDs and defaults stable unless the
change has a migration fixture and approved compatibility decision.

### Source inventory checkpoint — 2026-12-06

For candidate `5a7d1eaa`, the available 1.6.7 comparison source is branch
`codex/folio-nooir-1.6.7-integrated-20261120` in the official repository.
Static declaration comparison of `CrossPointSettings.h` found 135 baseline
typed settings fields, with none removed; 35 additional fields exist in the
current source. A direct-key reference comparison of `CrossPointSettings.cpp`
found 49 baseline JSON key references and no missing references. Common
explicit field defaults matched in the two headers. `SettingsList.h` contains
68 baseline keyed descriptors; all remain present and 13 new keys were added.
All 26 baseline `SettingAction` values remain present, with one new action.
The current theme enum preserves IDs `0..5`; `FOLIO_NOOIR_LITE` retains the
legacy Carousel value and alias, while the setting label reads “Folio Nooir
Lite.” This is a static inventory check, not a complete feature parity result:
generated/dynamic settings, routes, conditional visibility, migration behavior,
and runtime functionality still need per-item review and evidence in the
release matrix below.

Focused route review also confirmed that the persisted `focusReadingEnabled`
control remains in the Text Settings style section and is consumed by the EPUB
reader renderer. BLE remains reachable from the main Settings activity and
routes to the dedicated Bluetooth activity; that screen exposes the protected
mapping-profile workflow, button mapping, reset/default and clear-map actions.
These checks confirm source presence and navigation only; profile recovery,
radio coexistence, supported-profile gates, and runtime interaction still need
test evidence before those matrix rows can be marked Preserved or Enhanced.

Sleep-screen static audit found matching selectors for all 16 public mode
indices in the device settings flow and Web UI setter, with no divergent
index-to-mode cases. `COVER_CUSTOM` remains a persisted compatibility value
but is intentionally absent from new selections; later mode IDs remain
appended. Existing focused coverage exercises random-pool migration, old
profile defaults, stable mode values, timeout migration, and sleep composer
normalization. Sleep rendering and wake behavior across hardware profiles are
still runtime acceptance items.

## Compatibility and regression gate

For each relevant settings schema, verify fresh install, 1.6.7 upgrade,
incomplete profile, malformed input, unknown compatible fields, explicit
defaults, absent fields, repeated save/reload, reset, and theme switching.
Missing fields preserve inherited values during profile overlays. Explicit
defaults remain distinguishable from absent fields. Atomic writes and backup
recovery stay intact. Unknown forward-compatible fields survive compatible
save/reload when the format promises preservation.

Run focused automated tests during development and full regression at a
meaningful integration milestone. Use representative firmware builds for
capability profiles and actual simulator screenshots for visual acceptance.
Do not infer device capability from a theme or expose hardware-only controls
without the shared capability policy. Physical-only behavior remains pending
until consolidated device acceptance.

## Release matrix template

Copy this table into the release's authoritative completion matrix and add one
row per setting/action. Do not replace a missing audit state with an inferred
claim.

| Feature / setting / action | 1.6.7 source + key | Current source + key | Default / migration | Capability / route | State | Source verification | Runtime / simulator / physical acceptance |
| --- | --- | --- | --- | --- | --- | --- | --- |
| UI Dark Mode | No `uiDarkMode` field/key in 1.6.7 comparison branch | `CrossPointSettings.h`; `SettingsList.h`; `ActivityManager.cpp`; key `uiDarkMode` | Default off; settings JSON descriptor | Common UI; `ui_dark_mode_policy` distinguishes UI, Reader and Sleep contexts | Enhanced | Setting, persistence field, and render-time consumer present | Runtime theme matrix pending; physical pending |
| Display refresh frequency | `refreshFrequency` in baseline settings inventory | `CrossPointSettings.h`; `SettingsList.h`; Home snapshot refresh policy; key `refreshFrequency` | Baseline/current default `REFRESH_15`; enum values retained | Common display setting; affects Home refresh scheduling | Preserved | Field/key/default and `refreshIntervalForFrequency` consumer present | E-ink artifact/performance acceptance pending; physical pending |
| Reader orientation | `orientation` in baseline settings inventory | `CrossPointSettings.h`; `SettingsList.h`; `ReaderUtils.h`; key `orientation` | Baseline/current default portrait; four enum values | Reader; renderer applies selected orientation and resets UI orientation on exit | Preserved | Field/key/default and EPUB/TXT/XTC/CBZ consumers present | Per-format orientation simulator coverage pending; physical pending |
| Sunlight fading fix | `fadingFix` in baseline settings inventory | `CrossPointSettings.h`; `SettingsList.h`; `main.cpp`; key `fadingFix` | Baseline/current default off | Device display capability gate; applied to renderer during main loop | Preserved | Field/key/default, visibility policy, and runtime setter present | Hardware-specific visual/power acceptance pending |
| _Add one row per independently verifiable item_ | Pending | Pending | Pending | Pending | Pending | Pending | Pending |

## Current audit state

This document establishes the permanent acceptance contract. A complete
1.6.7-to-1.6.8 feature-by-feature audit has not yet been completed for the
current local source. The release matrix must be populated and all Missing or
Regressed items resolved before master acceptance.
