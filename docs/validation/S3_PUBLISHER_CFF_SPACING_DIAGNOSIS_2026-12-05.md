# S3 publisher CFF spacing and clipping diagnosis — 2026-12-05

## Scope and preserved evidence

The diagnostic firmware was built from `fbcba9c2bb3ada2f7f7952bbb92b39337ef81d38` on the S3 development branch. Pro QEMU compared the embedded OpenDyslexic static CFF face, a left-aligned copy of the same text, and a system Nimbus Sans static CFF diagnostic. Raw logs, console traces, screenshots/frame manifests, commands, metrics and the host metric probe are in the private archive at `folio-nooir/s3/validation/2026-12-05-pro-publisher-cff-renderer-diagnosis/evidence.zip`, SHA-256 `a656e39550973445c8bef3a598b1bfe9ed742b6c0fe0bbdfdf3b05582c722e89` (823,521 bytes). Fresh depth-one retrieval, sidecar hash, ZIP integrity and all embedded hashes passed at archive recovery commit `32a9761`.

OpenDyslexic produced 1,336 `GFX Outside range` records in both its original and left-aligned runs. Nimbus produced zero in its diagnostic run. OpenDyslexic rendered with visibly incorrect spacing/clipping. The metric probe found large OpenDyslexic advances, but the Nimbus comparison and matching out-of-range records make metrics alone an incomplete explanation. These runs had no runtime heap samples and are not memory evidence.

## Source diagnosis

`EpubReaderActivity::readerFontId()` returns the active native publisher face ID when loaded. Both initial section construction and incremental section extension had passed `SETTINGS.readerRenderSpec(...)` directly to `Section::startBuild`; that profile-derived spec kept the built-in/profile font ID for line breaking and section-cache identity. `Page::render()` then drew with `readerFontId()`. This means layout and drawing can use different face metrics. The suspected defect is at the S3 Reader integration boundary, shared by Pro and Classic and reusable by Picco, rather than yet being attributed to the common FreeInk glyph rasterizer or C3 EPUB layout engine.

The S3 worktree contains a small adapter correction: `EpubReaderActivity::readerRenderSpec()` starts from the common settings spec, then sets `fontId` to `readerFontId()`. Both initial and incremental section builds use this helper. A source-contract test checks that both code paths share the selected layout/cache identity. This does not add a chooser, preference model, EPUB parser or renderer behavior.

## Shared contract coordination

C3 branch head `f24e51d139480205dbf4baf8cc59aba653de8d4b` contains the 64-bit `ReaderSettingsSnapshot::epubPublisherFontFamilyId`, serialization, bounded shared catalog/provider and EPUB face discovery. The shared EPUB Reader menu chooser is not wired in that snapshot. A contract request and the suspected layout mismatch were posted on the C3 head commit: https://github.com/toshio2011/folio-nooir/commit/f24e51d139480205dbf4baf8cc59aba653de8d4b#commitcomment-213512530. The Picco owner was asked to check the equivalent `ReaderRenderSpec`/draw-ID paths and reuse the S3 adapter correction if present: https://github.com/toshio2011/folio-nooir/pull/4#issuecomment-7431060029.

S3 will continue to consume the C3 `ReaderPersonalizationStore`, stable catalog family/face IDs, EPUB resource provider and eventual shared chooser. No independent selector or preferences model is planned.

## Validation status and limits

- The settings schema/source contract script passes 5/5, including the new assertion that layout and draw use the selected font ID.
- `git diff --check` passes.
- The current-source Pro firmware build, full CTest, Pro firmware-QEMU rendering comparison, Classic firmware-level rendering, and Classic SDL2 rerun have not passed or been claimed. Local PlatformIO currently exits while installing the platform Python dependencies; TLS verification remained enabled. Exact-source Actions validation is the next build gate.
- Malformed font, missing glyph, mixed-script, style/weight choice, external pack SD/PSRAM/USB lifecycle, and repeated Reader/sleep ownership checks remain incomplete on current source. Classic firmware rendering requires a Classic-capable emulator or physical hardware; an `x4pro` machine booting Classic remains compatibility-only.
- This is simulator evidence only. No physical device, flash, stable merge or public release was involved.
