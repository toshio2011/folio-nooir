# Pro native CFF 33-entry firmware-QEMU session — 2026-12-03

## Provenance

- S3 source/documentation checkout: `357a4dc065d8e0d01238bd9ebe5d9d1f7f47612c` on `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Firmware source: preserved CFF candidate from `2756113f2ebd9e8c05cf33e817655f1883fa338f`.
- Pro BIN SHA-256 `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08`; ELF SHA-256 `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445`.
- SDK gitlinks: base `958720659ea289ae325e83db20049d0ea844800d`; S3 `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Emulator: eink-qemu 0.9.2, X4 Pro / UC8279-68. The runner verified the preserved candidate BIN hash and isolated QEMU/XDG/SD state. It did not rebuild or write firmware.
- Runner: [`run_s3_pro_qemu_native_font_long_session.py`](../../scripts/run_s3_pro_qemu_native_font_long_session.py), SHA-256 `00456c0fbe867dda663e24a46f728dff016316a13059e394b9ffef8288ad77b8` (16-cycle limit).

## Result

One firmware-QEMU guest ran for 235 seconds. The 16-cycle configuration completed 33 Reader entries/activity destructions, 34 page turns, repeated switches between two EPUB paths, and UI-driven 16→18 pt reflow. Both books were present in Recent Books at the end. All runner assertions passed, with no Guru Meditation or abort.

| Measurement | Result |
| --- | ---: |
| Reader entries / destructions | 33 / 33 |
| Page turns | 34 |
| Page-render timing | 68 samples; 1,248–5,185 ms; median 2,162.5 ms |
| Internal free heap at Reader exit | 197,736–198,304 B |
| Largest internal block at Reader exit | 147,444 B for all 33 exits |
| Minimum internal free heap | 168,504 B |
| PSRAM free across captured heap snapshots | 7,253,804–7,670,028 B |
| Largest PSRAM block across snapshots | 7,242,360–7,435,172 B |
| Minimum PSRAM free | 7,189,724 B |
| Native CFF cache occupancy at teardown | 22–53 of 64 slots; no eviction in these smaller fixtures |

Reader-exit heap varied by 568 bytes across the entire run while the largest block stayed fixed. The per-session minimum internal free heap varied by 284 bytes across teardown samples. These observations show no progressive loss in this workload, but QEMU is not a physical allocator/fragmentation qualification and 33 lifecycles do not establish unrestricted-duration stability. The separate Latin-1 cache stress report demonstrates saturation and eviction; it is not mixed into this run because these two books do not fill the cache.

## Known candidate/fixture behavior

This older preserved image predates the integrated settings serialization correction. The run logged settings temporary-file semantic-validation failure while exiting Text Settings, so the 18 pt preference was rendered but not proven persistent. It also logged a stale section-cache parameter mismatch; the firmware invalidated that cache entry and rebuilt the section, then continued. The QEMU fixture reports no SDK gyro and has a startup settings migration error. These expected legacy/fixture diagnostics were not suppressed; this run must not be used as evidence for settings durability or clean production logs.

## Evidence and limits

The prepared evidence payload is 417,627 bytes, SHA-256 `07e6a9815b037a2ebc5b4c64bdd805dbe611f2020c23f6dff89451f50ff372fe`, at the intended private archive path `folio-nooir/s3/validation/2026-12-03-pro-native-font-33-entry-long-session/evidence.zip`. The local archive commit is `bec3d6d059c0b295d02327d0f4e50fdad2b90d7e`; publishing and fresh-clone retrieval are pending because this Cloud session lacks GitHub write credentials for the archive repository. The bundle contains sanitized guest/runner logs, QEMU steps, selected heap snapshots, screenshots, Recent Books state, fixture/font assets, exact runner and embedded checksums. It excludes the 2,050 MiB disposable SD image and firmware files already stored in the checkpoint bundle. The local archive worktree and prepared bundle remain under ignored `.cloud/`; do not treat this as durable recovery until upload and fresh-clone checks complete.

This run uses one external OTF family and two small EPUBs. Publisher-embedded fonts, multiple font-family switching, broader glyph sets, missing-glyph fallback, larger books, and font ownership through sleep/USB/SD remain open. Classic firmware-QEMU behavior is still limited by the absence of an X4 Classic machine in eink-qemu 0.9.2; Classic CFF remains SDL2 host evidence.
