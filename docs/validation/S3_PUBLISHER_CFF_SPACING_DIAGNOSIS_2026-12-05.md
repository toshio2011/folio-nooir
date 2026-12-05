# S3 publisher CFF spacing and clipping diagnosis — 2026-12-05

## Scope and preserved evidence

The pre-fix diagnostic firmware was built from `fbcba9c2bb3ada2f7f7952bbb92b39337ef81d38` on the S3 development branch. Pro QEMU compared the embedded OpenDyslexic static CFF face, a left-aligned copy of the same text, and a system Nimbus Sans static CFF diagnostic. Raw logs, console traces, screenshots/frame manifests, commands, metrics and the host metric probe are in the private archive at `folio-nooir/s3/validation/2026-12-05-pro-publisher-cff-renderer-diagnosis/evidence.zip`, SHA-256 `a656e39550973445c8bef3a598b1bfe9ed742b6c0fe0bbdfdf3b05582c722e89` (823,521 bytes). Fresh depth-one retrieval, sidecar hash, ZIP integrity and all embedded hashes passed at archive recovery commit `32a9761`.

OpenDyslexic produced 1,336 `GFX Outside range` records in both its original and left-aligned runs. Nimbus produced zero in its diagnostic run. OpenDyslexic rendered with visibly incorrect spacing/clipping. The metric probe found large OpenDyslexic advances, but the Nimbus comparison and matching out-of-range records make metrics alone an incomplete explanation. The original runs had no runtime heap samples.

## Source diagnosis

`EpubReaderActivity::readerFontId()` returns the active native publisher face ID when loaded. Both initial section construction and incremental section extension had passed `SETTINGS.readerRenderSpec(...)` directly to `Section::startBuild`; that profile-derived spec kept the built-in/profile font ID for line breaking and section-cache identity. `Page::render()` then drew with `readerFontId()`. This means layout and drawing can use different face metrics. The suspected defect is at the S3 Reader integration boundary, shared by Pro and Classic and reusable by Picco, rather than yet being attributed to the common FreeInk glyph rasterizer or C3 EPUB layout engine.

The published S3 correction in `4eae0d356ed1875c52c9666497bd3fa9ec0a2afc` adds `EpubReaderActivity::readerRenderSpec()`: it starts from the common settings spec, then sets `fontId` to `readerFontId()`. Initial and incremental section builds use this helper. The source-contract test checks both paths. This is an S3 Reader integration fix, not a change to the common glyph rasterizer.

The diagnosis is confirmed by exact-source Pro firmware-QEMU: commit `4eae0d35` using the matching OpenDyslexic EPUB fixture reported zero out-of-range draws and normal text spacing, compared with 1,336 records and visibly overlapped glyphs in the pre-fix run. It loaded the per-book font, removed the staged face on exit, and restored the selected family after cold restart. The full comparison, visual captures and logs are in [`S3_PUBLISHER_CFF_POSTFIX_QEMU_2026-12-05.md`](S3_PUBLISHER_CFF_POSTFIX_QEMU_2026-12-05.md).

## Shared contract coordination

C3 branch head `13ec6a5103ba819690e6c80f69c19031da567e13` is the authoritative shared contract checkpoint. It contains the stable normalized family-ID algorithm, renderer-neutral `EpubPublisherFontChooser`, and per-book `ReaderPersonalizationStore` contract. The S3 worktree is forwarding that same model and its contract tests; it does not add a second preference model or chooser UI. The C3 menu action remains C3-owned and is not present in this checkpoint.

S3 consumes the C3 `ReaderPersonalizationStore`, stable catalog family/face IDs, EPUB resource provider and shared chooser model. No independent selector or preferences model is planned. The Pro integration correction is reusable by Picco's matching S3 Reader adapter if it has the same layout/draw identity split.

## Validation status and limits

- Actions run `47474769165` passed Pro and Classic firmware builds, applicable host CTest, and Classic SDL2 coverage at S3 source `4eae0d35`.
- Pro firmware-QEMU with eink-qemu 0.9.2 passed the publisher CFF render and cold restart. The same-source visual comparison showed correct text layout and 0 out-of-range draws after the fix.
- The local shared chooser forward-port and runner refinements are under development; they are not part of `4eae0d35` and still need current-branch CTest/Actions validation.
- Classic firmware-level font rendering is not claimed. Current local PlatformIO installs can still fail in the Python dependency bootstrap; TLS verification remains enabled and Actions builds provide the validated firmware source.
- Malformed font, missing glyph, mixed-script, style/weight selection, external resource SD/PSRAM/USB lifecycle, and repeated Reader/sleep ownership checks remain incomplete. Classic firmware rendering needs a Classic-capable emulator or hardware; an `x4pro` machine booting Classic remains compatibility-only.
- This is simulator evidence only. No physical device, flash, stable merge or public release was involved.
