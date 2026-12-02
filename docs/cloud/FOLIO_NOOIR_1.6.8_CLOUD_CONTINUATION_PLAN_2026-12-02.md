# Folio Nooir 1.6.8 cloud continuation plan

Checkpoint: 2026-12-02. Branch: codex/folio-nooir-1.6.8-development.

## Resume
- Read AGENTS.md, cloud build guide, CrossInk checklist, Original-X4 roadmap, handoff, and relevant investigations.
- Preserve all current/prior local candidates; cloud artifacts are separate.
- Review workflow run 46831484189 at commit 8324db9aaad7766a98be9f5ea05bd553b05facf5: full clean-host regression passed 858/858; C3 firmware compilation failed on a real FsFile/HalFile API mismatch. The focused correction is included in this checkpoint; review its branch-push run before retiring any environment. The old 719/719 result is historical evidence only.
- Fix concrete cloud failures with focused changes. Otherwise continue the existing roadmap without restarting completed work.
- Never flash, publish, merge to stable, or modify other workstreams.

## Roadmap state
- Batch 1 ratings/reviews/favorites and reset preservation, clipping extension/page-only annotations, and auto-turn foundations: implemented with focused host checks listed in the checklist; the full clean-host regression passed 858/858 at 8324db9, and must rerun after the C3 fix.
- Reader drawers, presets/per-book settings, darkness/spacing/fonts, status bars, resource managers, Bookish, and library optimization: implemented in source and present in Dec 2 local C3 candidate; physical behavior unverified.
- Remote resource catalogs: blocked only on trusted compatible host and catalog/key contract; continue unrelated work.
- Sync/Nearby, plugin runtime/Hub, browser plugin boundary, supported event catalog: pending.
- C3 TTF/OTF: feasibility gate; measure code size and peak heap before integration.
- Also pending: broader Dark Mode consistency, cross-format highlights/annotations, journal/heatmap integration, library stress/performance, and safe review of Status Bar experiment. Do not import its BLE/input lifecycle changes.

## Latest cloud validation
- Run 46831484189 passed configure, host build, and CTest: 858/858, zero failures. Host log artifact: https://github.com/toshio2011/folio-nooir/actions/runs/46831484189/artifacts/15579852381 +
- The same run failed Original X4 C3 compilation: FsFile is not a production type; lib/hal/HalStorage.h exposes HalFile. Failures were in SyncFiles.h, SyncIds.cpp, and SyncParked.cpp; test-only using FsFile = HalFile aliases had masked this mismatch.
- A bounded correction updates those production references to HalFile and removes the aliases from the sync test stubs. The C3 failure log/tool record is retained in artifact 15580999908: https://github.com/toshio2011/folio-nooir/actions/runs/46831484189/artifacts/15580999908 + No cloud BIN/ELF was produced. Do not describe the run as a firmware compile pass.
## Local-only preservation before retiring any environment
Keep until cloud continuation and C3 compilation/regression are verified and an intentional archive is made:
- Active worktree/Git metadata: D:\fatiha\side_worktrees\folio-nooir-1.6.8-development-20261126.
- Build/dependency environments: .pio-home-wsl/, .venv-native-pio312/, .venv-wsl/, .tmp/, .cache/, plus historical PlatformIO core/junction D:\pio and stage root D:\fatiha\pio168_nooir_20261201 (verify targets before eventual cleanup).
- Every file under artifacts/ and .logs/. Especially artifacts/1.6.8-dev-edge-status-bars-candidate-20261202/ (BIN SHA-256 4ACE170D9608D28755AA7A30AC04108C5AE18429DFB5CC62596DFEF0C73681BA; ELF SHA-256 48F50A1101DE55563E13A67C1F2060406845E1DC2832F6B6AEBABA3FB951E1), separate Dec 2 page-annotation/auto-turn pair, and Nov 30 journal pair. Keep every other dated candidate/baseline/simulator directory too.
- .logs/ctest-1.6.8-dev-candidate-719-20261130.log and all successful/failed build/environment logs.
- Generated diagnostics sdkconfig.gh_release_nooir168_dev_x4 and sdkconfig.gh_release_nooir167_official_x4_20261120; local only.
- docs/milestones/FOLIO_NOOIR_1.6.8_SPINE_SCREENSHOTS_2026-11-27.md and docs/milestones/assets/1.6.8-spine-comparison-2026-11-27/; local reference images excluded pending privacy review.
- Root fs_* virtual SD cards and personal books/fonts/covers/metadata.
- D:\fatiha\storage-cleanup\STORAGE_CLEANUP_REPORT_2026-12-02.md and phase-1-historical-compiler-intermediates-20261202.csv, phase-2-scons-relocatable-cache-objects-20261202.csv, phase-3-secondary-scons-object-caches-20261202.csv, and phase-4-retired-platformio-download-caches-20261202.csv.
- Other active worktrees, S3, Web Emulator, MihonNooir, Status Bar experiment, dependencies, and simulator data.

No environment retirement or further deletion is authorized. Candidate directories/logs are ignored local files and not in branch commit.

## Codex Cloud continuation prompt
Continue existing Folio Nooir 1.6.8 on codex/folio-nooir-1.6.8-development. Read AGENTS.md, cloud build guide, persistent CrossInk checklist, Original-X4 roadmap, handoff, and investigations. Check Actions for the pushed revision and distinguish current cloud host regression, firmware compile, and physical testing. Preserve candidate BIN/ELF pairs and user data; do not restart completed features or change other workstreams. Fix concrete cloud failures, then continue pending Reader, resource catalog, sync/Nearby, plugin, library/memory, Dark Mode, annotation, journal, and measured TTF/OTF work. Maintain the checklist. Never flash, publish, or merge to stable.
