# 1.6.8 native-font externalization acceptance

**Candidate:** PR [#108](https://github.com/toshio2011/folio-nooir/pull/108). The tested PR head was `756f9f446f0747cfae08ae520f7a88e2b7537ad7`; GitHub's exact-source merge ref was `b622657497f19564aff2c6c8a36c8841b4c6ed42` (base `1979c59475c49fae310e2ca51aa5d17f07d295d4` + PR head). The current PR head `2ac84c430b0521766c577f33aaa445762d5daa76` adds documentation only; it does not change firmware. This combines S3 footprint work from PR #106 with C3 font externalization from PR #107 (`ddbffef6441e0d24f2fe80b885231e8a4b857f7e`) and keeps profile-specific bitmap/native fallback behavior. It is validated for Master review; it has not been merged to unified integration.

## Exact-source validation

| Check | Result | Evidence |
| --- | --- | --- |
| Host regression, static checks, formatting | Pass | [CI run 51836503820](https://github.com/toshio2011/folio-nooir/actions/runs/51836503820) |
| C3 and S3 firmware builds | Pass: shared C3 image for X3/Original X4, plus Pro, Classic and Picco | [Cloud run 51836503854](https://github.com/toshio2011/folio-nooir/actions/runs/51836503854) |
| Original X4 C3 firmware QEMU boot | Pass | [Cloud run 51836503854](https://github.com/toshio2011/folio-nooir/actions/runs/51836503854), QEMU boot job |
| Linux SDL2 | Pass: X3, Original X4 and Picco navigation/formats, 72-case bookshelf matrix, Reader drawers/action menu | [Simulator run 51836503876](https://github.com/toshio2011/folio-nooir/actions/runs/51836503876) |
| Picco firmware QEMU native/publisher fonts | Pass: publisher font at 8/14/22 pt; installed Lexend Deca, Bitter and Noto Serif at 8/14/22 pt; Regular/Bold/Italic/Bold Italic; page turns; Reader exit/reopen; cold preference restore; missing-pack offline fallback | [QEMU run 51836503825](https://github.com/toshio2011/folio-nooir/actions/runs/51836503825), artifact [17869201362](https://github.com/toshio2011/folio-nooir/actions/runs/51836503825/artifacts/17869201362) |

The installed-font QEMU test completed nine family/size cases, with first and cold-restart sessions for each, plus first and cold missing-pack fallback sessions. It preserved the selected Bitter/14 pt preference while rendering the built-in Lexend fallback when the installed pack was absent. Mixed English/Arabic fixture content remained present. This is emulator evidence, not physical-device acceptance.

## Current firmware footprint

The three S3 profiles and C3 image use the existing 16 MiB flash configuration. X3 and Original X4 share the same C3 image. App headroom is the unchanged app partition capacity minus the PlatformIO linked flash usage. BIN size is listed separately from linked usage.

| Device | Profile | App partition | BIN bytes | Linked flash | App headroom | Static RAM |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| X3 | shared C3 `gh_release_nooir168_dev_x4` | 6,553,600 B | 5,899,936 B | 5,885,789 B | 667,811 B | 70,404 / 327,680 B |
| Original X4 | shared C3 `gh_release_nooir168_dev_x4` | 6,553,600 B | 5,899,936 B | 5,885,789 B | 667,811 B | 70,404 / 327,680 B |
| X4 Pro | `unified_x4pro_s3` | 6,553,600 B | 5,658,576 B | 5,658,062 B | 895,538 B | 72,936 / 327,680 B |
| X4 Classic | `unified_x4classic_s3` | 6,553,600 B | 5,642,288 B | 5,641,783 B | 911,817 B | 72,728 / 327,680 B |
| BOOX Picco | `unified_picco_s3` | 15,138,816 B | 5,669,328 B | 5,668,818 B | 9,469,998 B | 75,024 / 327,680 B |

Against the preserved pre-externalization source `1979c59475c49fae310e2ca51aa5d17f07d295d4`, the current S3 linked images are smaller by 864,356 B (Pro), 864,244 B (Classic) and 864,336 B (Picco). The C3 language/hyphenation work retains its independently measured 322,838 B matched reduction; the current C3 linked image is 381,398 B below that historical source. These are whole-image comparisons across integrated source revisions, not per-resource attribution. No partition changed. The exact current C3 run reports 667,811 B headroom; that is the final linked measurement for this combined source.

Current artifact IDs and retention (all expire 2027-03-25): C3 `17868154524`, Pro `17868816860`, Classic `17868810648`, Picco `17868668389`, C3 QEMU input `17869580757`, C3 QEMU boot `17869860497`, host regression `17868277924`, SDL2/screenshots `17868699865`, and QEMU native-font evidence `17869201362`. The build workflow retained BIN/ELF/MAP and build/toolchain logs. BIN SHA-256 values are in those artifacts. QEMU artifact BIN and ELF both matched the included `SHA256SUMS.txt`; the artifact manifest contains runner-absolute file paths, so local checks were performed against the extracted payloads.

The private LFS preservation checkpoint is in archive PR [#4](https://github.com/toshio2011/nooir-artifact-archive/pull/4), at `folio-nooir/cross-device/checkpoints/2026-12-25-native-fonts-b6226574/`. Its 231,779,088-byte bundle has SHA-256/LFS OID `8290bb58f347a266dfcf0e46aa5af551e9aadff6b5786aa955ccdd89f1d8e3fe`; a fresh depth-one checkout at archive commit `1a60b0de2c73420d375fb770e174e7676f969448` passed LFS materialization, outer SHA-256, ZIP integrity and all 2,178 embedded hashes. Archive PR #4 remains unmerged pending review.

## Runtime evidence and limits

Across the 18 installed-font first/cold sessions and two missing-pack sessions, Picco firmware QEMU recorded these minima: internal free heap 223,624 B; largest internal block 160,708 B; free PSRAM 7,625,616 B; largest PSRAM block 7,325,088 B; Reader task stack remaining 3,252 B. Across 40 native installed-font render records, black/white render time ranged 156–1,239 ms and total tiled render time (including QEMU display refresh) ranged 3,125–30,810 ms. These measurements describe this QEMU model and workload, not hardware timing or physical memory behavior.

The C3/Original X4 boot was emulator-tested; X3/Original X4/Picco SDL2 results are host simulator evidence. Pro and Classic have exact firmware-build, host and shared SDL2 regression evidence; the available QEMU does not provide their Reader hardware models. Pro/Classic/Picco physical font rendering, SD installation, sleep/wake, memory, display quality and recovery remain physical acceptance gates. Production catalog signing/enrollment, OTA activation, and all firmware-write paths remain disabled.

## Follow-up review fixes (2026-12-27)

- Native family replacement now transactionally removes obsolete opposite-extension faces. V3 journals retain V2 recovery compatibility; focused transaction tests cover both TTF→OTF and OTF→TTF power-cut recovery. Cancellation arriving during streamed face validation is rechecked before publication and leaves the prior family and sequence unchanged.
- The offline native catalog signer now parses actual font metadata and requires family, weight, bold/italic selection, post italic angle, and subfamily to agree with each catalog face code. Disposable-key tests accept the 12 reviewed faces and reject family, weight, and italic mismatches.
- The exact Website fixture at `de52e0ab221572a4cb01b5e82ce97e11e31040fc` now passes the C++ pairing, Sync push, Sync snapshot pull, authenticated file PUT/GET, and unauthenticated-file rejection path over TLS-verified loopback HTTPS. This exposed a legitimate human-readable `X4 fixture` model string rejected by the C++ model token validator; model identity now allows spaces while control characters remain rejected.
- Focused local validation: 12/12 transaction/install/pairing CTests, 2/2 signer tests, the existing relay fixture, and the exact Website HTTPS exercise passed. Exact-source Actions run `52069881801` then passed the full 1,248-test host suite, including the signer and Website interoperability steps; Picco firmware compilation also passed. Pro, Classic and Original X4 C3 profile jobs remained in progress at the last check.
- The bounded benchmark compatibility attempt ran in Actions `52069881801`. It enabled the official 1.6.7 checkout's own pinned FreeInk patch hook in the temporary simulator profile without changing baseline application source. Compilation then stopped on baseline simulator HAL gaps: missing `HalClock::setUtcEpoch`, `HalStorage::readFileChecked`, and `HalStorageReadStatus`. The 1.6.8 candidate build/workload was skipped, so there are no matched runtime measurements. Further edits to the historical baseline are stopped as requested; failure log artifact `17960565273` expires 2027-03-27.
- The verified 39-capture archive remains unchanged. The current artifact and automation have no Classic Reader simulator profile or captures for Sync/Nearby, Journal, statistics, calendar, or in-reader dictionary lookup; those gallery entries remain explicitly incomplete until suitable actual simulator captures exist.
- Archive PR [#4](https://github.com/toshio2011/nooir-artifact-archive/pull/4) is now `MERGEABLE` / `CLEAN` at `14873a1997ae144327ec6288e5ff0208cf96e4cb`. It remains open for independent review; its verified LFS history and 39-capture bundle are preserved.
