# Pro native-font family switch probe — 2026-12-03

## Scope and provenance

This is a diagnostic run against the preserved Pro CFF candidate built from firmware source `2756113f2ebd9e8c05cf33e817655f1883fa338f` (BIN SHA-256 `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08`). The current S3 branch is `f6526398ded1a61504f444e6be38075dd563e331`, which includes the later shared settings correction; this preserved image predates that source and cannot prove the current branch's persistence behavior. No production files or firmware were modified by the probe.

The disposable card staged the repository's DejaVuSans TTF and OpenDyslexic OTF/CFF fixtures. The Pro QEMU family tab selected DejaVuSans from the native-font registry while Reader was active. The firmware loaded `/.fonts/DejaVuSans/DejaVuSans.ttf` at 16 pt and rendered another page. This is a successful single UI-driven TTF family switch in Pro firmware QEMU; it does not prove preference persistence or family switching back.

## Persistence result

On leaving Text Settings, this preserved image logged `settings_save_phase=temp_validation read=1 parse=1 validation=0` and quarantined two invalid temporary settings files. The primary `/.crosspoint/settings.json` remained the original 127-byte fixture with `sdFontFamilyName: OpenDyslexic`. One failed temp contains the OpenDyslexic choice; the next contains `sdFontFamilyName: DejaVuSans`. Both include the newer `sleepTimeoutMinutes` key but omit the validator's required `fadingFix` identity. The timeout key itself has a supported legacy/current alternative; the missing display identity is what prevents semantic validation.

This shows the selected family rendered but did not persist on this older preserved firmware/fixture combination. It does not establish whether the cause is the old image, fixture initialization, or a remaining production serializer issue. The current branch contains the reviewed C3 settings correction, but a fresh S3 CFF build from `f6526398` could not be produced in this Cloud session: the pinned Espressif32 platform's Python dependency bootstrap exits 2 while attempting its internal `platformio` 6.1.19 URL dependency. TLS verification remained on; a verified GitHub request redirected to `codeload.github.com` successfully. The package metadata identifies the archive as `pioarduino-core`, while the platform bootstrap expects a package named `platformio`. No shared Cloud configuration or firmware source was changed to work around this mismatch.

The outer Python environment remains Python 3.12.14, pioarduino PlatformIO Core 6.2.0.post1 and semantic-version 2.10.0. The local ESP tool package was restored to esptool 5.1.2 after diagnostic package-resolution checks. Rebuild this candidate after the pinned platform environment is corrected, then repeat TTF↔CFF family changes, settings promotion, guest restart and preference restoration before classifying the save issue.

The probe's test script also initially waited for an activity-enter log after the font family was applied; the application correctly retained Reader under the Text Settings child, so no new Reader-enter line was emitted. That harness synchronization issue was identified without changing production navigation. The successful TTF load and page render are retained as diagnostic evidence only.

Sanitized logs, the original fixture, both rejected temporary documents, the unchanged primary settings file, family-list screenshot and exact source/firmware hashes are included in the private LFS bundle documented in [`S3_ARTIFACT_ARCHIVE.md`](../S3_ARTIFACT_ARCHIVE.md). This probe remains separate from the accepted Classic SDL2 CFF bundle and from the successful Pro 17-entry session evidence.

## Current-source follow-up — 2026-12-04

The historical failure above remains valid for the `2756113f` candidate and is not current-source acceptance. The current Pro image from `3faf4da184ea234276bcb5a8136676b8e16daa16` was built with the pinned toolchain and passed a UI-driven OpenDyslexic OTF/CFF → DejaVuSans TTF → OpenDyslexic OTF/CFF cycle. Both family writes passed temp readback/semantic validation and atomic primary promotion. Distinct body-page pixels confirmed TTF/CFF rendering, and a cold restart restored OpenDyslexic, 16 pt and saved spine/page 1/1. The page-body hash matched across restart; only the progress footer had a small pixel difference. Two stale section-cache parameter sets were invalidated and rebuilt successfully after font changes.

Exact source, BIN/ELF, QEMU logs/screenshots, settings and limitations are documented in [`S3_CURRENT_SOURCE_FONT_PERSISTENCE_2026-12-04.md`](../validation/S3_CURRENT_SOURCE_FONT_PERSISTENCE_2026-12-04.md) and independently recoverable from the private artifact archive. The package-name mismatch was an alias-only diagnostic; the actual pinned bootstrap path resolved. TLS remained enabled. No production behavior was changed by this probe.
