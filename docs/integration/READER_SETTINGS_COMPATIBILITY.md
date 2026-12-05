# Reader settings compatibility audit

Status: schema-v1 reader-profile compatibility implementation is in candidate 85deb6daacce422b4d27e458234d6c9427594c38. The schema number and device-global serializers are unchanged; exact-source validation is pending.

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

Historical core keys (18): `orientation`, `fontFamily`, `fontSize`, `lineSpacingPercent`, `paragraphAlignment`, `extraParagraphSpacing`, `forceParagraphIndents`, `screenMargin`, `hyphenationEnabled`, `embeddedStyle`, `readerDarkMode`, `textAntiAliasing`, `focusReadingEnabled`, `guideDots`, `highlightColor`, `imageRendering`, `xtcReadingDirection`, `xtcPageFitMode`.

Later/optional keys (12): `autoPageTurnOption`, `textDarkness`, `wordSpacing`, `characterSpacing`, `epubPublisherFontFamilyId`, `xtcStatusBarMode`, `readerStatusBarTop`, `readerStatusBarBottom`, `cbzViewMode`, `cbzZoomLevel`, `cbzReadingDirection`, `sdFontFamilyName`.

All 30 recognized values are optional when reading a schema-v1 profile. The root must be an object with schema 1; a book profile must include the matching `bookPath`, and `reader` must be an object. The decoder starts from the current global snapshot, leaves absent keys unchanged, and rejects a present known key with the wrong JSON type before applying any field. Explicit zero-valued fields and an empty string remain values and override inherited settings. New writes emit every recognized field, including publisher-family ID zero.

Snapshot object defaults are `orientation/fontFamily/fontSize/paragraphAlignment/extraParagraphSpacing/forceParagraphIndents/hyphenationEnabled/textAntiAliasing/focusReadingEnabled/guideDots/highlightColor/imageRendering/xtcReadingDirection/xtcPageFitMode/xtcStatusBarMode/readerStatusBarTop/autoPageTurnOption/cbzViewMode/cbzZoomLevel/cbzReadingDirection = 0`; `lineSpacingPercent = 100`; `screenMargin = 5`; `embeddedStyle = 1`; `readerDarkMode = 0`; `textDarkness = 0`; `wordSpacing = 4`; `characterSpacing = 5`; `readerStatusBarBottom = 1`; publisher family ID `0`; SD family name empty. These defaults initialize a new snapshot; when loading an existing profile, the store seeds from the current global settings first so every missing key inherits.

The parser normalizes out-of-range enum/range values before applying them. Malformed JSON, unsupported schema, malformed known fields, path collisions and over-limit profile files are ignored without partial live mutation. The shared reader-profile reader/writer caps each file at 4 KiB. Compatible saves merge known values into the existing document, retaining unknown root and `reader` keys. If the source or resulting document exceeds the cap, the write fails without truncating it. The existing `PersistableStoreBase::writeDocToFile()` atomic temp/backup/recovery path remains in use. This key-preservation rule applies to per-book profiles and presets; device-global `CrossPointSettings` serializers remain device-owned.
## Compatibility fixes and validation status

1. Missing `sdFontFamilyName` now inherits the seeded global value; a present non-string value rejects the complete profile.
2. Publisher-family ID zero is always serialized. When a key is absent, its value remains inherited from the current global snapshot.
3. Compatible profile writes load the bounded existing document and update recognized keys in place, preserving unknown root and reader fields. The file-size cap is 4 KiB; over-limit input or output fails without replacing the original.

The first two behaviors were already carried from Picco source `63d36467b7a2b7f73193b313e3b91ad5e06fb4c3` into shared source `6ec8bd3f`. Candidate `85deb6d` extends the contract to all missing known fields, explicit default handling, unknown-key preservation and bounded recovery. Production-backed fixtures now cover C3/S3/Picco incomplete profiles, fresh profiles, explicit defaults, malformed and unsupported files, repeated save/reload cycles, oversized input, atomic write failure and valid backup recovery. Exact host/C3/QEMU validation at Actions run [47501329312](https://github.com/toshio2011/folio-nooir/actions/runs/47501329312) is pending. The earlier run [47500877074](https://github.com/toshio2011/folio-nooir/actions/runs/47500877074) failed while compiling an earlier harness revision and does not validate the current candidate.

These are source and host-fixture claims only. No physical-device acceptance is claimed. Global settings remain encoded by each device's existing serializer; the shared reader-profile change does not rewrite those files or discard their device-only fields.
## Migration and recovery fixtures

The candidate host target exercises the production ReaderPersonalizationStore and production atomic PersistableStore code with fixture files for C3, S3 and Picco:

- Fresh installation and full profile save/reload.
- Incomplete schema-v1 profiles with inherited global values, including SD font name and publisher-family ID.
- Explicit default values over non-default globals, including publisher-family ID zero, empty SD family and zero-valued Reader fields.
- Unknown device/root and future Reader fields retained over changed saves and repeated reloads.
- Malformed JSON, wrong known-field type, unsupported schema, over-limit input, and unchanged source files after rejection.
- Failed atomic replacement retaining the previous primary, plus recovery from a valid backup after malformed primary content.

The shared global settings audit remains as summarized above: common fields and migration behaviors are compared at each workstream's own serializer. These device-global files are not a common wire schema, so their platform-owned migration fixtures must stay with the matching device profile; this candidate does not alter or replace them.
## Publisher-font handoff

The shared bounded catalog already carries normalized stable `FamilyId` and `FaceId`, canonical publication-relative resource paths, CSS face weight ranges, style, and format. The chooser persists only a family ID, which is the right per-book setting. CSS discovery accepts `font-weight` values/ranges through 1000 and normal/italic/oblique styles.

The remaining shared interface is face resolution: given a selected family ID and requested CSS weight/style, select a matching catalog face and let the device adapter load that face by `FaceId`/resource path. Do not persist a face-list index. S3 currently resolves the 400/normal face for its streamed session and synthesizes other styles from that single resource; separate CSS face resources for bold/italic therefore need this common resolver. Keep glyph metrics/bitmap/kerning/ligature callbacks nullable, stream-backed and allocation-free where unsupported; C3 continues to advertise native publisher fonts as unavailable and uses the bitmap path. Missing glyphs must fall through to the existing renderer fallback without corrupting metrics or shaping.

## Refreshed field-by-field handoff

The S3 workstream compared the current source trees at C3 `411c16681164cac1b65a1e2fb045aafb655c65fd`, S3 `18f71dcbb1fd40c459f0d555dc39d47635e60318`, and Picco settings source `63d36467b7a2b7f73193b313e3b91ad5e06fb4c3`. The review confirms the 30 per-book fields, defaults and range checks match across the three source implementations. The only `WordSpacing` source-level difference is representation: C3 uses `WordSpacing::MAX_VALUE`, while S3/Picco use literal 8; all resolve to the same upper bound. No common `CrossPointSettings` default-expression differences were found.

The remaining device-global key differences are explicit: C3 persists per-item top/bottom status-bar overrides (default inherit), status-bar layout enable/configuration and zero-valued layout slots; Picco persists `slideSwitchAction` and its publisher-family ID fallback. These fields remain device-owned and must be preserved by device-specific serializers. Unknown JSON keys are not currently round-tripped by either per-book or global serializers; forward preservation remains undecided under C3's bounded-memory requirement. The review and correction that `showTop`/`showBottom` are derived `StatusBarSpec` outputs, not persisted settings fields, are recorded on [PR #4](https://github.com/toshio2011/folio-nooir/pull/4#issuecomment-7434690428) and [its addendum](https://github.com/toshio2011/folio-nooir/pull/4#issuecomment-7434699257).

The coordinated font boundary proposal persists only `FamilyId`. For each text run, shared resolution uses that family plus requested CSS weight/style to choose a transient `FaceId`; the adapter streams/reuses staged data and receives the face/provider generation. Do not preload all faces or persist a face index. S3/Picco retain optional glyph metric/bitmap/kerning/ligature hooks; those stay null and allocation-free on C3's bitmap fast path. This is a coordinated implementation proposal; source-level acceptance still requires fixtures for face ranking, fallback glyphs and metrics.

## Website trust and C3 budget

Workstream E issue [#2](https://github.com/toshio2011/nooir-website/issues/2) has a website transport proposal at commit `539d75f8847c29819fa325014fdde172c5a7745f`. It rejects hosted HTTPS access to the current unauthenticated local HTTP/WebSocket endpoints and asks the master/C3 owner to choose device-hosted browser-trusted HTTPS or an audited local relay. Pairing requires explicit consent/local confirmation, origin-bound short-lived sessions, revocation, challenge-bound identity/capabilities, and fail-closed version checks. No transport or online resource install is enabled by this audit.

Keep the C3 BLE admission thresholds unchanged. Any approved transport must reuse the current server/mode lifetime, avoid idle workers and repeated handshake allocations, and be measured for flash, static RAM, runtime heap, largest block and task stack before endpoints are enabled. The Website proposal explicitly leaves the transport/trust-anchor choice with the master.
