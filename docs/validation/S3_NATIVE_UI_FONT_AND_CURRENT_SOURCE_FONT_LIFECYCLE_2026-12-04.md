# S3 native UI font integration and current-source lifecycle — 2026-12-04

## Source and build provenance

- Branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Firmware source commit: `91aa1dab7c387cf0b006d1b9fe3d9f7d15a8eea8`.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Toolchain: Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, esptool 5.1.2 and Xtensa 14.2.0+20251107.
- PlatformIO downloads used the verified system CA bundle; TLS checking stayed enabled. All build outputs and temporary simulator state stayed under the Cloud workspace.

## Current firmware output

| Target | BIN SHA-256 | ELF SHA-256 | Application slot | Static RAM |
|---|---|---|---:|---:|
| Pro `nooir167_x4pro_ble_exp` | `f55089b9cf6c6928b907973e62b169c5330eb4cc3e09026dc4ee7c8bb7927367` | `35dff96edb3a01929a2be95dfac0c4faf9665459d6d3d9620ef9fb15275743ab` | 6,209,074 / 6,553,600 B (94.7%); 344,526 B free | 99,164 / 327,680 B (30.3%) |
| Classic `nooir167_x4classic_ble_exp` | `547c0f5aa6e82a739634b2685c10d6dc9933fa6c1ee45137a9c2b7ca826a9dd8` | `8805817eb5a115a4a2b5f1e1322b48571fa8225a5db10a7b0a740d54c17bf43a` | 6,198,899 / 6,553,600 B (94.6%); 354,701 B free | 99,004 / 327,680 B (30.2%) |

Dedicated linker IRAM is 16,384 / 16,384 B in each profile. This is the dedicated IRAM region, not total IRAM/DIRAM attribution. The application partitions were unchanged. Full BIN/ELF pairs, linker maps, build logs, tool metadata and checksums are preserved in the private archive bundle listed in `docs/S3_ARTIFACT_ARCHIVE.md`.

Linker-map SHA-256 before path normalization: Pro `2537ea01b33b721910e223e7fa18fc76d14ae65335e601b39bd65a5c7f92843a`; Classic `479da378b42aac039ea7787a513584750f12ff88bcbacfa852bdd15620299420`.

DIRAM use is 184,426 / 341,760 B on Pro and 183,791 / 341,760 B on Classic; dedicated IRAM remains fully occupied by 15,356 B `.text` plus 1,028 B vectors. Relative to the `3faf4da1` build record, the UI role path adds 1,736 B to Pro app use and 1,764 B to Classic app use; static RAM is unchanged. Current app-slot headroom is 344,526 B (Pro) and 354,701 B (Classic). This modest cost preserves the full existing feature set and avoids separate 64-KiB glyph-bitmap caches for UI roles. No partition or writer policy changed.

## Fresh isolated Pro QEMU regression

The family-switch runner now establishes its starting font and size through the Reader settings UI. Its earlier version staged `settings.json` on the virtual SD card and assumed the firmware would use it as its startup settings store; a cold QEMU instance correctly started with an empty application settings store. That test-fixture assumption made the first font assertion depend on previously retained emulator state. With disposable XDG data/config/cache paths, a cold-start run on the exact `91aa1dab` Pro BIN/ELF pair now selected OpenDyslexic CFF at 16 pt in the guest, switched to DejaVuSans TTF and back, and cold-restarted from the writable SD image.

The isolated run passed font-distinct page pixel checks, settings temporary-file validation and atomic promotion, three stale section-cache invalidations/rebuilds, persisted `sdFontFamilyName=OpenDyslexic` and `fontSize=2`, and reading-position recovery. The page-body SHA-256 before shutdown and after restart matched (`7d601cc6d561e21ea3d997f752ec3efe5e322fd6c012423e2c6485ab3cd2e787`). There were no QEMU guest crash assertions. This does not validate per-book preferences, publisher fonts, physical touch/display, or physical PSRAM. Evidence was captured under `.cloud/evidence/pro-native-font-fresh-xdg-3-91aa1dab-20261204T0300Z` and is preserved in the private archive record.

## Implemented S3 native UI path

S3 native scalable font families can now be selected for UI roles without an exact legacy `.cpfont` 8/10/12 pt pack. The S3 UI font manager loads the selected TTF/static OTF/CFF face at the requested 8, 10 and 12 pt sizes, while C3/stock compatibility continues to require the existing `.cpfont` sizes. UI instances disable their own native glyph-bitmap arena because those roles are low frequency; Reader font instances retain the existing bounded glyph cache. Per-style built-in fallbacks and the existing Arabic/CJK routes remain available where registered; generic fallback for every unsupported Unicode codepoint is not claimed.

Classic CFF-profile SDL2 host validation found OpenDyslexic, loaded it for custom UI roles, confirmed the low-frequency UI cache was disabled and produced a home screenshot with pixels different from the built-in font. A second run selected Arabic localization with the same native UI face; the UI screenshot hash was `5104227b81d575dd5aa9c2c2872ecce7fd19f1eddd58e0a0cc8243b93a031ef3`, and no missing-glyph diagnostics were emitted, validating the existing Arabic fallback route. A deterministic invalid OTF was then rejected, the invalid persisted family was cleared after a validated settings save, and the home screenshot exactly matched the built-in fallback (`db3953f07f2970264c3ae866a324e555bb57c62d0e51871f8afb962c7ee8c911`). These are Classic SDL2 host results only. Simulator SHA-256 `e08b02f933a565912890b33bee43290204c2c2dc61a7b0e1ad4b5436658f51d8`; OTF/CFF fixture SHA-256 `215f0b29780dbafa8c02f2f22118fb9e2ab6b27b6686e3f13c8754041a035f64`; English-native screenshot hash `d895f0723a4a77e38fb7cd9bf1bc836254c5abdb54ddfc97e9f6a558dcbcfbcd`.

The separate CMake/CTest host suite passed 733/733, including the new S3-only compatibility case and unchanged legacy gate. Pro and Classic firmware targets both compiled successfully.

## Current Pro firmware-QEMU regression

The exact Pro BIN/ELF pair above passed UI-driven switching OpenDyslexic static OTF/CFF → DejaVuSans TTF → OpenDyslexic static OTF/CFF. Both settings changes passed temporary-file validation and promotion. Rendered page pixels distinguished the selected faces; stale section-cache entries were invalidated and rebuilt. After a cold guest restart, the selected CFF family, 16 pt size and spine/page position were restored. The page-body SHA-256 was identical before shutdown and after restart: `7d601cc6d561e21ea3d997f752ec3efe5e322fd6c012423e2c6485ab3cd2e787`. Two expected stale-cache invalidations were observed. Full sanitized run data is in the private artifact bundle.

## Durable artifact retrieval

The bundle is stored in the private Git LFS archive at `folio-nooir/s3/checkpoints/2026-12-04-native-ui-font-91aa1dab/bundle.zip`; size 102,431,562 bytes; SHA-256/LFS OID `01536f5a981dca3e3262212f73875971a3ec69d7df0d70f0c9a13d45da10263e`. Staged-pointer verification passed before archive payload commit `8ebaa47b730774904bfae5c166c6e104c0415778`. A fresh depth-one clone verified the sidecar, ZIP and all 52 inner hashes. The updated index/recovery record is archive commit `ad031b732d9143cf8d4ab9187afd63ba8d747eb4`.

The Arabic fallback screenshot, report, sanitized log and runner copy are preserved separately at `folio-nooir/s3/validation/2026-12-04-classic-native-ui-arabic-fallback/evidence.zip`, 10,732 bytes, SHA-256/LFS OID `49fb02a957571be9221d760a8efa1bf8fbb6aeb95f1e724764b24988fe4b6360`. Fresh-clone recovery verified ZIP integrity and all four embedded hashes at payload commit `8fe00b0cf9b7c232d212fa3a0c3494a1174116c1`; archive index/recovery commit `60fedcaa76c63ee67f99fbdaa6aa3b0529451aa7`.

The malformed UI font rejection, settings cleanup and built-in render comparison are separately archived at `folio-nooir/s3/validation/2026-12-04-classic-native-ui-malformed-font/evidence.zip`, 15,715 bytes, SHA-256/LFS OID `19b6c0403602e262b7f8021c018d97fd693ddd405823da646b42266f6e61b00c`. A fresh clone at payload commit `35bca88c556608f5b44e1ee376aef81b5c1c8cb9` passed ZIP integrity and all five inner hashes; archive index/recovery commit `ad864006b85bc4ebf8a7754b7c3bdf8a4605da04`.

This is firmware QEMU evidence, not a physical Pro display, touch, SD, PSRAM or power result. Classic UI/font evidence is SDL2 host simulation, not Classic firmware QEMU or physical validation.

## Publisher font contract and limits

Publisher-embedded EPUB fonts are not yet implemented. The current shared EPUB CSS parser still ignores `@font-face`; the S3 registry accepts one external SD face path per family. S3 does not introduce a competing CSS parser, publisher catalog or per-book preference store. The C3/1.6.8 owner must define stable resource/family metadata and per-book selection semantics; S3 will own bounded streamed-face handles, native rendering, PSRAM glyph quotas and Reader/sleep/USB/SD cleanup behind that contract. Required contract fields and safety constraints are in [`S3_PUBLISHER_EMBEDDED_FONT_INTEGRATION_2026-12-04.md`](../investigations/S3_PUBLISHER_EMBEDDED_FONT_INTEGRATION_2026-12-04.md).

Still open: publisher font extraction and selection, malformed publisher/Reader face recovery, generic unsupported-codepoint fallback beyond the tested Arabic UI route, broader mixed-script coverage, multiple embedded families/styles, cache limits across multiple families, per-book preferences, font cleanup across sleep/USB/SD transitions, longer current-source memory trend and physical PSRAM/display acceptance. The refreshed C3 continuation at `3e23c6555094ef0e1a04a03f997e06576064a265` continues to assign S3 native font and PSRAM adapters to this workstream while retaining C3 ownership of shared models; no stable publisher-font catalog or per-book native-face contract is published there. No physical firmware write, stable merge, public release or firmware-write safeguard change occurred.
