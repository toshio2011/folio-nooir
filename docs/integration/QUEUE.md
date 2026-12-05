# Shared integration queue

This queue records exact source revisions and evidence before any workstream increment is consumed. A source commit is not automatically accepted just because it is newer. Recheck the linked run and source identity when updating a row. Keep separate SDK gitlinks and artifact identities.

| Workstream | Frozen audit snapshot | Latest evidence-backed source checkpoint | Validation evidence and limits | Queue state |
| --- | --- | --- | --- | --- |
| C3 shared app / X3 / Original X4 | `13ec6a5103ba819690e6c80f69c19031da567e13` | `13ec6a5103ba819690e6c80f69c19031da567e13` | Actions [47476056607](https://github.com/toshio2011/folio-nooir/actions/runs/47476056607): host regression 991/991, Original X4 production and QEMU-visible profiles compiled, QEMU boot reached app marker. Flash 5,865,647 / 6,553,600 B; static RAM 69,524 / 327,680 B. No physical acceptance. Later integration-only source changes still need exact-head validation. | Base retained; queue shared features as reviewed slices. |
| S3 X4 Pro / X4 Classic | `4eae0d356ed1875c52c9666497bd3fa9ec0a2afc` | `1fb48c6b5d284a4a5a63027ad5ebd3dddf399c8d`; active branch tip `0101b3664bcf109739d540769a206a518a332908` | Actions [47479897489](https://github.com/toshio2011/folio-nooir/actions/runs/47479897489) passed at `1fb48c6`. The two commits through active tip `0101b36` modify only `PORT_HANDOFF.md`, `docs/S3_1.6.8_PROGRESS.md`, and `docs/integration/S3_ADAPTER_INVENTORY_1_6_8.md`. Earlier exact-source resume records host 752/752 and Pro five-format QEMU/native TTF/CFF family coverage. No physical PSRAM/peripheral acceptance. | Current source code remains evidence-backed; keep Pro/Classic adapters and native rendering isolated. |
| Picco | `e2d9e906b9e06e412023aec77b368a1d4b0290fc` | `5ac7aa126572d234d2af1764ad861fe401452c47`; active branch tip `5bfcdedcd7d734c2a7b1782b5d0273b5b7db6fb0` | Picco Actions [47482185516](https://github.com/toshio2011/folio-nooir/actions/runs/47482185516) passed at `5ac7aa1`; generic CI run [47482185521](https://github.com/toshio2011/folio-nooir/actions/runs/47482185521) was still in progress at review. The two commits through active tip `5bfcded` modify only `docs/picco/HANDOFF.md`. Later runs on `5bfcded` were cancelled. No physical partition, PSRAM or recovery acceptance. | Current source code remains evidence-backed; preserve Picco partition, HalFile ownership, GPIO6, touch/tilt/frontlight/charger and stock-recovery safeguards. |

## Intake rules

- Newer workstream commits enter here with an exact commit, parent/source relationship, SDK gitlinks, relevant test/build run IDs, artifact hashes and remaining limits.
- Never consume an unvalidated tip by moving a branch or merging a whole workstream. Review a bounded source slice against the C3 base and its tests.
- Keep C3 `freeink-sdk` at its own pin and S3/Picco `freeink-sdk-s3` at its own pin. These are not interchangeable.
- Coordinate intake and evidence through the existing shared integration PR [#4](https://github.com/toshio2011/folio-nooir/pull/4). Do not modify the source workstream branches from this integration checkout.
