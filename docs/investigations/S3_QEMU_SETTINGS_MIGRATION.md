# S3 QEMU settings migration-save investigation

**Status: OPEN; fixture-specificity not established.** Pro QEMU TTF, malformed-font fallback and CFF-OTF runs log `Resaving settings to update format`, followed by `settings_save_phase=temp_validation_failed` and failure to resave `/.crosspoint/settings.json`. Runs then continue into RecentBooks/Reader and render pages. No physical device was flashed.

The disposable QEMU fixtures contain only a small subset of settings fields plus `sdFontFamilyName`. The loader in `src/CrossPointSettings.cpp` detects older/missing or normalized fields and requests a save. The failure occurs at temporary-file read/parse/validation, before an atomic replace; therefore the log does not establish whether a complete production settings document also fails.

## Reproduction and diagnosis gates

1. Preserve the current passing QEMU run logs and fixtures. Add a valid current-schema settings fixture produced by the pinned C3/1.6.8 serializer or the exact current S3 serializer, plus legacy fixtures for each supported migration.
2. Add checks that compare parsed settings before/after migration, temporary write/readback, validation, replacement, backup behavior and restart-load semantics. Keep writes inside a disposable virtual SD image.
3. Run legacy-minimal, complete-current, malformed and interrupted-write cases. Record each persistence phase and whether the original file remains intact.
4. If the minimal fixtures alone fail, fix fixture generation and retain a regression showing valid settings persist. If complete production-shaped settings also fail, isolate the field/value or serializer round-trip defect and fix the shared owner path without changing unrelated firmware behavior.
5. Extend Pro QEMU automation to power-cycle/restart the guest, confirm settings source and migrated values, and reopen the Reader/font family. Keep `flash_performed=false`.

Do not claim persistent settings migration or restart validation until those cases pass. QEMU observations are not physical storage validation.
