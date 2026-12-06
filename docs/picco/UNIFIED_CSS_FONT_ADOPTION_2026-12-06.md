# Picco adoption notes for unified publisher-font selection

Reviewed integration head: `bac133654715275fb2783ee10f35c13c6613bdaa`.

## Shared changes already on the integration branch

- PR #10 (`a0525d0565108620c98b20e826cd272977e7a398`) retries IMU standby after a failed startup sleep and has a focused retry test. Picco keeps its QMI8658 and Reader-lifetime adapter; the retry is forwarded in this branch's `HalTiltSensor` test target.
- PR #11 (`bac133654715275fb2783ee10f35c13c6613bdaa`) retains CSS numeric weights and normal/italic/oblique requests, provides catalog face resolution, and commits only the stable family ID to per-book settings. Face IDs are transient.
- PR #12 (`b656c5511adcbfea64f339941cc4f62813efa197`) owns the shared GCC 15 fixture, safe per-profile artifact output, cppcheck and changed-file clang-format repairs. Picco should consume this workflow contract rather than maintain parallel CI fixes.

## Picco integration boundary

Picco's current Reader callback selects a per-book family and calls `S3PublisherFontSession::load()`. That session currently resolves only weight 400, normal style. It does not route each computed CSS weight/style request to a native face. The shared `DeviceAdapterCallbacks::selectCssFace()` is currently exercised by tests but has no production call site on the integration branch.

When adopting the master Reader constructor and chooser hooks:

1. Inject Picco's adapter from the Reader construction boundary, retaining its native-font capability and family-selection callback. Do not leave the default empty adapter in the production Picco path.
2. Coordinate one shared Reader-to-device callback for computed CSS weight/style face selection with Master and S3. Invoke the shared catalog matcher and pass its transient `FaceId` to the Picco loader; do not add a Picco parser, chooser, settings field, or competing matcher.
3. Preserve the existing stable per-book `FamilyId` persistence and apply the device callback only after persistence succeeds. Missing saved families continue to use the shared unavailable/fallback behavior.
4. Keep rendering and pagination metrics consistent: the face selected for a CSS run must be the face used for measurement and drawing. Reflow after a confirmed family change; do not persist a face ID.

## Resource and ownership requirements

- Reuse the master `EpubPublisherFontResourceProvider` contract and the accepted S3/Picco bounded staging bridge. The integration head currently contains the common provider but not `S3PublisherFontSession` or `S3PublisherFontStaging`; carry the existing Picco adapter forward behind the shared interfaces instead of replacing it with a second bridge.
- Keep provider calls synchronous while the borrowed `Epub` and `Catalog` are alive. Honor generation changes on reload/remount, 4 KiB maximum chunks, the shared 8 MiB resource bound, format signatures, CRC verification, and abort cleanup.
- Keep the current Picco bounded SD staging and PSRAM-backed native renderer. Close archive and stage writers before verification or MSC ownership, close the staged read source before SD unmount, and release the runtime face and cache on Reader exit or storage-generation change.
- Promote a new face only after successful staging and native parsing; a missing, malformed, stale, or unsupported face must leave the previous selection intact or fall back through the shared Reader behavior.

## Acceptance after shared callback lands

- Host tests: family persistence callback success/failure, CSS weights 300/400/700/900, italic and oblique mapping, invalid style rejection, stable family ID with transient face IDs, and fallback when a face is absent.
- Picco tests: normal/bold/italic/oblique native face load, Reader reflow and page render, cache/release across repeated face changes, SD generation invalidation, Reader exit, cold restart, and USB/SD ownership with zero open `HalFile` handles.
- Firmware/SDL2/QEMU evidence must name the exact unified source commit and Picco BIN/ELF pair. Physical touch, display, power, charging, SDMMC and stock-recovery acceptance stays separate.

## Status

The family chooser and persistence callback are shared. CSS request-to-face resolution is not production-wired yet, and the exact Reader-to-device face callback remains a Master/S3 contract dependency. Picco's existing 400-normal staging path remains usable while that contract is finalized. Do not merge or duplicate shared code to close this gap.
