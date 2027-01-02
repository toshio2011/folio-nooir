# Folio Nooir 1.6.8 — consolidated physical acceptance checklist

Source context: PR #108 head `870186b44a2ab77785b2fc5d2ee2c5692b0f20c5`, tested merge tree `687c17ace174ca52aadb69d9c0320b0b3dfdf82f`, and current exact-head CI/simulator evidence recorded in the completion ledger. This is a test candidate, not a release candidate approval. This checklist grants no permission to write devices. These items require real devices and remain unaccepted until the owner schedules and approves testing. This checklist does not authorize flashing, OTA, production trust enrollment, or device writes.

## Before any device session (owner gate)

- [ ] Owner approves the exact internal test BINs, test session and operator; document a known recovery path.
- [ ] Record device model/revision, test BIN SHA-256, source/profile, battery state, SD backup and recovery procedure.
- [ ] For any provisioned Website/Plugin Hub/resource session, record the canonical model code and per-unit `deviceId`, board revision, build ID/firmware ID, exact trust-anchor fingerprint, catalog sequence/digest, and explicitly granted scopes. Treat `deviceId` as unique per unit; model/capability labels do not authorize operations.
- [ ] Confirm the BIN matches the exact board. Never use the generic C3 `firmware.bin` on an S3 board. Keep production OTA and catalog trust inactive.
- [ ] Use backed-up disposable books/settings where possible. Do not overwrite personal library data.

## All five devices

- [ ] Cold boot; confirm correct model/profile and offline reading with no optional resource pack installed.
- [ ] Open EPUB, TXT, XTC, XTCH and CBZ; test forward/back navigation, Reader exit/reopen, saved position and restart restoration.
- [ ] Exercise existing font choices, supported sizes/styles, fallback, missing/corrupt-pack handling, Arabic/Quran fixtures where supported, and saved preferences after cold restart.
- [ ] Exercise the Resource Manager by category: UI language, hyphenation, bitmap font, native font where supported, and dictionary. Use owner-approved disposable catalog/package fixtures only. Verify cancel, corrupt digest, rollback, restart persistence and offline fallback. If a production catalog or licensed dictionary is not provisioned, record **not provisioned**; do not substitute the synthetic dictionary fixture or claim production availability.
- [ ] Test dictionary selection, alternate-source fallback, lookup history after cold restart, indexing/resume, local SD import, and `.idx` / `.dict` / `.dict.dz` compatibility with a specifically approved legal dictionary package. Keep unsupported `.idx.gz`, `.syn` and 64-bit index behavior in the known-limitations record.
- [ ] If the C3 WordNet 3.0 package is owner-approved after license/provenance review, verify its exact ZIP digest and inner StarDict files on X3 and Original X4 only (`0x03`). Until then record WordNet as **not provisioned**; Malay remains unavailable absent redistribution rights.
- [ ] Test Plugin Hub with an owner-approved signed disposable inventory/package: verify P-256/SPKI key fingerprint, exact signed bytes, immutable commit-pinned HTTPS URL, identity/digest, sequence rollback and same-sequence rejection, install/update/cancel/rollback/remove, enable/disable, companion rendering in its sandbox, permission denial, revocation and cleanup after restart. Record key rotation as unavailable until an owner-approved firmware trust-profile update is provisioned. If there is no enrolled test trust/catalog or valid companion package, mark the production path **not provisioned**, not passed. Never use production signing credentials for tests.
- [ ] Exercise the supported 1.6.7-to-1.6.8 settings/profile migration on a backed-up disposable profile. Verify defaults and enum compatibility, saved book position, font/preset choices, dictionary history, annotations, journal/statistics and sleep preferences through cold restart and recovery from an interrupted settings write.
- [ ] Record readability, refresh artifacts, cold/warm opening, page turn and Library/menu responsiveness, free heap/largest block if exposed, and repeated-session behavior.
- [ ] For direct reader-to-reader Nearby, use two separately identified devices and disposable books/settings; test offer/accept, conflict handling, reconnect and transfer/resume. Keep this distinct from Website relay tests.
- [ ] Exercise any provisioned Website Sync/Nearby relay only with disposable authenticated identities on Android and iPhone clients; test pairing, device targeting, push/pull, file grant/receipt, expiry/revocation, retry and manual fallback. If relay deployment or mobile-client provisioning is absent, record **not provisioned**. Never expose an untrusted local interface.
- [ ] Verify sleep/wake, storage ownership, settings persistence, and recovery from interrupted, missing or corrupt external resources.

## XTEINK X3 / Original X4 (shared C3 image)

- [ ] Confirm X3 byte-mode and Original X4 compatibility, physical button navigation, short/long/repeated input and Reader recovery independently on both models.
- [ ] Confirm accessible Reader use does not require touch or tilt.
- [ ] Verify C3 bitmap fallback, resource retrieval, SD behavior and power lifecycle.

## X4 Pro

- [ ] Test direct-touch Reader entry, exactly-once taps, long press, orientation, Reader lock/unlock, menus/drawers/overlays and physical recovery routes.
- [ ] Test frontlight panel/slider, touch response, refresh/ghosting, USB/SD ownership, BLE page turner, Wi-Fi/Nearby coexistence, charging, RTC and sleep/wake.
- [ ] Confirm app-only image compatibility against the Pro board identity and 6,553,600-byte `partitions.csv` slot; do not apply Picco's partition layout.

## X4 Classic

- [ ] Test button-only navigation, release/repeat/long press, settings/font chooser, Back/Confirm routes and all five format flows.
- [ ] Test USB/SD handoff, BLE page turner, Wi-Fi/Nearby, refresh/ghosting, charging, RTC and sleep/wake. Tilt is not applicable to Classic.
- [ ] Confirm the Classic profile hides/disables tilt because the board has no tilt sensor. Do not treat a generic shared tilt setting as Classic hardware capability.
- [ ] Confirm app-only image compatibility against Classic identity and the 6,553,600-byte `partitions.csv` slot.

## BOOX Picco

- [ ] Test touch, function-switch unlock, tilt, frontlight, native fonts, cache recovery, mixed scripts, SD/USB ownership, sleep/wake and radio coexistence.
- [ ] Read-only verify exact Picco board/partition identity. The checked-in stock layout uses app offset `0xE0000`, app size `0xE70000` (15,138,816 B), and a `safeboot` slot; do not use Pro/Classic size or offsets. See the source partition table `partitions_picco.csv` and [firmware footprint report](../development/firmware-footprint-1.6.8.md).

## Acceptance record

Mark every item pass/fail/deferred and attach timestamped logs/photos, device revision, BIN hash and operator. Keep physical outcomes separate from host, SDL2 and firmware-QEMU results. Do not enable OTA or write firmware unless separately approved after exact board identity, trusted-image, partition, rollback and boot-health gates pass.

## OTA safety and recovery acceptance

- [ ] Before activation, validate wrong-model and wrong-board rejection, invalid/untrusted signature, digest mismatch, incompatible partition/size, replayed/revoked manifest, low-power rejection, interrupted staging and rollback/stock-recovery behavior with non-writing tests or disposable fixtures.
- [ ] Confirm the app-only target does not fall back to generic C3 `firmware.bin`; verify first-boot health confirmation and rollback policy for each board.
- [ ] Physical installation/recovery is a separate later owner approval. Until exact board identity, offline trust provisioning, protected partition map, recovery proof and boot-health behavior are accepted, keep OTA/SD firmware write routes disabled and record physical OTA checks **deferred**.
