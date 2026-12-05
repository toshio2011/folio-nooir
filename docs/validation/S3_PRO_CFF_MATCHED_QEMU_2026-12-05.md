# Pro CFF QEMU with matched build artifacts — 2026-12-05

**Firmware/build source:** `53aec5ce54e1a381aea5e65e7e041ec6e4b20421`  
**Exact Actions run:** [47542122120](https://github.com/toshio2011/folio-nooir/actions/runs/47542122120), all jobs passed  
**Firmware source baseline:** `7e4b11edd52a99703b0d8b75a361f022d47fd17f`; `53aec5ce` changes evidence packaging only.  
**Test-runner metadata correction:** `5405838459bfa407fd23830134ad997ac96ac9a1` updates the QEMU report's chooser-scope wording only.

## Packaging and validation

The pinned Pro and Classic builds now preserve matching `bootloader.bin`, `partitions.bin`, `firmware.bin`, `firmware.elf` and `firmware.map`, fail if any file is absent, and emit a per-profile checksum manifest. Both package artifacts were downloaded; all five checksums passed. Build provenance reports Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, base SDK `958720659ea289ae325e83db20049d0ea844800d`, and S3 SDK `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.

Actions passed Pro and Classic firmware compilation, CTest **834/834**, and the full Classic SDL2 suite. Classic SDL2 coverage includes all five formats, settings/reflow/process restart, static CFF, the shared publisher chooser, per-book family restore, staged resource cleanup and native UI fallback.

Using the matching Pro build directory, eink-qemu 0.9.2 booted the exact Pro BIN/ELF with its pinned-build bootloader and partition table. The guest loaded the embedded OpenDyslexic static OTF/CFF face (FamilyId `5794104103827311999`, 16 pt, 175,808 bytes), rendered and turned a page, exited with one staged-face removal, cold-restarted, restored the same per-book family and removed the staged face once again. The run recorded **zero out-of-range draw records**.

The rendered-page screenshot SHA-256 is `30b9f5c109e616d2791c5d4c2d2c573eec243b3a21c39c547fc6e5f42ac333a4`; pixel comparison confirmed it is identical to the accepted post-fix screenshots from firmware checkpoints `4eae0d35` and `433440dc`.

## Artifact hashes and memory

| Profile | Bootloader SHA-256 | Partition SHA-256 | BIN SHA-256 | ELF SHA-256 | MAP SHA-256 |
| --- | --- | --- | --- | --- | --- |
| X4 Pro | `09c6a477ac9b33721e9ea455fda1e29dc5b2f35c85d0b858b693defcab6f19fb` | `bd0f7954aca2ef7d925ee21aaa1f3dc8822d1d6ce5cbbd26a135e5886bfff6ce` | `0a0ab19f870b25f88c91b03ba5d176762ec5c762846eb9985b788e03ac3dcf4d` | `1aca8e5ed7e017f8b87ea1ea19480580fcbd595748ccdaa3cbb28332858a6740` | `0e43fa19d4941823d9c4e233563c976f09d9d16717833fa5d477b444dab8fca2` |
| X4 Classic | `09c6a477ac9b33721e9ea455fda1e29dc5b2f35c85d0b858b693defcab6f19fb` | `bd0f7954aca2ef7d925ee21aaa1f3dc8822d1d6ce5cbbd26a135e5886bfff6ce` | `6dab959eb10b87dfbec274e4d6db70a7b83e2b17a40a9363c22cfdb08d7264e8` | `5bf4dcb1a4e388909f5eb138012028d8ae105d693da4bb21b963c83ef5bcd443` | `1401105b2090ca04d73612e6e418a69c58b2158cf01582641eab71c7bda31f64` |

Pro app flash use was 5,687,310/6,553,600 B (86.8%), static RAM 101,484/327,680 B (31.0%). Classic app flash use was 5,684,163/6,553,600 B (86.7%), static RAM 101,324/327,680 B (30.9%). Partition layouts are unchanged.

## Durable archive and limits

The matching binaries, boot artifacts, maps, build logs, CTest/SDL2 evidence and sanitized Pro QEMU screenshots/logs/reports are archived at [`2026-12-05-pro-cff-matched-artifacts-53aec5ce`](https://github.com/toshio2011/nooir-artifact-archive/tree/main/folio-nooir/s3/checkpoints/2026-12-05-pro-cff-matched-artifacts-53aec5ce). The 109,291,474-byte LFS bundle has SHA-256 `557d3d95a2ef5104d5387d2c4052eb36ca07d936a63277bdd345d5d345f9c05e`. Fresh depth-one recovery at archive commit `30efce8e65c9fff343395b8111267b620d4e59a8` passed LFS materialization, sidecar SHA-256, ZIP integrity and all 169 inner hashes. The archive index update is `3875309816a796c2290a87daf1801e488898147a`.

This Pro QEMU case seeds the shared per-book FamilyId directly; it validates firmware font lookup/rendering and staged-resource lifecycle, not chooser interaction. Classic chooser interaction is SDL2 host evidence. CSS weight/style resolution and generic cross-script glyph fallback remain shared Master/C3 dependencies. Classic firmware-QEMU and all physical acceptance remain open. No device was flashed; firmware-write safeguards remained active.
