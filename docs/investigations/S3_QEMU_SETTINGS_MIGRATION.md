# S3 QEMU settings migration-save investigation

**Status: production root cause corrected in the C3-owned serializer, integrated into S3, and verified in Pro firmware QEMU for migration, atomic promotion, backup recovery, and cold restart.** Earlier Pro QEMU TTF, malformed-font fallback and CFF-OTF runs showed `settings_save_phase=temp_validation read=1 parse=1 validation=0`. A read-only FAT32 extraction confirmed the legacy input included `fadingFix: 1`, while the generated 2,419-byte failed temp omitted it. The main file was not replaced; no physical device was flashed.

The legacy fixture triggered migration but did not cause the defect. `CrossPointSettings::toJson()` serialized `getSettingsList()`, whose touch-profile UI filtering omitted `fadingFix`, while semantic validation required `orientation` and `fadingFix`. This was a production persistence defect on Pro, not an incomplete fixture. The shared C3 correction now separates persisted model fields from device-visible settings controls.

## Current Pro QEMU regression

`scripts/run_s3_pro_qemu_settings_persistence.py` is the repeatable regression. It creates a disposable 2050 MiB FAT32 image with `eink-qemu sd new`, places the legacy fixture at `/.crosspoint/settings.json`, and runs the exact matching Pro BIN/ELF in the X4 Pro QEMU machine. All card writes remain in `.cloud/qemu`. The script sets `XDG_DATA_HOME`, `XDG_CONFIG_HOME` and `XDG_CACHE_HOME` below `.cloud/qemu` before every CLI call.

The original writable-card failure was an XDG state-path issue: QEMU tried to create `/home/agent/.local/share/net.serialx.eink-qemu`, which is read-only in this Cloud image. `strace` showed `mkdir` failing with `EROFS`. Redirecting XDG state into the writable workspace allowed `sd new`, `ls`, `put`, `get`, `mkdir`, `rm` and guest card writes to succeed. No TLS or firmware-write safeguards were changed. A first manual fixture was also corrected from `/settings.json` to the production path `/.crosspoint/settings.json`; that initial run had not exercised migration.

Regression run on 2026-12-03 used eink-qemu 0.9.2 and the matching Pro firmware pair built from S3 source `30fd6f7b34f2aa8b58824ede5247d751c3b668dc` (BIN SHA-256 `19372ec04c272b4ccfebcb3c8326c454147bb57a48d247e5772ae9586d7cb5ea`; ELF SHA-256 `93ff1ef883431aaef05189528c40637596277f32faea40ae7517a71cf1d60c32`). The durable report has its verified hashes; rerun output stays workspace-local under `.cloud/qemu/runs` until archived.

All three cases passed:

1. Legacy migration: input read/parse/semantic validation passed, the temporary document passed readback validation, `primary_promoted_from_validated_temp` was logged, and RecentBooks rendered. Migrated main and backup JSON retained legacy identity fields and hidden device settings.
2. Cold restart: firmware selected the main candidate as valid, re-entered RecentBooks, and the main settings file remained byte-identical (SHA-256 `6a42ec2512e82efcd62c30373524f2ba240a3f01c6a2b710715127e868fb1d36`).
3. Backup recovery: with only `settings.json.bak` present on a separate disposable card, firmware logged `settings_candidate=bak ... validation=1`, selected `bak`, restored the main file and entered RecentBooks. Restored content matched the migrated primary JSON.

This is Pro firmware QEMU evidence; it is not physical storage validation. The reported 2 log error lines per boot are the expected unsupported virtual IMU / peripheral diagnostics and did not fail the run. Full logs and screenshots are retained in the evidence bundle referenced by `docs/S3_ARTIFACT_ARCHIVE.md`.

## Completed Pro guest fault-recovery and format gates

`python3 scripts/run_s3_pro_qemu_settings_faults.py` passed on the matching Pro firmware guest. The interrupted-file case stages a truncated `settings.json.tmp`, then proves boot rejected the temp while preserving the valid main JSON byte-for-byte. A second card contains malformed main plus a valid backup; firmware rejects main, selects backup, restores canonical main, and enters RecentBooks. This verifies boot recovery from the resulting interrupted/corrupt filesystem state; it does not inject power loss at every point during an active write.

`python3 scripts/run_s3_pro_qemu_reader_formats.py` passed EPUB, TXT, XTC, XTCH and CBZ page 1 rendering, page turn, Reader exit, guest cold restart on the same disposable SD image, RecentBooks reopen and page 2 restoration. EPUB/TXT/XTC/XTCH full-screen pixels match; CBZ's stable reader-body crop matches while logs confirm page 2 restoration. The evidence is indexed in the private archive and recovered from a fresh clone.

The persistence runner now creates its disposable legacy fixture under `.cloud/qemu` if missing. Both the runner and GitHub Actions create disposable XDG data, config and cache directories. Reproduction commands are in `docs/S3_CLOUD_BUILD.md`.

## Remaining investigation gates

The earlier Reader menu/UI setting gate was completed on current Pro source on 2026-12-03; the later native-family case is recorded below. Keep host CTest interruption and atomic-replace evidence distinct from emulator guest recovery. Physical card fault/power-loss behavior remains unvalidated.

QEMU observations are not physical storage validation; `flash_performed=false`.

## 2026-12-03 original diagnosis

Read-only FAT32 inspection now resolves the production-versus-fixture question: the source fixture includes `fadingFix`, but the failed temporary document generated by Pro omits it. The exact log status is `read=1 parse=1 validation=0`. Atomic replacement is never attempted; this is not evidence that atomic rename itself failed. The shared serializer's use of a UI-filtered settings list is the production defect. Existing Reader exit/reopen tests do not prove restart durability of migrated settings.

The C3 cloud-continuation branch was subsequently updated with the shared correction; current branch head inspected read-only is `49ac1b599abda1171fe76df6307feba08ba8496b`.

## Shared correction and S3 integration

C3 published exact shared fix `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5`; S3 integrated that commit as `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`. Serialization and deserialization use the unfiltered persisted model catalog. Device settings and web views apply centralized capability filtering separately. Pro frontlight fields remain in the S3 descriptors, and Classic's unsupported tilt control stays hidden. The validator was not weakened; `fadingFix` remains required.

Host regression additions cover current and legacy values on touch and non-touch profiles, preservation of hidden fields, required-field rejection, temp readback verification, atomic promotion, backup recovery, interrupted-write preservation and repeated boot/restart reads. C3 reports 866/866 host checks before publication. S3 Actions run `47035220774` passed the corrected full regression 732/732 and Classic SDL2 five-format Reader lifecycle. The earlier 731/732 result exposed a CMake Python-interpreter registration issue, which is fixed by explicit interpreter discovery.

The previous `EROFS` statement is superseded by the 2026-12-03 result above. No physical storage validation or device flashing is claimed.

## Current-source typography persistence — 2026-12-04

The Pro image built from `3faf4da184ea234276bcb5a8136676b8e16daa16` passed the 14→16 pt UI reflow case and OpenDyslexic OTF/CFF → DejaVuSans TTF → OpenDyslexic OTF/CFF family changes. Both font selections passed temp validation/readback and atomic primary promotion. The cold guest restart restored OpenDyslexic, 16 pt and spine/page 1/1; page-body SHA-256 matched before/after restart. The two stale section-cache entries observed after family changes were invalidated, removed and rebuilt. Exact logs and hashes are in `docs/validation/S3_CURRENT_SOURCE_FONT_PERSISTENCE_2026-12-04.md` and the private LFS checkpoint.

This resolves the current-source settings persistence gate. The old `2756113f` failure remains accurate for that candidate and is not used as a current-source regression result. The tests recover from resulting interrupted/corrupt filesystem states; they do not cut power during every write phase or establish physical card behavior.
