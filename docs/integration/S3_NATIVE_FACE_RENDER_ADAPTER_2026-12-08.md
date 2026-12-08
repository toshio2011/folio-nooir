# S3 native publisher-face adapter checkpoint — 2026-12-08

Branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`
Current implementation: `cab217bc5cdce15d8ca9545d51b258246fd6cadb`
Source before this candidate: `3af21afeeba5fc75d963b96a1311c0283541aa8c`

## Implemented

- Added a retained, verified SD-stage owner separate from the active FreeType face. It holds one committed font file, opens a fresh random-access handle for each activation, and removes the file when the Reader session releases the resource.
- Added `S3PublisherFontSession::loadFace()` for the shared CSS resolver to activate the selected `FaceId` at the finalized point size. Its cache key includes face, publication content identity, publication generation, catalog generation, font content identity, and provider generation. S3 does not rehash the shared tuple; it verifies that `fontContentIdentity` equals the staged source's canonical `stableIdentity()` (FaceId, provider generation, byte count, and CRC32).
- Measurement and drawing can reuse the same active face without restaging. A new point size releases the active renderer face and reopens the same verified SD resource. `deactivate()` preserves that one stage; `release()` clears renderer residency and the staged resource.
- The adapter accepts 8–22 pt, preserves existing 16 KiB internal workspace and bounded 64 KiB PSRAM glyph arena, and leaves failed activation to the shared caller's deterministic bitmap fallback.

## Validation

- Focused `S3PublisherFontStagingTest`: **8/8 passed** at `7296637cb93d43dc827e09e6099b12270be596d1`. New coverage opens and renders the same staged TTF at 8, 22, and 8 pt; verifies there is still one SD file and only one provider stream; and checks glyph workspace/cache cleanup and final staged-file removal. The final shared-identity check is included in `cab217bc` and its exact-source Actions run is pending.
- Existing staging tests also passed for random access, CRC/integrity rejection, interrupted stream abort, generation identity, orphan cleanup, and malformed point size.
- This test does not yet exercise C3's `NativeFaceSession` or production `PageCssRunTable` measurement/drawing callsites. Pro/Classic exact-source firmware builds and simulator visual validation remain pending.

## Shared integration handoff and gates

- S3 exposes `loadFace()` and `releaseFace()` as the narrow backend seam. C3 remains owner of CSS parsing, face selection, `NativeFaceRequest`, layout cache identity, fallback policy, and the immutable plan used by both measurement and drawing.
- C3 recommended that `fontContentIdentity` carry the S3 source's canonical `stableIdentity`; the adapter now enforces that mapping. The shared producer must use the same widened 32-bit identity value, with publication and catalog generations kept as separate fields.
- At the shared callsite, begin one render pass before layout measurement, activate once using the finalized `FaceId` and effective size, and use that same accepted-or-bitmap decision in drawing and subsequent grayscale passes. Release renderer residency after the pass; keep the one staged file only for the Reader session and close it before SD/USB ownership transfer.
- Exact-source Pro/Classic builds, Pro QEMU mixed-face visual checks, Classic SDL2 checks, and 8/22 pt latency/heap measurements remain required. Physical panel, SD/USB, sleep/wake, and radio acceptance remains deferred until safe owner-approved test BINs exist.

No firmware was flashed; no SDK pin, shared settings model, CSS parser, safety gate, partition, or release configuration changed. Local workspace free space is constrained to approximately 95 MiB, so the remaining firmware builds should run in the pinned GitHub Actions workflow rather than creating another large local build.
