# Shared publisher-font integration validation — 2026-12-05

## Source boundary

The Picco Reader uses the shared `EpubPublisherFontChooser` and family-ID contract from the 1.6.8 integration. Picco only supplies a device adapter: the selected stable family ID is handed to its existing S3 streamed renderer and SD/HalFile/PSRAM resource path. No EPUB parser, font catalog, or settings model was forked for Picco.

The current Picco branch has locally adopted the shared settings-store candidate at `90f28064c7a0f51eb86adfa176f16c9d575f50af`. That candidate adds a 4 KiB profile bound, fail-closed validation, unknown-field retention during updates, and explicit serialization of family ID `0` so Reader Default overrides a nonzero global family. Its host persistence tests and C3/S3/Picco fixtures are included in the Picco worktree. This adoption is published at `e672c093`, but the first exact-source Picco/host run found a missing word-spacing include and ArduinoJson CMake include path. The narrow compatibility corrections are being prepared for exact rerun.

## Validation evidence

- C3 candidate `90f28064c7a0f51eb86adfa176f16c9d575f50af`: reported exact host regression 1,005/1,005; X4 Pro, X4 Classic and Picco firmware profiles passed in [run 47507275983](https://github.com/toshio2011/folio-nooir/actions/runs/47507275983). This is shared-candidate evidence, not Picco physical-device acceptance.
- Published Picco source `864802175a8d52bf7923ae167ba9cc40d5b9af7f`: Picco publisher-font smoke and five-format QEMU Reader regression passed in [run 47507034671](https://github.com/toshio2011/folio-nooir/actions/runs/47507034671); Picco, Pro and Classic SDL2 lifecycle jobs passed. Its independent 33-session TTF/CFF endurance step is still running, so no endurance pass is claimed.
- Focused Picco run [47506860812](https://github.com/toshio2011/folio-nooir/actions/runs/47506860812) passed firmware identity/write guards, build, and publisher-font smoke. Its TTF/CFF endurance step is still running.
- Local Python regression: 24/24 passed after the test-harness changes. `git diff --check` passed. This runtime has no CMake, Ninja, or PlatformIO, so the newly copied C++ storage tests have not been compiled locally. Exact Picco run 47510438818 exposed the missing `Epub/WordSpacing.h`; generic run 47510438775 exposed that the host test target lacked the pinned ArduinoJson include directory. The Picco store now uses its existing snapshot word-spacing bound, and the CMake target now points at the pinned PlatformIO 7.4.2 headers. Both corrections await Actions validation.

## Interpretation and limits

The QEMU smoke confirms semantic settings validation, selected-family persistence, native font loading, page rendering, per-book profile readback, and cold-restart restoration for the published source. Current full-font and five-format Actions evidence is from the published chooser branch before the settings-store follow-up; the settings-store follow-up itself is not yet fully validated because its first build/test attempts found the two corrected include-path issues described above.

Run results, artifacts, BIN/ELF pairing and hashes must be attached to the exact source commit after the Picco adoption is published and its host/QEMU workflows finish. Emulator and SDL2 results do not establish physical font performance, SD reliability, display behavior, or hardware acceptance.
