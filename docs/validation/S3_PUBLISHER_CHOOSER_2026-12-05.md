# S3 shared publisher-font chooser validation — 2026-12-05

**Exact source:** `7e4b11edd52a99703b0d8b75a361f022d47fd17f`  
**GitHub Actions:** [47523778801](https://github.com/toshio2011/folio-nooir/actions/runs/47523778801)  
**Scope:** Pro and Classic firmware builds; host CTest; Classic SDL2 shared chooser, streamed CFF rendering and restart persistence.

## Results

- Pro and Classic firmware builds passed. CTest passed **834/834**. Classic SDL2 passed the five-format Reader, settings/reflow/restart, static CFF, native UI fallback and publisher chooser workflows.
- The simulator selected the shared publisher-family action, loaded its staged OpenDyslexic OTF/CFF through the S3 streamed renderer (`FamilyId=16759905076310077724`, 14 pt, 175,808 bytes), removed staged files on Reader exit, and restored the selected family after a cold process restart. Screenshots and sanitized logs are in the archive bundle.
- This uses C3's chooser and `ReaderPersonalizationStore`; S3 adds no chooser, parser or preference schema. The selection and restart result is Classic SDL2 host evidence. Pro firmware-QEMU chooser interaction, Classic firmware-level rendering and physical font behavior are not established by this run.

## Firmware provenance

| Target | BIN SHA-256 | ELF SHA-256 | MAP SHA-256 | Flash use | Static RAM |
| --- | --- | --- | --- | --- | --- |
| X4 Pro | `df2a67ca2f6bdea22de2067f8f2ac1fec4e329dd9568b23c032c3e4bc9409280` | `0976beee4e7dc8a7360c5e70da4675d7b1bb817637d94744b8541455e5e4020c` | `0e43fa19d4941823d9c4e233563c976f09d9d16717833fa5d477b444dab8fca2` | 5,687,310 / 6,553,600 B (86.8%) | 101,484 / 327,680 B (31.0%) |
| X4 Classic | `0e50bb44c7cb9800748a5f9d2743303cfe279cb7d35b66eb74bd8dce14845760` | `e2e470f5cf4697387fcf36b4441cd6ae954457de6a830fa4cd618e1c930db05f` | `1401105b2090ca04d73612e6e418a69c58b2158cf01582641eab71c7bda31f64` | 5,684,163 / 6,553,600 B (86.7%) | 101,324 / 327,680 B (30.9%) |

Both builds used Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, base SDK `958720659ea289ae325e83db20049d0ea844800d`, and S3 SDK `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. No partition or firmware-write safeguards changed.

## Durable evidence

Private LFS archive checkpoint: [`2026-12-05-publisher-font-chooser-7e4b11ed`](https://github.com/toshio2011/nooir-artifact-archive/tree/main/folio-nooir/s3/checkpoints/2026-12-05-publisher-font-chooser-7e4b11ed). Bundle SHA-256: `8dbfe45724fad2809faa7d1cd95c225a87ec1f88cb515358939782f656238388` (99,526,737 bytes; 83 embedded hashes). Archive commit `a9938523bb81c71c84466a1597e018c782e15fc0` was freshly cloned and retrieved; the materialized LFS payload passed the outer checksum, ZIP integrity and all embedded hashes. Archive index update is commit `05bdec1`.

## Remaining integration work

- Route requested CSS weight/style through the shared renderer callback and resolve generic missing-glyph fallback through master integration PR #5; retain stable `FamilyId` as the per-book selection identity.
- Validate Pro firmware-QEMU chooser use and embedded-font drawing when the harness supports the shared UI path; expand malformed-font, mixed-script and cache/lifecycle scenarios without duplicating the completed Classic SDL2 chooser run.
- Classic firmware-level Reader rendering and all physical device acceptance remain open.
