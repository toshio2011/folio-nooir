# Pro embedded publisher CFF visual follow-up — 2026-12-04

## Provenance

- Source: `fbcba9c2bb3ada2f7f7952bbb92b39337ef81d38` on `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Pro firmware BIN SHA-256: `8f8992624079003c76eb924f687d4677c260a4b080566f54048802fce862759e`.
- Pro firmware ELF SHA-256: `1f6688a70cbbd836689ee16a3cbeabe79597b5f94541165b6f7765917bd2f226`.
- Original embedded-font EPUB fixture SHA-256: `d8ce11519320dcd972e196fa2635b5c7f7fd717c28b1848879342c5a405288d8`.
- Evidence is Pro firmware QEMU, not physical-device validation.

## Results

The embedded TTF fixture produced normal page layout. Its screenshot SHA-256 is `be7b4d19854a3f728dceff0cda7596822ebf85235e484ef08d0a0e28432f9eec`.

The embedded OpenDyslexic static OTF/CFF face loaded through the staged-resource bridge, rendered, survived per-book preference restoration after cold restart, and had its staged resource removed on Reader exit. Its screenshot shows severe letter spacing and clipping. Each normal and left-aligned run produced 1,336 `GFX Outside range` messages, beginning at logical x=487 on the 480-pixel panel. The left-aligned EPUB reproduced the issue, so text justification alone does not explain it. This passes staged CFF loading and lifetime checks but fails visual acceptance for this font fixture. The original CFF screenshot SHA-256 is `f12487c96b132556c241a22358703846d36ab2737bb3cfd4c0279f55de7cb002`.

A separate diagnostic substituted system `NimbusSans-Regular.otf` (OpenType CFF) into the same fixture structure and ran the same source and QEMU firmware. It rendered with normal spacing and no `GFX Outside range` messages; screenshot SHA-256 is `cd865014255719cd85e08c0646a60906d4100c7dc6447de5739153f7ddb13654`. The diagnostic uses a host-installed font whose redistribution terms were not reviewed, so the font and modified EPUB are excluded from the durable archive. This indicates that the exercised CFF loading path can produce a normal page with another face; it does not establish broad CFF correctness or clear the OpenDyslexic fixture failure.

The CFF QEMU run recorded two pages, 5,154 ms cold and 1,805 ms subsequent rendered-page time for the original font. The Nimbus diagnostic recorded 5,168 ms and 1,690 ms. QEMU supplied zero memory samples in both reports; these timings are emulator observations and are not memory or hardware performance measurements.

## Acceptance and follow-up

- Accepted: streamed embedded TTF/CFF resource load, per-book family lookup/isolation, cold-restart preference restoration, and staged-file cleanup at this source checkpoint.
- TTF page layout: visually normal in Pro QEMU.
- CFF page layout: not accepted for the OpenDyslexic fixture because of severe spacing and clipping. Preserve the failing image and logs as regression evidence.
- Still open: determine whether the OpenDyslexic metrics are outside the supported profile or expose a renderer line-layout bug; add a licensed representative static CFF fixture; cover malformed embedded-resource fallback and missing-glyph/mixed-script behavior in the guest.
- C3 continuation head `11fdb42dcb8ddabee9febeeec7370bbb60d0fe30` contains no publisher-family chooser. S3 continues to use the shared `ReaderPersonalizationStore` and does not add a competing menu or preference model. UI selection and persisted weight/style choice remain gated on C3's shared chooser contract.

The visual supplement contains the original TTF/CFF page screenshots, left-aligned CFF comparison, Nimbus diagnostic screenshot, sanitized range/timing summary and this report. The full original QEMU logs remain in the main checkpoint bundle; the diagnostic system-font log is not archived. The supplement contains no firmware binaries, SD images, or font source files.

The sanitized screenshots/metrics supplement is preserved in the private LFS archive at `folio-nooir/s3/validation/2026-12-04-pro-publisher-cff-visual-followup/evidence.zip` (46,492 bytes; SHA-256/LFS OID `c30e44f8522771bbe8d7cfe5bd690df9714754a09a18427a94601e0808d94992`). The mandatory pointer verifier passed before corrected payload commit `9d78b4ea0e2603088948370d67e0aa3ca1a2d935`; a fresh depth-one clone verified the outer SHA, ZIP integrity and all seven inner hashes. Archive index/recovery commit: `1598018fe09224e0aa8e1c4fb090125c1f7bae84`.
