# C3 shared settings persistence fix for S3 integration

**Status:** C3-owned correction prepared and published on the Folio Nooir 1.6.8 continuation branch. The S3 branch is unchanged.

## S3 finding

The S3 workstream recorded the production serializer/validator mismatch in `docs/investigations/S3_QEMU_SETTINGS_MIGRATION.md` at checkpoint `7d305b2f8a302a210f4b93c312caaf9b94efcb8e` on branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.

`CrossPointSettings::toJson()` serialized from the effective settings list. That list omits `fadingFix` on touch-enabled profiles, while `PersistableStoreBase::isSemanticallyValidSettingsDocument()` requires `orientation` and `fadingFix`. The generated JSON parsed successfully but failed semantic validation before atomic replacement.

## Exact C3 integration commit

- Repository: `toshio2011/folio-nooir`.
- Branch: `codex/folio-nooir-1.6.8-cloud-continuation-2026-12-02`.
- Source commit: `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5`.
- Parent: `4e76082cbdbca26632fbb0d2fa1902c85a220633`.
- Cherry-pick exactly this commit into the S3 workstream after review. Do not copy a later cloud/simulator commit or merge the branches as part of this integration.

The commit changes the shared model catalog and settings serializer/deserializer, the centralized control capability policy used by device UI and web API, and focused tests. It does not change device UI intent: controls remain hidden and unwritable when unsupported. The static model descriptor list now always contains `touchReaderControls`, `frontButtonFollowOrientation`, `fadingFix`, and `tiltPageTurn`; only UI and web views use touch/IMU capabilities to filter them. Serializer/deserializer walks the persisted list independently of visible options. The sleep-screen enum still uses its explicit compatibility mapping.

## Compatibility and recovery guarantees

- Current and legacy JSON shapes retain their existing identity requirements; `fadingFix` remains required by semantic validation. The validator was not weakened.
- Touch and non-touch documents preserve both hidden and visible control values through load/restart. An X3-style IMU field remains in persistent storage on a model that does not expose tilt control.
- Malformed, wrong-root, and incompatible documents remain rejected and preserved. Missing `fadingFix` is incompatible, not evidence of complete corruption that authorizes an automatic reset.
- The existing temp-file validation, atomic promotion, backup retention/recovery, and interrupted-write behavior are unchanged.
- Web GET omits unsupported controls. Web POST rejects unsupported keys before applying any setting.

## Audit and evidence

The SettingsList hardware-filter audit covers four fields: touch-reader controls, front-button-follow-orientation, sunlight-fading-fix, and tilt-page-turn. No other touch/IMU-conditional field is omitted from the shared model catalog. Device visibility now goes through `SettingsControlAvailability` in the device settings activity, effective descriptor builder, and web API.

The clean task Cloud host regression passed **866/866** tests against the source worktree before publication, including the new profile capability tests, current/legacy document fixtures, missing-field rejection, malformed document handling, restart reads and the existing interrupted-write/backup-recovery cases. GitHub Actions run `47061502034` passed **866/866** host tests, the Original X4 C3 firmware compile, and a C3 QEMU boot at descendant commit `66319727c7c215d737c169fe68b790d23cda20ad`. The descendant is 21 commits ahead of the integration fix; GitHub's compare shows no settings source files changed between the exact integration commit and tested descendant. This validates the shared C3 correction on the tested descendant. It does not run the S3 migration QEMU scenario, build the S3 branch, or establish physical-device behavior. No S3 build, physical board test, or firmware flash is claimed here.

After cherry-pick, S3 acceptance is to run the settings migration QEMU scenario on both touch and non-touch capability profiles, verify current and legacy settings survive boot/restart, check unsupported controls remain hidden, and confirm interrupted replacement still recovers the previous complete document.
