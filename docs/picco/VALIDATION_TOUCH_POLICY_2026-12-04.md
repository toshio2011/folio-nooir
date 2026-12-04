# Picco shared Reader touch policy validation — 2026-12-04

## Ownership and source

Picco consumes the C3 shared Reader touch policy from `32e04ef75ecd7f4a1b01de27ba06718f58af4ff2` and S3 hardware adapters. The Picco adapter retains the GPIO6 function switch and tilt handling; it advances the shared lock-transition gate from normal Reader input polling. The simulator target declares its frontlight capability and enables the shared frontlight panel UI. No duplicate settings model or gesture policy was added.

- Picco production firmware source ancestry: `6b759caa` (merge includes the latest published PR #4 branch source used at build time).
- Published Picco PR #4 branch checkpoint after test-runner coordination: `23697f9e`.
- SDK submodules: `freeink-sdk=958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3=4d01f71ec5f322987cad4a309684ae2f6f6dc047`.

## Validation

- Picco firmware and SDL2 simulator builds passed with pinned Espressif32 55.03.37 and secure system CA verification.
- Focused SDK host tests passed for TMA525C touch/power-on and Picco toggle-switch behavior.
- The five-format SDL2 host run passed EPUB, TXT, XTC, XTCH and CBZ. In every format, the scripted touch left the page unchanged while locked; GPIO6 function-switch activation unlocked touch and allowed page change; swipe-down entered the shared frontlight panel; Reader exit/reopen and page turning passed. The panel calls `HalDisplay::FAST_REFRESH`.
- The runner places XDG config, data, cache, state and runtime paths under its disposable output directory. Picco SDL2 has no dedicated Back key; scripted Back/Home key routes did not exit the Reader. The validated runner uses existing touch gestures for panel dismissal and Reader lifecycle, without adding a production workaround.

Firmware resource report: application flash `5,942,742/15,138,816` bytes (39.3%); static RAM `93,216/327,680` (28.4%); DIRAM `160,298/341,760` (46.9%); dedicated IRAM `16,384/16,384` (100%). Firmware BIN, ELF and linker map SHA-256 values are in the private archive manifest.

## Validation limits and safety

This is firmware compilation, SDK host tests and SDL2 host simulation. The simulator verifies dispatch to the fast-refresh mode but does not model physical partial-region waveforms or ghosting. Physical GPIO6 electrical assignment, tilt response and e-paper refresh remain acceptance gates. Firmware flashing, recovery, stable merge and public release were not performed. Flash-write safeguards remained enabled.

Evidence is stored in the private LFS milestone archive. Its checkpoint README provides source provenance and fresh-clone retrieval instructions after archive verification.

## Durable archive

The exact firmware pairs, maps, build logs, SDL2 reports/screenshots, host results and source provenance are preserved in the private LFS archive at `folio-nooir/s3/checkpoints/2026-12-04-touch-policy-4f40fb01/bundle.zip` (149,587,299 bytes; SHA-256/LFS OID `486a6ae9f68c2736b868ab27dd5f59a61f4209633de838c69ab6c072bf8e50de`). Staged-pointer verification passed. A fresh depth-one clone at archive commit `2afe7bdd11de61ad0586ae2332c0e3265a8c2962` retrieved the object and verified its outer hash, ZIP integrity and all 323 embedded hashes.


## Exact-source repeat — 2026-12-04

Source commit: `1cfe07b43b1aa79d53a596e86c4d6aca0ae8c755`. Dedicated [Actions run 47281944547](https://github.com/toshio2011/folio-nooir/actions/runs/47281944547) passed Picco, Pro and Classic firmware and SDL2 jobs. Picco SDL2 passed all five format lifecycles, including touchscreen lock, GPIO6 switch unlock, shared frontlight panel, Reader exit/reopen and `HalDisplay::FAST_REFRESH` dispatch.

The same run's Picco QEMU validation passed 15 Reader entry/exit sessions across EPUB, TXT, XTC, XTCH and CBZ, with 30 distinct button/touch capture pairs. Repeated XTC/XTCH exits succeeded, addressing the earlier timeout at this shorter, scripted stress level. The QEMU runner reported EPUB render totals of 747–811 ms in sampled page turns. QEMU heap/PSRAM values are simulated. It does not inject Picco gyro samples or model physical partial-update waveforms.

Exact candidate identity from the same job: BIN SHA-256 `abd38243c5c4881d3297ad300c06930872bef7501df6a4fcb652dbfff8591923`; manifest `97d003cf156c54ac5e6a86b8375d2053f181d3e0515ff15429c5ee6e4418f2ff`; matching ELF `48c835a282dd606eb1ab2d7b52779b063cc5e3187157061e7aca606e28fd82b9`; linker map `20ae337f7121e9d9af3b75cd50b9ab7e7ece5ffb6787aa54a9e88ef329f0acf6`. The QEMU log separately records staged-flash digest `c4faa808b66a0687d1efd40900e220d7725fc7dcaeeb758b7c793e2ff3a59da8`; retain it as a runner-level flash identity, distinct from the app BIN hash.

The Picco Actions evidence bundle is artifact `15817900674`, 52,200,771 bytes, ZIP SHA-256 `43cd05cb70411cbc009ade9735790abd6b1e968cc456924488ce1110be1a1e44`, retained by GitHub Actions through 2027-03-04. It contains the BIN, manifest, ELF, MAP, checksums, QEMU logs/heap snapshots, SDL2 report/screenshots and runner provenance. Pro and Classic have separate artifacts in that run.

Build reports 5,942,070 bytes flash use of the configured 15,138,816-byte app slot and 93,216/327,680 bytes static RAM. The slot size comes from the retail-derived checked-in partition table; it is not independently measured on the physical Picco. No partition, bootloader, OTA metadata or safeboot region was changed.