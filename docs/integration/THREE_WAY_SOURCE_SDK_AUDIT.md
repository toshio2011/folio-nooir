# Three-way source and SDK audit

Audit inputs are the frozen commits in [FOLIO_NOOIR_1.6.8_UNIFIED_INTEGRATION.md](FOLIO_NOOIR_1.6.8_UNIFIED_INTEGRATION.md). All comparisons below were made locally against those exact trees; no source tree was merged or rewritten.

## Source ancestry and changed-file inventory

| Pair | Merge base | Commits unique to each side | Changed paths |
| --- | --- | ---: | ---: |
| C3 `13ec6a5103ba819690e6c80f69c19031da567e13` / S3 `4eae0d356ed1875c52c9666497bd3fa9ec0a2afc` | `5696a555f9f741e8b80c7360d26a74129750610d` | 129 / 132 | 569 |
| C3 / Picco `e2d9e906b9e06e412023aec77b368a1d4b0290fc` | `5696a555f9f741e8b80c7360d26a74129750610d` | 129 / 207 | 554 |
| S3 / Picco | `b3abc55c796ed64bd7efa778b4e445eb3aa4b869` | 78 / 153 | 187 |

The comparison results are reproducible from the commit IDs above. `THREE_WAY_AUDIT_MANIFEST.json` records every changed path and status for all three pairings. Broad file counts do not represent independent features; shared ancestor work and docs/tests account for much of the history.

## Change-family classification

Counts are per pair and a path is assigned to one primary family. The full path-level record is in the JSON manifest.

| Pair | Application / engine | HAL | Build / SDK / tooling | Tests / fixtures | Docs / licenses | Other |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| C3 → S3 | 225 | 9 | 78 | 154 | 94 | 9 |
| C3 → Picco | 231 | 9 | 76 | 156 | 73 | 9 |
| S3 → Picco | 45 | 6 | 41 | 42 | 53 | 0 |

## Overlap review and integration decisions

- `platformio.ini`, `.gitmodules`, build scripts and SDK scripts conflict at the build boundary. Keep the C3 production/QEMU profiles, custom SDK config, patch chain, source filters and toolchain intact. Add S3 targets as separate profiles only after their dependencies and source exclusions are reviewed. Picco gets its own target and exact output name.
- `src/main.cpp` and `lib/hal/HalGPIO.cpp` conflict at device startup and identification. Preserve runtime X3/X4 detection on C3. S3 must initialize the board controller before S3 inputs claim pins and must not run the C3 I2C fingerprint. Picco's GPIO6 switch and IMU lifecycle stay inside its adapter.
- `lib/hal/HalStorage.cpp` and SDK `SDCardManager` APIs differ. Keep C3 checked-read, SPI fallback/array path, Lite partial redraw/cache ownership. Carry S3 USB mass-storage ownership transfer only behind its capability, with sync/detach/reattach recovery. Preserve Picco HalFile close/flush ownership and SD/USB arbitration.
- `src/activities/reader/EpubReaderActivity.*` and settings overlap because the app and renderer evolved in parallel. Keep shared reader actions, stable setting IDs, per-book publisher-font family persistence and a single reflow. S3/Picco provide callbacks to their existing streamed native-font sources; C3 compiles those providers out and keeps bitmap rendering.
- `lib/GfxRenderer/GfxRenderer.cpp` has divergent rendering/memory assumptions. Retain C3 one-buffer and bounded bitmap paths; keep native-font, grayscale and PSRAM allocations behind S3-only compile-time capability boundaries with explicit reclamation.
- `src/CrossPointSettings.h` and persistence paths must retain unknown/hidden fields and existing migrations. Reconcile by stable field IDs and atomic/backup recovery tests; never replace the settings schema wholesale.
- `partitions.csv` and `partitions_picco.csv` are separate contracts. Keep C3/X4/X3 and S3 layouts attached to their reviewed targets; Picco app offset and partition sizes are preserved. No partition change is included in this increment.
- `scripts/firmware_output.py`, OTA identity and output names are separate from hardware initialization. Preserve the existing C3 identity and per-device S3/Picco asset names and write guards.

## SDK audit

| Use | Gitlink | Pin | Relation / finding |
| --- | --- | --- | --- |
| C3 `freeink-sdk` | `freeink-sdk` | `958720659ea289ae325e83db20049d0ea844800d` | C3 integration pin. It has X3/X4 runtime selection; it does not expose the newer X4 Classic/Picco device set at this tree. |
| S3/Picco `freeink-sdk-s3` | `freeink-sdk-s3` | `4d01f71ec5f322987cad4a309684ae2f6f6dc047` | Separate S3/Picco pin. It is 671 commits ahead of the C3 pin from common SDK ancestor `a485dc46ef5fb2283e4bdb674002ddbef97a9268`; the C3 pin is one commit ahead of that ancestor. This is a substantial API/build delta, not a safe gitlink update. |

The S3/Picco SDK adds X4 Pro, X4 Classic and Picco board profiles, S3 display/controller paths, touch/tilt/frontlight/MSC behavior, streamed native font support, and related resource ownership APIs. The integration must preserve both pins until application/HAL source has been adapted and each target compiles independently. The SDK patch sets and PlatformIO library graphs also differ; no patch or dependency has been removed in this audit.

## Evidence-backed architecture boundary

The C3 FreeInk SDK's `BoardConfig` already separates board data from generic drivers and documents X3/X4 runtime selection. The S3/Picco SDK adds compile-time S3 board composition. The shared Nooir application therefore owns stable models, settings and reader behavior; HAL adapters own pins, controller init, storage ownership and power. The first source slice implements only model/MCU/memory/rendering traits and deliberately leaves those hardware policies to later reviewed slices.

## Remaining audit limits

- The source and SDK deltas are complete at the frozen revisions, but each individual shared-ancestor-derived hunk is not independently feature-accepted. The inventory is exhaustive by path; the overlap list above records the files requiring manual three-way integration.
- No SDK version was changed and no new firmware profile has been built yet.
- Runtime memory, stack, equivalent-book latency, CBZ prefetch, 400+ library, BLE/Web/sleep and power baselines remain pending on matched device/profile setups. Do not set hard performance regression thresholds from the current flash/static-RAM records.
- CrossPoint/CrossInk and SDK patterns are reference material only; Nooir provenance and behavior remain authoritative.

## Refreshed implementation checkpoints

The immutable audit above remains the frozen baseline. The refreshed exhaustive path comparison is stored in [CURRENT_THREE_WAY_AUDIT.json](CURRENT_THREE_WAY_AUDIT.json): C3 shared source `411c16681164cac1b65a1e2fb045aafb655c65fd`, S3 report tip `18f71dcbb1fd40c459f0d555dc39d47635e60318` (last validated firmware source `433440dcb361b14f43d4cbab79e7b7fef1e68751`), and Picco `afe450b824d3237809b568118f512a73debe8bd8` (chooser/store forward-port at `a36bf2ea58602ff07d0d86ad0a02343b8c83129b`, S-1 fixes at `63d36467`, and cold-restart evidence fixes). The integration report checkpoint `c5d0178` carries the C3 997/997 host result. Picco's `63d36467` includes two production-store behavior changes; the later evidence commits do not change firmware or SDK gitlinks.

| Pair at refreshed checkpoints | Merge base | Changed paths between heads | Paths unique from base (left / right) | Main overlapping boundaries |
| --- | --- | ---: | ---: | --- |
| C3 / S3 | `5696a555f9f741e8b80c7360d26a74129750610d` | 583 | 430 / 364 | `platformio.ini`, `.gitmodules`, `main.cpp`, `HalStorage.cpp`, `ReaderPersonalizationStore`, Reader activity, profile identity/input, native font/renderer, tests and reports |
| C3 / Picco | `5696a555f9f741e8b80c7360d26a74129750610d` | 568 | 430 / 339 | The same shared Reader/settings/HAL boundaries plus Picco partition and Picco hardware lifecycle |
| S3 / Picco | `b3abc55c796ed64bd7efa778b4e445eb3aa4b869` | 210 | 223 / 194 | Picco build target/partition, Reader chooser/store forwarding, input and HAL lifecycle |

These are complete path-set comparisons with add/modify/delete counts and a family label for every changed path; see the JSON for the exact inventory. They do not certify every hunk. Keep the existing overlap review as the semantic intake gate. Current active refs retain the same SDK gitlinks as the frozen audit: C3 `freeink-sdk@958720659ea289ae325e83db20049d0ea844800d`; S3 and Picco `freeink-sdk-s3@4d01f71ec5f322987cad4a309684ae2f6f6dc047`. They share ancestor `a485dc46ef5fb2283e4bdb674002ddbef97a9268`; there is 1 C3-only commit and 671 S3/Picco-only commits. Do not collapse the pins.

Current semantic reconciliation supersedes several stale statements in earlier intake notes:

- C3/S3/Picco schema-v1 Reader snapshots have matching 30 fields/defaults and matching WordSpacing max 8. No shared global default-expression difference was found. Device-global fields differ: C3 has status-bar layout/override values; Picco stores slide-switch action and publisher-family fallback. Picco's settings fix preserves missing optional SD font inheritance and writes explicit family ID 0; exact CI is pending and shared-tree adoption remains open.
- Picco's current forward-port consumes the shared store and chooser, keeps its old profile-wide font-family ID as fallback for books without a profile, and uses the S3 streamed native-font session. Its exact Actions must pass cold-restart/heap evidence before this intake is marked accepted.
- S3/Picco styling remains a real shared dependency: the session currently selects a single 400/normal resource and synthesizes styles. The bounded common catalog already tracks separate CSS face weights/styles, but session staging must reconcile those faces without unbounded memory. Optional S3 `EpdFont` glyph metric/bitmap/kerning/ligature callbacks and missing-glyph fallback remain mandatory adapter capabilities; C3 must stay on its bitmap/null-provider path.
- Website branch `codex/nooir-tools-parity` (`174afa740490dcb813a87cf1d222baf8db98ea37`) has mock-only companion UI and a transport proposal (`539d75f8847c29819fa325014fdde172c5a7745f`); WebKit CI passed at `47490442608`. It does not call firmware. Pairing transport/key lifecycle ownership is still a master decision; legacy HTTP/WS is not trusted pairing.

## Shared-source profile build increment

Integration commit `0e33056cd02d93a9aa6bd7482fe2551214eea499` adds a second, exact S3 SDK gitlink and independent Pro, Classic and Picco PlatformIO profiles on the same integration source revision. The Picco profile imports stock `partitions_picco.csv`; all three S3 profiles use upload/erase guards. Workflow run `47496156586` found that the pinned S3 SDK lacks C3's `SDCardManager::readFileChecked()` and that a redundant unflag strips `CROSSPOINT_VERSION`. Compatibility checkpoint `33840b4` supplied the bounded locked S3 read and removed the unflag; exact-source run `47497643889` then passed host regression and got all S3 profiles past those errors, but found `NearbyTransfer.h` missing from S3 `lib_deps`. The S3 SDK contains the public-compatible library at its own pinned path; its implementation adds Wi-Fi radio ownership checks (reuse connected STA only on the same channel; refuse other active modes). Integration source `30ea4e7` adds that dependency only to S3 profiles. A four-profile candidate still requires all profile builds to pass at one source SHA.
