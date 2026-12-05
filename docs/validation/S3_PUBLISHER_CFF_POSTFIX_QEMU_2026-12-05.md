# Pro OpenDyslexic CFF post-fix firmware-QEMU validation — 2026-12-05

## Result

The layout/draw font-ID mismatch in the S3 Reader adapter is confirmed as the source of the OpenDyslexic spacing and clipping defect. The published S3 correction in `4eae0d356ed1875c52c9666497bd3fa9ec0a2afc` passes firmware-QEMU using the exact Pro BIN from that source checkpoint.

The same embedded OpenDyslexic CFF fixture produced **1,336** `GFX Outside range` records and visibly overlapped text before the correction. After the correction, the selected text page has normal glyph placement and line spacing, no visible clipping, and **0** `GFX Outside range` records. The source correction aligns `Section::startBuild()` layout/cache identity with the native font ID used by `Page::render()`. This points to the S3 Reader integration boundary; the common glyph rasterizer rendered correctly when both paths used the same face.

## Exact inputs and results

- Firmware source: `4eae0d356ed1875c52c9666497bd3fa9ec0a2afc`; Actions run `47474769165`.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Tooling: Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0; eink-qemu 0.9.2, machine `x4pro`, panel `uc8279-68`.
- Pro BIN SHA-256 `02061b4193dcebe62b3e6cc796fa02beec231bd606661fce98f3975c553b7f2c`; ELF `9d86b867aeaf31507d76b8a78a0532b94f8c6e0824cf6f68ca2208719320374e`; MAP `e954c55485ef6c5a957db5ae0320a766008e33f1818aab190aa5292e8737cf1f`.
- Classic BIN SHA-256 `3cd8969704fe1f027eb21b5c93985262ba95247d8564c9d8091227911a67151d`; ELF `71ac373c72871ae2dfe5162b55cf6e440fdc8e38dff22053252411dc7e3a9c74`; MAP `3d6f0879d88e60255010fae141579b64b36a3d249e19b1140657147eef91746d`.
- OpenDyslexic static CFF SHA-256 `215f0b29780dbafa8c02f2f22118fb9e2ab6b27b6686e3f13c8754041a035f64`; modified EPUB fixture SHA-256 `d8ce11519320dcd972e196fa2635b5c7f7fd717c28b1848879342c5a405288d8` (matches the pre-fix fixture identity).
- Firmware logged the per-book family ID, loaded OpenDyslexic at 16 pt, rendered the text spine, and removed the staged font on Reader exit. A cold restart restored the per-book selection and cleaned up the staged face again.
- Glyph-cache teardown recorded 52/64 occupied slots and 0 evictions. Pro logs measured 2,204 bytes of image decode allocation in PSRAM; the QEMU metrics exporter did not sample minimum heap, so this run is not a heap-endurance result.
- Build memory report: Pro RAM 101,484/327,680 bytes (31.0%), flash 5,683,218/6,553,600 bytes (86.7%); Classic RAM 101,324/327,680 (30.9%), flash 5,679,915/6,553,600 (86.7%). No partition changes.

The visual comparison and raw QEMU/build evidence are preserved privately at `folio-nooir/s3/validation/2026-12-05-pro-opendyslexic-cff-postfix-4eae0d35/evidence.zip`, outer SHA-256/LFS OID `8f4f58f85dfe84acabad3008060313115466805dee3271ee91a8ae7be49c121f` (98,376,351 bytes). Fresh depth-one retrieval at archive commit `71bb0a9` passed the outer checksum, ZIP integrity and all 55 embedded checksums. The separate pre-fix archive remains at `folio-nooir/s3/validation/2026-12-05-pro-publisher-cff-renderer-diagnosis/evidence.zip`, SHA-256 `a656e39550973445c8bef3a598b1bfe9ed742b6c0fe0bbdfdf3b05582c722e89`.

## Scope and limits

This is Pro firmware-QEMU evidence. It validates one embedded OpenDyslexic CFF family and a selected per-book preference; it does not validate C3 menu wiring, font weight/style selection, mixed scripts, malformed fonts, missing-glyph fallback, Classic firmware rendering, physical display quality, or hardware PSRAM. The companion Actions run passed Pro and Classic firmware builds, applicable host CTest, and Classic SDL2 coverage. No device was flashed; firmware-write safeguards remained enabled.
