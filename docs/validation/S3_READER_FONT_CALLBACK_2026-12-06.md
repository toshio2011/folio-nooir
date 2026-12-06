# S3 production Reader font callback — 2026-12-06

## Change

Source `766bf07c1d8a6e5d9272ff48a65b3477f7b644d6` passes the existing, capability-gated S3 native publisher-font callbacks from `ReaderActivity::onGoToEpubReader()` into `EpubReaderActivity`. The callback context is the active Reader instance. This closes the production entry-point wiring gap identified in Master PR #5 while retaining C3 ownership of the chooser, catalog and `ReaderPersonalizationStore`. It adds no settings field or persistence model. The preceding implementation commit `2c870c82c3c151239451c9216a3e29545d068bbe` exposed a non-native-font simulator build-path issue; `766bf07c` fixes that compile path.

## Exact-source validation

GitHub Actions [47613834431](https://github.com/toshio2011/folio-nooir/actions/runs/47613834431) ran on the exact source above and succeeded:

- Pro `nooir167_x4pro_ble_exp` firmware compilation.
- Classic `nooir167_x4classic_ble_exp` firmware compilation.
- S3 host CTest: **837/837**.
- Classic SDL2: button smoke; EPUB/TXT/XTC/XTCH/CBZ Reader lifecycle; settings, font-size reflow and restart; static OTF/CFF; shared publisher chooser and per-book restart; native UI font and fallback.

The SDL2 run exercises the callback pathway through the shared chooser. It is host simulation evidence, not Classic firmware-QEMU or physical-device acceptance. This run did not perform a new Pro QEMU visual session; the separately archived Pro QEMU checkpoint remains the applicable evidence there.

Build reports: Pro application flash **5,687,330 / 6,553,600 B (86.8%)**, static RAM **101,484 / 327,680 B (31.0%)**; Classic flash **5,684,191 / 6,553,600 B (86.7%)**, static RAM **101,324 / 327,680 B (30.9%)**. Partition layouts and firmware-write safeguards are unchanged.

Actions artifact references (all were non-expired when recorded):

| Evidence | Artifact ID | Expiry |
| --- | ---: | --- |
| Pro firmware bundle | `15972797855` | 2027-03-06 05:35:44 UTC |
| Classic firmware bundle | `15972628266` | 2027-03-06 05:35:44 UTC |
| CTest | `15972697201` | 2027-01-05 05:39:28 UTC |
| Classic SDL2 | `15972593450` | 2027-01-05 05:47:58 UTC |

## Durable recovery

The private archive bundle is `folio-nooir/s3/checkpoints/2026-12-06-reader-adapter-766bf07/bundle.tar.zst` (98,192,023 bytes; SHA-256/LFS OID `e8b17c030e427df4320ccb295a13deb1e2a479649416e7962aa1e1cc5f3da029`). It includes source provenance, paired device build artifacts, logs and validation evidence. Nested bundles:

- Pro artifacts: 48,671,099 bytes, SHA-256 `a42da914eb09d5c8f62a02ed988ad29854981dd4348024235f42b3057cc643a5`.
- Classic artifacts: 48,488,880 bytes, SHA-256 `9a89ce0b8cf9f7c0b072542d169f6c0cfbb65c6da83f476bbd2ba181ed232e72`.
- Validation evidence: 1,024,838 bytes, SHA-256 `84d9e3b7b768e2e202969eac831daf4b423605fb9d33d52985296c4a3955abb4`.

The mandatory staged LFS pointer check passed before archive payload commit `0e9c4272513db12051a074c67c11d0e127c4d8c2`. A fresh depth-one clone retrieved and materialized the object; outer checksum, zstd/tar integrity, all three nested checksums and **52** embedded file hashes passed. Archive index/recovery update: `65bc6727dc37d5ae15f5074efb14a0f1ba752fd7`.

## Remaining boundary

CSS weight/style face requests and generic cross-script glyph fallback remain shared Master/C3 contract work. They are not implemented by this adapter wiring. Classic firmware-level Reader rendering and all physical Pro/Classic acceptance remain open.
