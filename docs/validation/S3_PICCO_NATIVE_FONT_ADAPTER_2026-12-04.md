# S3 streamed-font source adapter forward-port to Picco — 2026-12-04

The Picco development branch `codex/nooir-picco-foundation-20261203` now carries the S3 `S3NativeFontSource` adapter at commit `678d6438`, rebased on Picco's then-current source. Exact build checkout was `8db9dade137cd62268a500cd869f64f50b606d77`. The candidate compiled under `nooir167_picco_exp` with SDK gitlinks `958720659ea289ae325e83db20049d0ea844800d` and `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.

The app BIN SHA-256 is `5c3d30c2a4fbeee02fddb8d2e493918c43b6347bde78770c93d10900b5110321`; paired ELF SHA-256 is `b8b9e085eadb23eecb90fd589098cf05c4248ee49fea72cbdd5d9ed22b553898`; map SHA-256 is `0a186cf7b22336adc1c2cae27e963b9d98856f4a1a187159aad61bcb2bd47376`. Application use is 37.7% of the retail-derived Picco slot, static RAM 29.1%, DIRAM 47.61%, dedicated 16 KiB IRAM 100%. No partition changes or device writes occurred.

This is firmware-compilation evidence only; Picco runtime native font rendering and physical PSRAM/lifecycle remain unvalidated. The adapter adds an owned random-access provider seam and leaves EPUB parsing and typography preferences to the C3 owner. It does not implement `@font-face` or a new catalog. The firmware pair, full linker map, build log, source patch and hashes are privately archived at `folio-nooir/s3/validation/2026-12-04-picco-streamed-font-source/bundle.zip`, 46,224,401 bytes, SHA-256/LFS OID `5801a4114add490a7e46b832332c1fdbb07762f106f057ef6159079dbdd43d9f`. Fresh-clone retrieval at payload commit `41df884` passed outer SHA, ZIP integrity and all seven embedded hashes; archive index/recovery head is `81b1f15`.

The Picco changes are on its existing draft PR #4 branch. No merge, public release, firmware write or shared Cloud configuration change was made.
