# Reader settings compatibility audit

Status: the shared per-book compatibility contract is implemented and exact-source validated in draft PR [#6](https://github.com/toshio2011/folio-nooir/pull/6), awaiting S3/Picco review and master integration. Global settings remain device-profile-owned; this document does not define one global JSON schema.

## Reviewed sources

- C3 unified integration: `411c16681164cac1b65a1e2fb045aafb655c65fd`.
- S3: `433440dcb361b14f43d4cbab79e7b7fef1e68751` (the newer `82cf03c95d832a4a00c38663ef73bb9e55d49710` report tip is documentation-only).
- Picco: settings fix `63d36467b7a2b7f73193b313e3b91ad5e06fb4c3`; latest cold-restart evidence tip `afe450b824d3237809b568118f512a73debe8bd8`.

## Persistence domains

`CrossPointSettings` is the device global settings file. Its field set is built from each device branch `SettingsList`, so the global files are not a shared wire schema. C3 and S3 share most Reader key names; Picco additionally persists `epubPublisherFontFamilyId` and `languageCode`. Touch, switch, BLE and other hardware-specific settings remain profile-owned. Global settings have no single schema version; `sleepModeLayoutVersion` marks one sleep-layout migration.

Compatibility behavior that must remain intact:

- The public global key is `lineSpacing`. Values through the legacy `WIDE` enum are translated to percentage values; newer values are clamped as percentages. The per-book schema instead uses `lineSpacingPercent`.
- Legacy `sleepScreen` choices are remapped unless `sleepModeLayoutVersion` is 1.
- Legacy OpenDyslexic `fontFamily` values migrate to the SD font family name `OpenDyslexic`.
- Picco can load a global publisher-family ID; C3 and S3 do not persist that global key. The shared per-book family ID remains the preferred cross-device state.
- Missing global fields use struct defaults on fresh load or the current value when `preserveMissingManualFields` is used. The `SettingsList` for each device controls which device-specific keys are emitted.

`ReaderPersonalizationStore` owns one active per-book snapshot and bounded named presets. The profile writer emits `schema: 1`, the source `bookPath`, and a `reader` object. The source path check rejects a hash collision before settings are applied. The profile version is exact-match only; there is no migration path for unknown schema numbers.

## Shared per-book snapshot

The field set and keys match at the three reviewed source commits. Picco adds `WORD_SPACING_MAX = 8`; this matches the shared C3/S3 `WordSpacing::MAX_VALUE` bound.

Previously required fields (18): `orientation`, `fontFamily`, `fontSize`, `lineSpacingPercent`, `paragraphAlignment`, `extraParagraphSpacing`, `forceParagraphIndents`, `screenMargin`, `hyphenationEnabled`, `embeddedStyle`, `readerDarkMode`, `textAntiAliasing`, `focusReadingEnabled`, `guideDots`, `highlightColor`, `imageRendering`, `xtcReadingDirection`, `xtcPageFitMode`.

Previously optional fields (12): `autoPageTurnOption`, `textDarkness`, `wordSpacing`, `characterSpacing`, `epubPublisherFontFamilyId`, `xtcStatusBarMode`, `readerStatusBarTop`, `readerStatusBarBottom`, `cbzViewMode`, `cbzZoomLevel`, `cbzReadingDirection`, `sdFontFamilyName`.

Snapshot construction defaults are `orientation/fontFamily/fontSize/paragraphAlignment/extraParagraphSpacing/forceParagraphIndents/hyphenationEnabled/textAntiAliasing/focusReadingEnabled/guideDots/highlightColor/imageRendering/xtcReadingDirection/xtcPageFitMode/xtcStatusBarMode/readerStatusBarTop/autoPageTurnOption/cbzViewMode/cbzZoomLevel/cbzReadingDirection = 0`; `lineSpacingPercent = 100`; `screenMargin = 5`; `embeddedStyle = 1`; `readerDarkMode = 0`; `textDarkness = 0`; `wordSpacing = 4`; `characterSpacing = 5`; `readerStatusBarBottom = 1`; publisher family ID `0`; SD family name empty. These values seed fresh profile state. `enterBook()` starts from current global settings, then overlays fields present in the per-book profile. Missing schema-v1 fields preserve the seeded value; explicit `0`, `false`, and empty strings remain overrides.

The current schema-v1 reader accepts absent known fields as inherited values, validates any present field before applying a copied snapshot, and rejects malformed types or unsupported schemas without partially mutating live settings. It clamps or normalizes several out-of-range values. Invalid profiles and book-path collisions fail closed so a later save cannot overwrite the source file.

## Resolved compatibility defects and source status

The shared per-book implementation in draft PR [#6](https://github.com/toshio2011/folio-nooir/pull/6), commit `90f28064c7a0f51eb86adfa176f16c9d575f50af`, resolves the reviewed migration defects:

1. Every known schema-v1 field may be absent. The loader seeds from current preferences, then overlays present fields; absent values no longer reset inherited preferences. Present values of the wrong type reject the profile before changing live settings.
2. Publisher-family ID is always serialized, including explicit `0` for Reader Default. An absent ID keeps the existing inherited value.
3. Compatible save merges updated known fields into the existing bounded profile document. Unknown profile fields, including future `device` and `reader` keys, survive save/reload. Profile reads are capped at 4 KiB. The global device settings serializers are not changed by this contract and remain profile-owned.

Production-backed host fixtures cover fresh defaults, incomplete C3/S3/Picco profiles, explicit defaults, malformed and unsupported profiles, truncated and oversized files, repeated save/reload, atomic replacement failure, and valid-backup recovery. Exact host regression passed 1,005/1,005; Original X4 C3 production and QEMU-visible firmware, X4 Pro, X4 Classic, Picco, SDL2, and QEMU boot to hardware discovery passed in [47507275983](https://github.com/toshio2011/folio-nooir/actions/runs/47507275983) and [47507275987](https://github.com/toshio2011/folio-nooir/actions/runs/47507275987). C3 static use is 5,881,647 B flash and 69,532 B static RAM, +700 B flash/0 B static RAM versus matched `a0778d0`. Runtime heap/largest block, stack, Reader timing/recovery, and physical acceptance remain unmeasured.

The generic PR merge-ref workflow [47508931219](https://github.com/toshio2011/folio-nooir/actions/runs/47508931219) is separately not green: GCC 15 fails to compile an unchanged language-cache test with `-Werror=array-bounds`; clang-format flags a broad 384-file tree with no files overlapping PR #6; cppcheck reports existing activity/settings findings. Its firmware job was still running at the last status check. The exact-source settings/profile validation above passed independently.

The per-book migration fixtures exercise incomplete legacy profiles tagged C3, S3 and Picco. Exhaustive fixtures for each device's global `CrossPointSettings` serializer, including legacy `lineSpacing`, sleep-layout and OpenDyslexic migrations, are not part of this candidate and remain a separate integration audit.
## Publisher-font handoff

The shared bounded catalog already carries normalized stable `FamilyId` and `FaceId`, canonical publication-relative resource paths, CSS face weight ranges, style, and format. The chooser persists only a family ID, which is the right per-book setting. CSS discovery accepts `font-weight` values/ranges through 1000 and normal/italic/oblique styles.

The remaining shared interface is face resolution: given a selected family ID and requested CSS weight/style, select a matching catalog face and let the device adapter load that face by `FaceId`/resource path. Do not persist a face-list index. S3 currently resolves the 400/normal face for its streamed session and synthesizes other styles from that single resource; separate CSS face resources for bold/italic therefore need this common resolver. Keep glyph metrics/bitmap/kerning/ligature callbacks nullable, stream-backed and allocation-free where unsupported; C3 continues to advertise native publisher fonts as unavailable and uses the bitmap path. Missing glyphs must fall through to the existing renderer fallback without corrupting metrics or shaping.

## Refreshed field-by-field handoff

The S3 workstream compared the current source trees at C3 `411c16681164cac1b65a1e2fb045aafb655c65fd`, S3 `18f71dcbb1fd40c459f0d555dc39d47635e60318`, and Picco settings source `63d36467b7a2b7f73193b313e3b91ad5e06fb4c3`. The review confirms the 30 per-book fields, defaults and range checks match across the three source implementations. The only `WordSpacing` source-level difference is representation: C3 uses `WordSpacing::MAX_VALUE`, while S3/Picco use literal 8; all resolve to the same upper bound. No common `CrossPointSettings` default-expression differences were found.

The remaining device-global key differences are explicit: C3 persists per-item top/bottom status-bar overrides (default inherit), status-bar layout enable/configuration and zero-valued layout slots; Picco persists `slideSwitchAction` and its publisher-family ID fallback. These fields remain device-owned and must be preserved by device-specific serializers. The validated per-book writer preserves unknown profile fields within the 4 KiB limit. This does not promise unknown-key round-tripping for device-global settings, whose serializers remain profile-owned. The review and correction that `showTop`/`showBottom` are derived `StatusBarSpec` outputs, not persisted settings fields, are recorded on [PR #4](https://github.com/toshio2011/folio-nooir/pull/4#issuecomment-7434690428) and [its addendum](https://github.com/toshio2011/folio-nooir/pull/4#issuecomment-7434699257).

The coordinated font boundary proposal persists only `FamilyId`. For each text run, shared resolution uses that family plus requested CSS weight/style to choose a transient `FaceId`; the adapter streams/reuses staged data and receives the face/provider generation. Do not preload all faces or persist a face index. S3/Picco retain optional glyph metric/bitmap/kerning/ligature hooks; those stay null and allocation-free on C3's bitmap fast path. This is a coordinated implementation proposal; source-level acceptance still requires fixtures for face ranking, fallback glyphs and metrics.

## Website trust and C3 budget

Workstream E issue [#2](https://github.com/toshio2011/nooir-website/issues/2) has a website transport proposal at commit `539d75f8847c29819fa325014fdde172c5a7745f`. It rejects hosted HTTPS access to the current unauthenticated local HTTP/WebSocket endpoints and asks the master/C3 owner to choose device-hosted browser-trusted HTTPS or an audited local relay. Pairing requires explicit consent/local confirmation, origin-bound short-lived sessions, revocation, challenge-bound identity/capabilities, and fail-closed version checks. No transport or online resource install is enabled by this audit.

Keep the C3 BLE admission thresholds unchanged. Any approved transport must reuse the current server/mode lifetime, avoid idle workers and repeated handshake allocations, and be measured for flash, static RAM, runtime heap, largest block and task stack before endpoints are enabled. The Website proposal explicitly leaves the transport/trust-anchor choice with the master.
