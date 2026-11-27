# Do Not Repeat — Folio Nooir

Updated 2026-11-26. Read `HANDOFF.md`, `PROJECT_CONTEXT.md`, and the active roadmap before starting work. The earlier 1.6.7 items below remain historical guardrails.

- Preserve `_04` BIN/ELF; never rebuild over them. Hashes and provenance are in `docs/milestones/FOLIO_NOOIR_1.6.7_X4_BLE_MILESTONE_2026-11-20.md`.
- The owner reports physical repeated EPUB BLE recovery on the original X4. Do not repeat the `_03` pre-fix test or describe it as `_04`. The saved raw COM3 file with three runtime floor faults is the pre-fix evidence; the raw post-fix _04 capture is not present in the workspace.
- Do not use `b846e155` as source-commit proof. The `_04` build uses content manifest provenance, not Git commit provenance.
- `_02` automatic idle admission, `_03` phase-aware budgets, and `_04` proactive suspension plus post-render cleanup rearming are cumulative; do not restart manual-arm or 12-byte threshold investigations.
- Preserve idle EPUB thresholds (104,448 B free / 36,852 B largest), post-start floors (32 KiB / 16 KiB), strict simultaneous-render threshold (108,544 B / 59,392 B), existing NimBLE pools, worker ownership and confirmed teardown. No speculative threshold or pool changes.
- Continuous EPUB BLE remains unproven as an always-available mode; the demonstrated approach is adaptive disconnect/render/reconnect. Do not claim 20 consecutive turns in one session until measured on the final image.
- Keep no-device Interrupt-WDT and partial NimBLE-init rollback open; do not claim the lifecycle is release-safe from source tests alone.
- Public 1.6.7 refinement branch changes after official 1.6.6 are documentation-only. The isolated _04 cumulative firmware source is the integration input; do not blindly merge old experiments.
- FreeInk `958720659ea289ae325e83db20049d0ea844800d` is the reproducible base; the four-file Nooir patch is maintained in this repository and applied by the pre-build hook. Do not switch to a different SDK branch or silently discard the patch.
- Do not integrate the rejected EPUB cache probe, status bars, Classic/Pro, S3/Web Emulator, or MihonNooir into the original-X4 branch.
- The `NooirSdSpiDiagnostics.h` memory-policy test import failure is a known missing-header coverage issue in both baseline and candidate. Do not report the entire suite as green. CMake/native tests were not run in the last isolated review because CMake was unavailable.
- Keep EB4D, `_02`, `_03`, `_04`, SD/profile data and stable 1.6.6 artifacts untouched. No flash, tag, merge to main or public release without separate approval.

- The final integrated validation image is based on source commit `ad0f269d13aed74d535c619588e1b3bde4f4ecbc`, not the `_04` manifest-only snapshot. It was compiled with NimBLE-Arduino 2.5.1; 2.5.2 was a preliminary unqualified resolution and must not be reused for parity claims.
- Full PIO build succeeded after directing `NOOIR_FIRMWARE_OUTPUT` to a unique path. The default `artifacts/firmware.bin` collision guard intentionally refused overwrite; do not disable that guard or overwrite it. The final BIN/ELF hashes and image checks are in `docs/integration/NOOIR_1.6.7_BUILD_RECORD_2026-11-20.md`.
- The new integrated BIN has not been flashed or physically tested. Do not transfer `_04` owner-reported hardware evidence to it; the post-fix raw `_04` COM3 capture remains unavailable.
- No-device watchdog and partial NimBLE initialization rollback remain unresolved. Do not call the branch or image release-stable.

## 2026-11-24 — migration and documentation sync

- Keep D: authoritative for original-X4 1.6.7. Release source is `ad0f269d13aed74d535c619588e1b3bde4f4ecbc`; do not reapply the older November 19 idle-BLE candidate. Its source/build manifests were verified separately from the full generated/cache tree.
- The legacy C: tree is preserved on D: (124,609 files; 9,914,179,724 bytes; zero recorded hash mismatches), but deletion remains pending while Codex processes hold it. Do not build or develop on C:; do not terminate those processes to force cleanup.
- The older November 19 candidate copy has a 5,969-file / 278,864,682-byte generated/junction/cache discrepancy. Those entries are not claimed migrated; do not treat that copy as a complete source mirror.
- The November 18 Status Bar experiment is separately preserved and hash-verified on D:. Its 17-file patch is `D38FAC135E115B9E9F615D0E53A6C966F1FB09DAB334D5EF6A1FA626947C0638`; no full link or physical visual test exists. Do not repeat the preservation audit or integrate it blindly.
- Use `docs/milestones/FOLIO_NOOIR_1.6.7_DEV_CONTINUATION_2026-11-24.md` for the consolidated `_02`/`_03`/`_04` history, memory thresholds, performance evidence, image hashes, risks and separate Web/S3 project states. The post-fix `_04` physical summary is owner-reported; the raw post-fix COM3 capture and BIN binding are unavailable. Do not conflate it with the archived pre-fix `_03` log.


## 2026-11-26 — isolated 1.6.8 original-X4 development

- Keep all source, builds, PlatformIO state, test data, logs, and captures for this work on D: in `D:\fatiha\side_worktrees\folio-nooir-1.6.8-development-20261126`. The base checkpoint is `f39bbd75568c74223217114825cad97c691047a5`; the official 1.6.7 source/artifacts remain untouched.
- Continue from `docs/roadmaps/FOLIO_NOOIR_1.6.8_ORIGINAL_X4_ROADMAP.md` and `docs/milestones/FOLIO_NOOIR_1.6.8_DEV_CONTINUATION_2026-11-26.md`. Keep simulator/host claims distinct from original-X4 physical results.
- Preserve the page-edge change as deterministic fixed-size geometry in the current Spine render path. Do not move it into per-selection thumbnail reads, add full-screen redraws, change packing/focus geometry, or copy INX Pro's large rotation/cache buffers.
- Reuse the existing personal 0–5 rating and keep it through progress reset. Do not conflate written personal reviews/book favorites with imported metadata, reading-progress state, or sleep-image favorites. Design bounded lazy persistence before implementing them.
- Preserve adaptive BLE thresholds/pools, worker ownership, event-scoped recovery, command retention, reader-first behavior, X3, and all existing reader formats. Do not restart the rejected threshold/cache-probe, manual BLE arm, or Status Bar experiments without new evidence.
- Existing simulator host HAL compatibility patches live under `scripts/simulator_*.py` and patch only downloaded simulator sources. Keep production `lib/hal` semantics unchanged unless a separate firmware change is explicitly reviewed.
- Keep the known missing `lib/hal/NooirSdSpiDiagnostics.h` Python contract failures visible; do not report 59/59 green. The watchdog and partial NimBLE initialization rollback remain unresolved; no 1.6.8 physical validation has been done.
- No release, tag, merge, push, or physical flash as part of this development start.
