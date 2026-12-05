# Reader settings compatibility audit

Status: exact-source audit and contract review. No setting schema change is accepted by this document.

## Reviewed sources

- C3 unified integration: `411c16681164cac1b65a1e2fb045aafb655c65fd`.
- S3: `433440dcb361b14f43d4cbab79e7b7fef1e68751` (the newer `82cf03c95d832a4a00c38663ef73bb9e55d49710` report tip is documentation-only).
- Picco: provisional source `2c11f23e934612e275f2391a41849ab466f6399b`.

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

Required keys (18): `orientation`, `fontFamily`, `fontSize`, `lineSpacingPercent`, `paragraphAlignment`, `extraParagraphSpacing`, `forceParagraphIndents`, `screenMargin`, `hyphenationEnabled`, `embeddedStyle`, `readerDarkMode`, `textAntiAliasing`, `focusReadingEnabled`, `guideDots`, `highlightColor`, `imageRendering`, `xtcReadingDirection`, `xtcPageFitMode`.

Optional keys (12): `autoPageTurnOption`, `textDarkness`, `wordSpacing`, `characterSpacing`, `epubPublisherFontFamilyId`, `xtcStatusBarMode`, `readerStatusBarTop`, `readerStatusBarBottom`, `cbzViewMode`, `cbzZoomLevel`, `cbzReadingDirection`, `sdFontFamilyName`.

Snapshot construction defaults are `orientation/fontFamily/fontSize/paragraphAlignment/extraParagraphSpacing/forceParagraphIndents/hyphenationEnabled/textAntiAliasing/focusReadingEnabled/guideDots/highlightColor/imageRendering/xtcReadingDirection/xtcPageFitMode/xtcStatusBarMode/readerStatusBarTop/autoPageTurnOption/cbzViewMode/cbzZoomLevel/cbzReadingDirection = 0`; `lineSpacingPercent = 100`; `screenMargin = 5`; `embeddedStyle = 1`; `readerDarkMode = 0`; `textDarkness = 0`; `wordSpacing = 4`; `characterSpacing = 5`; `readerStatusBarBottom = 1`; publisher family ID `0`; SD family name empty. These are object defaults only. `enterBook()` seeds a snapshot from current global settings before reading an existing profile, so missing required keys invalidate that profile instead of silently applying object defaults.

On a schema-v1 load, the parser requires all 18 required keys with unsigned-byte types. Optional numeric fields inherit the seeded global snapshot when absent and reject a present value of the wrong type. It clamps or normalizes several out-of-range values before applying them. Invalid profiles and book-path collisions are ignored and marked corrupt so a later save cannot overwrite the source file.

## Concrete compatibility defects

1. `sdFontFamilyName` is optional in the schema, but `readSettings()` unconditionally reads it with an empty-string fallback. A legacy profile that omits this field clears the seeded global SD font, despite the store comment promising inheritance for newly added optional fields. The field type is also not rejected when malformed.
2. `writeSettings()` omits `epubPublisherFontFamilyId` when its value is zero. Zero means Reader Default, but Picco may seed a missing old per-book value from a non-zero global family ID. If a book explicitly selects Reader Default, the next save omits the key and reopening that profile inherits the global family again. Preserve the distinction by writing explicit zero and treating an absent key as legacy inheritance.
3. `writeProfile()` constructs a fresh JSON document from known fields. Unknown future keys are ignored on read and dropped on the next changed-profile save. Global `CrossPointSettings::toJson()` also writes the current profile key set. The shared owner needs to decide whether forward unknown-key preservation is required before promising it; a buffer-free policy is important on C3.

These behaviors are source findings, not device observations. The current `test/reader_personalization/ReaderPersonalizationTest.cpp` tests snapshot equality only; it contains no JSON fixtures, missing-key migration tests, save/reload tests, corruption recovery tests, or cross-device global-settings fixtures.

## Required migration fixtures

Add host fixtures and exercise the production reader against them before calling S-1 complete:

- Legacy C3, S3 and Picco global settings: preserve all available common values, device-only keys, `lineSpacing` legacy index/percentage conversion, sleep-layout migration, OpenDyslexic remap, and Picco global publisher-family fallback.
- Schema-v1 Reader profiles with all required keys and no optional keys: retain every optional seeded global value, including SD family name and publisher family ID.
- Explicit per-book publisher-family ID zero over a non-zero Picco global default; save, reload and keep Reader Default.
- Full profile roundtrip with non-default values for all 30 fields; check field equality and stable family IDs.
- Missing required key, wrong JSON type, unsupported schema, out-of-range values, and colliding `bookPath`: reject safely without replacing the prior file.
- Atomic write interruption/recovery and changed-profile save/reload, with checks that storage state remains intact.
- Unknown-key behavior according to the agreed versioning policy; do not silently claim preservation.

## Publisher-font handoff

The shared bounded catalog already carries normalized stable `FamilyId` and `FaceId`, canonical publication-relative resource paths, CSS face weight ranges, style, and format. The chooser persists only a family ID, which is the right per-book setting. CSS discovery accepts `font-weight` values/ranges through 1000 and normal/italic/oblique styles.

The remaining shared interface is face resolution: given a selected family ID and requested CSS weight/style, select a matching catalog face and let the device adapter load that face by `FaceId`/resource path. Do not persist a face-list index. S3 currently resolves the 400/normal face for its streamed session and synthesizes other styles from that single resource; separate CSS face resources for bold/italic therefore need this common resolver. Keep glyph metrics/bitmap/kerning/ligature callbacks nullable, stream-backed and allocation-free where unsupported; C3 continues to advertise native publisher fonts as unavailable and uses the bitmap path. Missing glyphs must fall through to the existing renderer fallback without corrupting metrics or shaping.

## Website trust and C3 budget

Workstream E issue [#2](https://github.com/toshio2011/nooir-website/issues/2) has a website transport proposal at commit `539d75f8847c29819fa325014fdde172c5a7745f`. It rejects hosted HTTPS access to the current unauthenticated local HTTP/WebSocket endpoints and asks the master/C3 owner to choose device-hosted browser-trusted HTTPS or an audited local relay. Pairing requires explicit consent/local confirmation, origin-bound short-lived sessions, revocation, challenge-bound identity/capabilities, and fail-closed version checks. No transport or online resource install is enabled by this audit.

Keep the C3 BLE admission thresholds unchanged. Any approved transport must reuse the current server/mode lifetime, avoid idle workers and repeated handshake allocations, and be measured for flash, static RAM, runtime heap, largest block and task stack before endpoints are enabled. The Website proposal explicitly leaves the transport/trust-anchor choice with the master.