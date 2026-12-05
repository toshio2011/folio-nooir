# Shared publisher-font integration validation — 2026-12-05

## Source boundary

The Picco Reader uses the shared `EpubPublisherFontChooser` and family-ID contract from the 1.6.8 integration. Picco only supplies a device adapter: the selected stable family ID is handed to its existing S3 streamed renderer and SD/HalFile/PSRAM resource path. No EPUB parser, font catalog, or settings model was forked for Picco.

The current Picco branch adopts the shared settings-store candidate at `90f28064c7a0f51eb86adfa176f16c9d575f50af`. That candidate adds a 4 KiB profile bound, fail-closed validation, unknown-field retention during updates, and explicit serialization of family ID `0` so Reader Default overrides a nonzero global family. Its host persistence tests and C3/S3/Picco fixtures are included in the Picco worktree. The published compatibility fixes use Picco's existing word-spacing bound and the pinned PlatformIO ArduinoJson headers.

## Validation evidence

- C3 candidate `90f28064c7a0f51eb86adfa176f16c9d575f50af`: reported exact host regression 1,005/1,005; X4 Pro, X4 Classic and Picco firmware profiles passed in [run 47507275983](https://github.com/toshio2011/folio-nooir/actions/runs/47507275983). This is shared-candidate evidence, not Picco physical-device acceptance.
- Exact Picco/host attempt [47511154889](https://github.com/toshio2011/folio-nooir/actions/runs/47511154889) / generic attempt [47511154874](https://github.com/toshio2011/folio-nooir/actions/runs/47511154874) failed because the Picco SDK has no `readDocFromFile(..., maxBytes)` overload. The host target also lacked `Storage.inject` and directory/HalFile methods used by the shared test. The current unpublished fix implements bounded reads via `Storage.readFileChecked` and completes the existing mock API; no shared SDK or production-storage API was changed.
- Published Picco source `864802175a8d52bf7923ae167ba9cc40d5b9af7f`: Picco publisher-font smoke and five-format QEMU Reader regression passed in [run 47507034671](https://github.com/toshio2011/folio-nooir/actions/runs/47507034671); Picco, Pro and Classic SDL2 lifecycle jobs passed. Its independent 33-session TTF/CFF endurance step is still running, so no endurance pass is claimed.
- Focused Picco run [47506860812](https://github.com/toshio2011/folio-nooir/actions/runs/47506860812) passed firmware identity/write guards, build, and publisher-font smoke. Its TTF/CFF endurance step is still running.
- Local Python regression: 24/24 passed; `py_compile` and `git diff --check` pass. CMake, Ninja, PlatformIO and QEMU are unavailable in this runtime, so C++ host, firmware, SDL2 and QEMU checks await Actions. The endurance runner now waits for the real `section_build_complete`, RecentBooks `onEnter_ready`/render-ready diagnostics, and a fresh `Page render` after every measured turn. The focused smoke remains first in the workflow; TTF/CFF runs are gated on smoke success.

## Interpretation and limits

The older QEMU smoke confirms semantic settings validation and native font rendering for its source, but it does not verify the current chooser-to-per-book selection and cold-restart path. The current source has no successful exact-source run yet: the last attempt exposed the bounded-read overload and test-mock issues described above. No current 33-session TTF or CFF pass is claimed.

Run results, artifacts, BIN/ELF pairing and hashes must be attached to the exact source commit after the Picco adoption is published and its host/QEMU workflows finish. Emulator and SDL2 results do not establish physical font performance, SD reliability, display behavior, or hardware acceptance.
