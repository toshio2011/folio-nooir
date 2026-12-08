# Folio Nooir centralized artifact archive

## Pro QEMU native SD style-set supplement — 2026-12-08

- Pro firmware-QEMU 0.9.2 used the exact Pro BIN from source `a3fdceb12c83bd82c1822e1e203aca7d17835ee5` (BIN SHA-256 `c29b94736fbf7a6dc1145337c7709dfb51e4c50601207a7e8ca7ff00afb97429`). Four actual Noto Serif TTF faces were staged on SD and rendered from a mixed Regular/Bold/Italic/BoldItalic EPUB at 8/14/22 pt. Each guest logged `resident_faces=1 styles=4`; screenshots were visually inspected. At 22 pt, the book reflowed to two pages.
- Emulator readings: cold layout 5.64–5.85 s; first render 4.10–4.29 s, 22 pt second page 1.62 s. Cache remained at 64 KiB/64 slots with 314–344 evictions. After Reader exit, free heap was 186,860–186,988 B, largest block 139,252 B, minimum free 172,236–172,732 B; native-font release recovered about 4.5 KiB with the largest block unchanged. These are QEMU-only measurements.
- Private LFS evidence: `folio-nooir/s3/validation/2026-12-08-pro-qemu-native-sd-style-a3fdceb1/evidence.zip`, 169,589 bytes, SHA-256/OID `d7e23fc76152911ddd55d80830ccf4813abc0ce19c252a88ddf41ecb019affb5`. The bundle contains sanitized runner/logs, metrics, screenshots, mixed-style fixture and 69 embedded checksums. Payload/retrieval record: [`47cf1b2d`](https://github.com/toshio2011/nooir-artifact-archive/commit/47cf1b2d9966fe6864928200466688ccfa34b43b); fresh-recovery index: [`c20c8fc1`](https://github.com/toshio2011/nooir-artifact-archive/commit/c20c8fc1c8ccb2cec05fbb61ffa82442f16f89f8). A separate depth-one checkout verified the LFS object, sidecar, ZIP and all 69 hashes.
- Physical panel, PSRAM, SD/USB lifecycle and power acceptance remain open; no device was flashed. See [`S3_NATIVE_SD_STYLE_RESOLVER_2026-12-08.md`](validation/S3_NATIVE_SD_STYLE_RESOLVER_2026-12-08.md).

## S3 native SD style resolver — 2026-12-08

- Exact firmware source `a3fdceb12c83bd82c1822e1e203aca7d17835ee5`; Actions `48024507099` passed Pro and Classic firmware builds, CTest **851/851**, and Classic SDL2 including static OTF/CFF Reader rendering, chooser/restart, and native UI fallback.
- Pro build report: application flash 6,201,426/6,553,600 B (94.6%), static RAM 101,556/327,680 B (31.0%). Classic: 6,198,331/6,553,600 B (94.6%), static RAM 101,396/327,680 B (30.9%). These are link/build measurements; runtime heap and PSRAM behavior remain unmeasured.
- Private LFS bundle: `folio-nooir/s3/checkpoints/2026-12-08-native-sd-style-resolver-a3fdceb1/bundle.zip`, 101,531,444 bytes, SHA-256/OID `0760ee94d5f73587964897faa9a78f42365c074d71c26abd87f3606438271f03`. It includes matching Pro/Classic BIN/ELF/MAP and boot/partition artifacts, dependency/build/memory/test logs, Classic SDL2 screenshots/fixtures, source report and 138 inner checksums. Payload commit `b64d581cae097e027a2650cc543c007017b89be2`; recovery/index record `89706f0b356cf317582537bf4ed250165c7bd759`.
- Mandatory LFS pointer verification passed before upload. A separate depth-one checkout retrieved the current LFS object and verified the sidecar SHA-256, ZIP integrity and all 138 embedded SHA-256 entries.
- Actions artifacts: Pro `16152470277`, Classic `16151362530` expire 2027-03-08 08:57:25 UTC; CTest `16151587359` expires 2027-01-07 09:02:02 UTC; Classic SDL2 `16152515908` expires 2027-01-07 09:09:48 UTC. Private LFS is the durable copy.
- Pro firmware-QEMU style-set rendering, actual SD-pack lifecycle/runtime measurements and physical acceptance remain open. Embedded Noto Serif and Arabic/Quran fallback remain. No device was flashed and no firmware-write safeguards changed.

## S3 shared per-book native font activation — 2026-12-08

- Firmware source `d3470ade0b6ecb9ab5d555ef97c92503458a7539`; Actions `48010780154` passed Pro/Classic firmware builds, CTest **847/847**, and Classic SDL2. Pro firmware-QEMU confirmed per-book Bitter 22 pt overrides global Lexend Deca 14 pt and restores after cold restart.
- Private LFS path `folio-nooir/s3/checkpoints/2026-12-08-per-book-native-font-d3470ade/bundle.zip`: 101,808,577 bytes; SHA-256/OID `a17c53440211f2fd000da00562b013511ccf2c11d85ca5ab606df6833e6e0fb1`. It contains matching BIN/ELF/MAP and boot/partition artifacts, memory/build/dependency logs, CTest and Classic SDL2 evidence, Pro QEMU logs/screens/heap snapshots and runner, with 209 embedded SHA-256 entries.
- The mandatory staged-pointer verifier passed before payload commit [`1cdce89`](https://github.com/toshio2011/nooir-artifact-archive/commit/1cdce894dabf4d18ec3a3b594da2d5ddd4f031b6). A fresh depth-one clone pulled the LFS object and passed sidecar SHA-256, ZIP integrity and all 209 embedded hashes. Recovery record commit: [`6154007`](https://github.com/toshio2011/nooir-artifact-archive/commit/6154007).
- Current archive summary/index status was refreshed without changing payload history at `cdba624`.
- Actions artifacts: Pro `16145806352` and Classic `16144959063` expire 2027-03-08; CTest `16145561983` and Classic SDL2 `16145543202` expire 2027-01-07. The private LFS bundle is the durable copy.
- QEMU memory and timings are emulator-only; no physical testing or firmware write occurred. Noto Serif and Arabic/Quran fallback remain. PR #28 merged to unified integration at `d47c2952`; PR #30 remains open and gates CSS face activation. See [`S3_SHARED_BUILTIN_FONTS_2026-12-08.md`](validation/S3_SHARED_BUILTIN_FONTS_2026-12-08.md).

## S3 PR #32 shared built-in fonts — 2026-12-08

- Firmware source `49b9a3634f0fbb509b63021c29a1a4380505572b`; shared settings contract `dc7447b0e2771eadcf644aae731f75b06ec6d110`; Actions `48004361162` passed Pro/Classic firmware, CTest **847/847**, and Classic SDL2.
- Private LFS payload `folio-nooir/s3/checkpoints/2026-12-08-shared-font-contract-49b9a36/bundle.zip`: 102,264,392 bytes; SHA-256/OID `10e3a494c110d879396c27b4e228e3d36a3e6714c363e98cdae3ab1e996e8319`. It includes BIN/ELF/MAP and boot/partition pairs, memory/build/dependency logs, CTest and Classic SDL2 evidence, active Pro QEMU screenshots/logs/heap snapshots, runner source and 265 embedded hashes.
- The mandatory staged-pointer gate passed before payload commit `bc894780579c28fd051c50e856a581a0930fb4d0`. Fresh depth-one LFS retrieval at that commit verified the outer checksum, ZIP CRC and all **265** embedded hashes. Archive index update: `c9c0fab`.
- Actions artifact IDs/expiry: Pro `16143086750` and Classic `16143162088` expire 2027-03-08; CTest `16143220857` and Classic SDL2 `16142343758` expire 2027-01-07. The private archive is the durable recovery source beyond Actions retention.
- Pro firmware-QEMU confirmed active Lexend Deca at 8/14/22 pt and Bitter at 14 pt. Linked app use is 6,197,142/6,553,600 B Pro and 6,194,103/6,553,600 B Classic. Noto Serif/Arabic fallback remain. At this checkpoint CSS face activation awaited PRs #28/#30; PR #28 later merged at `d47c2952`, while PR #30 remains open. No physical validation or firmware write occurred.
- Full measurements and validation limits: [`S3_SHARED_BUILTIN_FONTS_2026-12-08.md`](validation/S3_SHARED_BUILTIN_FONTS_2026-12-08.md).

## S3 production Reader font callback — 2026-12-06

- Exact source `766bf07c1d8a6e5d9272ff48a65b3477f7b644d6`; Actions `47613834431` passed Pro and Classic firmware builds, CTest 837/837 and Classic SDL2. Artifact IDs, expiry and validation limits are in [`S3_READER_FONT_CALLBACK_2026-12-06.md`](validation/S3_READER_FONT_CALLBACK_2026-12-06.md).
- Private LFS payload: `folio-nooir/s3/checkpoints/2026-12-06-reader-adapter-766bf07/bundle.tar.zst`, 98,192,023 bytes, SHA-256/LFS OID `e8b17c030e427df4320ccb295a13deb1e2a479649416e7962aa1e1cc5f3da029`. Contains Pro/Classic BIN/ELF/MAP and boot artifacts, logs, checksums and test evidence; staged pointer verification passed.
- Payload commit `0e9c4272513db12051a074c67c11d0e127c4d8c2`; fresh depth-one LFS retrieval passed outer hash, zstd/tar integrity, three nested checksums and all 52 embedded file hashes. Index/recovery update: `65bc6727dc37d5ae15f5074efb14a0f1ba752fd7`.

## S3 PR #6 settings adoption checkpoint — 2026-12-05

- Source `aecd8fb66503550cc8026b38dc94e9a9db9ad371`, Actions `47513244324`; Pro and Classic app-only BIN/ELF/MAP, CTest 834/834, Classic SDL2 five-format/settings/font evidence, and Pro settings/recovery QEMU evidence.
- Private LFS path: `folio-nooir/s3/checkpoints/2026-12-05-reader-settings-pr6-aecd8fb/bundle.zip`; 107,923,975 bytes; SHA-256/OID `275bb3368a99022305ca31218b6726c0fc7ec811875a3bcb3f223eef14666f5e`. Archive pointer was checked by `scripts/verify_git_lfs_staging.py`; fresh depth-one clone at payload commit `945c7fda79c2ae92f15eb88baf29629df229ca46` verified LFS retrieval, outer checksum, ZIP integrity and all 141 inner hashes.
- Recovery record and central index: archive main commits `91727f3` and `995ba1e`.

## Pinned S3 hardware-host follow-up — 2026-12-05

- Evidence: `folio-nooir/s3/validation/2026-12-05-hardware-host-followup/evidence.zip`, 4,126 bytes, SHA-256/LFS OID `05d74372cbc0d3b475b089bebcdffc041b77e765f3747a0c93c97d3464bbb430`.
- Fresh depth-one clone at payload commit `6711c0be9b30d10305a1c5b89030382c43dd7a17` verified LFS retrieval, sidecar SHA, ZIP integrity and all eight embedded hashes. Archive index/recovery commit `47addaa`.
- Exact pinned S3 SDK host mocks passed for SD save/recovery and SDMMC ownership; USB MSC checked writes, suspend and I/O drain; two IMU sleep/wake paths; BLE HID; Nearby Wi-Fi/ESP-NOW; and input button agreement. Mock-only, no physical acceptance.

## Pro repeated font-session fragmentation evidence — 2026-12-05

- Payload `folio-nooir/s3/validation/2026-12-05-pro-font-fragmentation-433440dc/evidence.zip`: 1,387,938 bytes, SHA-256/LFS OID `7167efa4958596b876f3aa9411dfed350d6c14300b0ab5eab9e46de81fcca304`.
- Payload commit `4dcc52a113919abb6b4bd7a0a20f6c8c7c92f204`; fresh depth-one clone verified LFS retrieval, sidecar checksum, ZIP integrity and all 167 inner hashes. Archive index/recovery commit `ec95e62`.
- Eleven Pro firmware-QEMU Reader lifecycles on exact source `433440dc`: after warm-up, ten exit heap samples varied 4 B, largest internal free block remained 139,252 B, and emulator PSRAM free recovered to the same 7,669,516 B. No physical memory claim.
- The local run's sparse disposable SD image was removed only after archive retrieval and verification. Logs, frames, memory snapshots and runner remain archived and locally available.

## Pro multiscript font fallback/cache evidence — 2026-12-05

- The bundle at `folio-nooir/s3/validation/2026-12-05-pro-font-multiscript-433440dc/evidence.zip` is 161,879 bytes, SHA-256/LFS OID `ea5288196f4852449296028f0b2bf67ac336c4c944794d93942b46fc7e3816c9`.
- Corrected sanitized payload commit `16e56144ae745e746f9011430d6bba1f00dc401b`; fresh depth-one clone retrieved LFS and verified the outer hash, ZIP integrity, all 45 embedded hashes, and absence of absolute checkout paths. Archive index/recovery update `118eafc`. The earlier object remains in archive history.
- This supplements the exact-source Pro QEMU typography report with Greek, Cyrillic and interleaved mixed-script logs, screenshots, heap/cache data and reusable runner source. Sparse virtual SD images are excluded. Generic non-Arabic fallback and CSS weight/style face mapping remain shared integration requirements; this is not physical-device validation.

## Current-source Pro native-font QEMU evidence — 2026-12-05

- Source `433440dcb361b14f43d4cbab79e7b7fef1e68751`; Actions `47479830906` supplies the exact app pairs/maps in a separate checkpoint bundle.
- The sanitized QEMU evidence is at `folio-nooir/s3/validation/2026-12-05-pro-native-fonts-433440dc/evidence.zip`, 104,521 bytes, SHA-256 `8bfcf75ea0723dec8f75c5c63f8477124a807bdc6359981509c7993f3c8d2772`. It contains current-source CFF and cold-restart logs, cache saturation, Arabic fallback, malformed CFF fallback/cleanup, screenshots, provenance, and 19 inner payload hashes. Reproducible 2 GiB SD images and font bytes are excluded.
- The archive payload commit was rebased normally after a concurrent update; there was no force-push. Fresh depth-one clone at archive commit `ae69661` pulled LFS, verified the outer checksum and ZIP, and passed all 19 inner hashes. The recovery/index update is `f06845a`.
- CFF screenshot is pixel-identical to the accepted `4eae0d35` post-fix screenshot; both current render and cold restart have zero out-of-range draws. Cache stress filled 64 slots and evicted 2,326 glyphs. The malformed publisher CFF test rejected the face, rendered fallback and removed the staged file through cold restart. These are QEMU results only.
- See [`S3_PRO_NATIVE_FONT_QEMU_2026-12-05.md`](validation/S3_PRO_NATIVE_FONT_QEMU_2026-12-05.md) for exact measurements and limitations.

## S3 integrated external resources and publisher fonts — 2026-12-04

- Exact source `fbcba9c2bb3ada2f7f7952bbb92b39337ef81d38`; Actions `47354386390` passed CTest, Pro and Classic app-only builds and Classic SDL2. Base/S3 SDK pins and Python/PlatformIO versions are embedded in the bundle manifest.
- Payload: `folio-nooir/s3/checkpoints/2026-12-04-fbcba9c2/bundle.zip`; 303,256,912 bytes; SHA-256/LFS OID `8e6a98a97baf7f5f882237275b229de6dcf6cd769df07272b95a7e296d6580b3`. It contains CI and local firmware pairs/maps, matched baseline binaries/maps, host CTest, Classic SDL2, Pro firmware-QEMU logs/screenshots, 30 language + nine CPHY v1 packs, 229 inner hashes and source provenance. Disposable QEMU SD images are excluded.
- The mandatory staged LFS pointer verifier passed before payload commit `8b2fcefe2f613f1782e8370bee9c8b8fd7504eb7`. A fresh depth-one clone pulled the payload; sidecar checksum, ZIP integrity and all 229 embedded hashes passed. Archive recovery/index commit was `57ddd5c3e9a97585022b39e314803d880cad907f` before the visual follow-up; see supplemental recovery below.
- CI output identities: Pro BIN/ELF/MAP `b7f158eb2bc89d0cde22a5f8ab849572febcb7c4e8bb04cc102e79cbbd7a2e51` / `717db389fb69feb1e6e8d4cedb71777b519bbd36d732dc83c31fb15f6f27619f` / `680324f2886ecfc4dc6b4f47480ecdcffbf771dbad8fe0e6c08b665c9ea9de79`; Classic `36833195f201bf7ea49544a0d069917a790e8e05971eeabb00b4670e3ea61284` / `654db63c629d2548ef8998341e7ef882bf265fbcf8d8ff1d9456ce2aa0fac53b` / `1f64a254cf450087220215997a2d46a91ebf0087a3fe03534cde4e18a7c2a8eb`. QEMU used the separately preserved local Pro pair; its BIN/ELF hashes are in [`S3_EXTERNAL_RESOURCES_PUBLISHER_FONTS_2026-12-04.md`](validation/S3_EXTERNAL_RESOURCES_PUBLISHER_FONTS_2026-12-04.md). CI and local binaries are not byte-identical.
- Independently measured matched app flash reduction: Pro 548,524 B, Classic 548,564 B; partitions unchanged. Publisher chooser UI/runtime weight-style preference remain pending the C3 shared UI contract. No firmware was written or publicly released.

Use one **private** GitHub repository with Git LFS for large, generated Nooir artifacts. Keep source, architecture records, manifests, checksums, validation summaries and recovery instructions in the reviewed source repositories. Keep BIN/ELF files, emulator images, screenshots, large logs, linker maps and evidence bundles in the archive. Do not put experimental firmware in ordinary source history or create a public firmware release.

## Pro embedded publisher CFF visual follow-up — 2026-12-04

- Exact firmware/source checkpoint: `fbcba9c2bb3ada2f7f7952bbb92b39337ef81d38`; Pro BIN SHA-256 `8f8992624079003c76eb924f687d4677c260a4b080566f54048802fce862759e`, ELF SHA-256 `1f6688a70cbbd836689ee16a3cbeabe79597b5f94541165b6f7765917bd2f226`.
- Payload: `folio-nooir/s3/validation/2026-12-04-pro-publisher-cff-visual-followup/evidence.zip`; 46,492 bytes; SHA-256/LFS OID `c30e44f8522771bbe8d7cfe5bd690df9714754a09a18427a94601e0808d94992`. It includes TTF and CFF screenshots, sanitized QEMU timing/range summaries and inner checksums. It excludes firmware, SD images and font bytes.
- Mandatory LFS staging pointer verification passed before corrected payload commit `9d78b4ea0e2603088948370d67e0aa3ca1a2d935`. A fresh depth-one clone retrieved the object, verified the sidecar hash, passed ZIP integrity and all seven embedded hashes. Archive index/recovery commit: `1598018fe09224e0aa8e1c4fb090125c1f7bae84`.
- Evidence classification: embedded TTF layout was normal. OpenDyslexic CFF loaded and cleaned up but showed severe spacing/clipping and 1,336 out-of-range graphics records per run; it is not visually accepted. A host-installed Nimbus CFF diagnostic rendered normally but is not a licensed acceptance fixture. Full report: [`S3_PUBLISHER_CFF_VISUAL_FOLLOWUP_2026-12-04.md`](validation/S3_PUBLISHER_CFF_VISUAL_FOLLOWUP_2026-12-04.md).

## Pro native-font family endurance supplement — 2026-12-04

- Evidence path: `folio-nooir/s3/validation/2026-12-04-pro-native-font-family-endurance/evidence.zip`; size 242,291 bytes; SHA-256/LFS OID `1067861fa14798611262d0726491f3d0b042cc5b0a1e8295a764674e8619d8cb`.
- Payload commit `0aecbfa`; source archive index/recovery update `d23dffa` (full head verified in the private archive worktree). The staged LFS pointer gate passed before commit.
- A fresh depth-one clone at `0aecbfa` retrieved the object; `sha256sum -c evidence.sha256`, ZIP integrity and all 23 inner hashes passed. The ZIP excludes the disposable 2 GiB emulator image. Matching BIN/ELF and full linker maps remain in the exact-source checkpoint bundle above.
- Bundle contents: current Pro firmware-QEMU family-cycle logs/screenshots, runner, clean CTest configure/build/run logs (752/752), and linker section/top-symbol summaries. No firmware was written or published as a release.

## Picco streamed-font adapter forward-port — 2026-12-04

- Picco source branch `codex/nooir-picco-foundation-20261203`, adapter commit `678d6438`, build checkout `8db9dade137cd62268a500cd869f64f50b606d77`. The `nooir167_picco_exp` BIN/ELF/MAP and successful build log are in `folio-nooir/s3/validation/2026-12-04-picco-streamed-font-source/bundle.zip`.
- Bundle size 46,224,401 bytes; SHA-256/LFS OID `5801a4114add490a7e46b832332c1fdbb07762f106f057ef6159079dbdd43d9f`; staged pointer verification passed. Payload commit `41df884`; fresh depth-one clone passed the sidecar hash, ZIP integrity and all seven embedded hashes. Archive index/recovery update `81b1f15`.
- Validation is firmware compilation only. This adapter is on Picco's existing draft PR #4 development branch; no flash, merge or public release occurred. Full hash and limitation report: [`S3_PICCO_NATIVE_FONT_ADAPTER_2026-12-04.md`](validation/S3_PICCO_NATIVE_FONT_ADAPTER_2026-12-04.md).

## S3 hardware lifecycle host mocks — 2026-12-04

- BLE keyboard, Nearby Wi-Fi/ESP-NOW, SDMMC, USB MSC, RTC/PMIC, IMU/tilt/sleep-wake, Picco frontlight and battery/power mock logs are at `folio-nooir/s3/validation/2026-12-04-s3-hardware-lifecycle-host/evidence.zip` (6,158 bytes; SHA-256/LFS OID `c08ab787ed455d7b9c8254513faed79a481da7bfd22bb89af0a80c1faa7cbaba`).
- LFS pointer verification passed before payload commit `accf5e8`. Fresh depth-one clone verification passed sidecar SHA-256, ZIP integrity and all 13 embedded hashes. Recovery/index commit `a275ba3`.
- This is host/mock evidence only. Stock Picco frontlight/battery runner failures were due to a missing `gpio_set_level` test-stub declaration; exact test sources passed with a temporary host-only declaration. See [`S3_HARDWARE_LIFECYCLE_HOST_2026-12-04.md`](validation/S3_HARDWARE_LIFECYCLE_HOST_2026-12-04.md) for details and boundaries.

## S3 current-source continuation — 2026-12-04

- Exact S3 checkout `bf3f8f6d38c9118e0240c57d8668693606cbda15`; Pro/Classic firmware BIN/ELF pairs and normalized maps, build/CTest logs, Pro five-format QEMU and external TTF/CFF family-switch evidence are archived at `folio-nooir/s3/checkpoints/2026-12-04-resume-bf3f8f6d/bundle.zip`.
- Bundle size 98,858,390 bytes; SHA-256/LFS OID `ce6efc31a60417ddfc98a65a033476e003720169047389a18f9f976f0275f160`. Mandatory staged-pointer verification passed. Archive payload commit `5bd6013aa4d225af20c9e009eb30bc52bef9313e`; sidecar correction `2cde0de0fb460abef7b51c97d0649f22b36e41fa`; fresh-recovery/index record `66cb9ff888f5a167e76e2a5d9ad8b7bf5a957994`.
- A fresh depth-one clone installed Git LFS, retrieved the object, verified `bundle.sha256`, passed `unzip -t`, and matched all 315 embedded SHA-256 entries. The bundle excludes disposable virtual SD images. No public release or firmware write occurred.
- At bundle capture the C3 checkout had not yet been refreshed; a later read-only refresh inspected C3 head `0637298e3327a220d53c096f90d20993dfe4d904`, including `f2c9e1d3`. This bundle still contains no publisher-font integration or external-language catalog migration; see [`S3_CURRENT_SOURCE_RESUME_2026-12-04.md`](validation/S3_CURRENT_SOURCE_RESUME_2026-12-04.md) for the updated shared-contract review.
- The post-capture source-contract addendum is in private archive README commit `377abac0ceddda78b55bbb2c930e4b6de7c40dd8`; the artifact index/recovery head is `adcbcea6ba648dbee0b8dea8f4e7fa476e40c470`. Neither commit changes the preserved LFS bundle or its capture-time manifest.

## Pro current-source native-font long-session QEMU — 2026-12-04

- The exact Pro BIN from the current-source checkpoint completed 33 Reader entries/exits in a single QEMU guest, alternating two EPUBs, 34 page turns and UI font-size reflow. Internal free heap at Reader exit varied by 580 B; the largest block remained 147,444 B. The 64 KiB / 64-slot CFF glyph cache peaked at 53 occupied slots without eviction. Full measurements and evidence boundaries are in [`S3_PRO_QEMU_LONG_SESSION_CURRENT_SOURCE_2026-12-04.md`](validation/S3_PRO_QEMU_LONG_SESSION_CURRENT_SOURCE_2026-12-04.md).
- Evidence payload: `folio-nooir/s3/validation/2026-12-04-pro-native-font-current-source-long-session/evidence.zip`, 3,353,718 bytes, SHA-256/LFS OID `562813f53f80ad9e828e2b9e81d3890bf7ad8f3fa94320ae969f421b69c91f01`; 383 inner SHA-256 entries. It contains sanitized logs, snapshots, screenshots and the runner; the disposable SD image and duplicate firmware binaries are excluded.
- Mandatory staged LFS pointer verification passed. Payload commit `969ff97f9f22e3fcbafd508933892213b20615cd` uploaded normally; a fresh depth-one clone at that head retrieved the object, verified `evidence.sha256`, passed `unzip -t`, and matched all 383 embedded hashes. The artifact index now points to that same recovery head.
- Archive README/index recovery note was published at `10bc91dc439c8b0316d6fa26b72adebbae5e3a2c`; no payload or prior archive history was rewritten.

## S3 native UI font and current-source family lifecycle — 2026-12-04

- Firmware/source checkpoint `91aa1dab7c387cf0b006d1b9fe3d9f7d15a8eea8`; Pro and Classic BIN/ELF pairs, normalized linker maps, build logs, CTest output, Classic SDL2 screenshots/logs, Pro firmware-QEMU family-switch logs/screenshots, runners and fixtures are stored at `folio-nooir/s3/checkpoints/2026-12-04-native-ui-font-91aa1dab/bundle.zip`.
- Bundle size 102,431,562 bytes; SHA-256 and LFS OID `01536f5a981dca3e3262212f73875971a3ec69d7df0d70f0c9a13d45da10263e`. Staged pointer verification passed before payload commit `8ebaa47b730774904bfae5c166c6e104c0415778`.
- A fresh depth-one clone pulled the LFS object, verified `bundle.sha256`, passed `unzip -t`, and verified all 52 inner SHA-256 entries. The current archive index/recovery commit is `ad031b7` (`ad031b732d9143cf8d4ab9187afd63ba8d747eb4`).
- The bundle contains no disposable QEMU SD image or runtime credentials. Binary outputs remain private; no public release was created. The source branch stores documentation and checksums only.

### Classic SDL2 Arabic fallback supplement

- Separate supplemental evidence `folio-nooir/s3/validation/2026-12-04-classic-native-ui-arabic-fallback/evidence.zip`: 10,732 bytes; LFS SHA-256/OID `49fb02a957571be9221d760a8efa1bf8fbb6aeb95f1e724764b24988fe4b6360`.
- Payload commit `8fe00b0cf9b7c232d212fa3a0c3494a1174116c1`; fresh depth-one clone passed the outer checksum, ZIP integrity and all four embedded hashes. Updated archive index/recovery commit `60fedcaa76c63ee67f99fbdaa6aa3b0529451aa7`.
- The localized Arabic UI run with selected OpenDyslexic CFF emitted no missing-glyph diagnostic. This only validates the existing Arabic-specific fallback route at Classic SDL2 host level.

### Classic SDL2 malformed native UI font recovery

- Supplemental payload `folio-nooir/s3/validation/2026-12-04-classic-native-ui-malformed-font/evidence.zip`: 15,715 bytes; LFS SHA-256/OID `19b6c0403602e262b7f8021c018d97fd693ddd405823da646b42266f6e61b00c`.
- Payload commit `35bca88c556608f5b44e1ee376aef81b5c1c8cb9`; fresh clone passed sidecar, ZIP integrity and all five inner hashes. Archive index/recovery commit `ad864006b85bc4ebf8a7754b7c3bdf8a4605da04`.
- The malformed native UI face was rejected; its invalid persisted selection was cleared after a verified settings write, and its home screenshot matched built-in UI. This is host-only UI fallback evidence, not malformed EPUB Reader font recovery.

## Classic SDL2 five-format, settings restart and static OTF/CFF — 2026-12-04

- Source commit `e5eb282075ea709cd9f95b69f85618b9373b076b`, firmware source input `3faf4da184ea234276bcb5a8136676b8e16daa16`; GitHub Actions `47234768088` passed both jobs. CTest passed 732/732.
- Classic SDL2 passed EPUB/TXT/XTC/XTCH/CBZ page-turn and Reader exit/reopen; button-driven 14→16 pt reflow and simulator restart restored font size and EPUB spine/page `[1,0]`. The isolated OpenDyslexic static OTF/CFF run passed family discovery, body rendering difference, page turn and Reader exit/reopen. CBZ logs confirm page 2 restoration; the screenshot hashes differ because a transient prefetch overlay is gone after reopen.
- Evidence is host simulation and host tests only, not firmware QEMU or physical validation. Detailed report: [`S3_CLASSIC_SDL2_ACTIONS_47234768088_2026-12-04.md`](validation/S3_CLASSIC_SDL2_ACTIONS_47234768088_2026-12-04.md).
- Private LFS payload `folio-nooir/s3/validation/2026-12-04-actions-47234768088/evidence.zip`: 686,761 bytes, SHA-256/LFS OID `9c277dc63d3a3299a8923ed614d9a85542a2eabfde0f484bbb177c27cf0256e4`. Archive commit `64eaba3`; a fresh depth-one clone retrieved the payload, verified sidecar SHA-256 and ZIP integrity, and checked all 54 embedded hashes. The mandatory LFS pointer staging check passed before commit.

## Pro native CFF glyph-cache saturation — 2026-12-03

- Documentation checkout `f6526398ded1a61504f444e6be38075dd563e331`; firmware remains the preserved Pro CFF candidate from `2756113f2ebd9e8c05cf33e817655f1883fa338f`. No new BIN/ELF was built or written.
- One X4 Pro firmware-QEMU guest rendered seven pages/six turns from a deterministic 12-chapter Latin-1 EPUB. The 64-slot/65,536 B cache reached capacity and reported 2,326 evictions; no unavailable glyph was logged for the selected supported codepoints. Internal heap recovered from 188,548 B active to 198,416 B after Reader exit; largest block recovered from 142,952 B to 143,236 B. This is emulator evidence for this fixture only.
- Evidence payload: `folio-nooir/s3/validation/2026-12-03-pro-qemu-native-font-cache-stress/evidence.zip`, 188,629 bytes, SHA-256/LFS OID `cd8a03f0744e7acb6d13a56964fd04efab67383e3e59ba013018e61e77bd70e4`. Payload commit `0678a9ca48977d13f7d30a3ffec37385afc90461`; recovery/index commit `90f88339679602a9d4e8f34cb2a087ce6a2471e9`.
- The mandatory LFS staging verifier confirmed the canonical pointer, object hash and payload size. A separate depth-one clone retrieved the LFS object; the sidecar SHA, ZIP integrity and all 21 embedded file hashes passed. The bundle contains the runner/generator, deterministic EPUB/font fixtures, sanitized logs, heap snapshots, screenshot and report. It excludes the disposable 2,050 MiB SD image and firmware files already archived elsewhere.
- A broader 814-codepoint exploratory font trial only covered 645 glyphs in the selected face and emitted 401 missing-glyph reports; it is recorded as a diagnostic, not a fallback pass. Long-duration leak/fragmentation, embedded EPUB fonts, and physical memory remain open.

See [`S3_PRO_QEMU_NATIVE_FONT_CACHE_STRESS_2026-12-03.md`](validation/S3_PRO_QEMU_NATIVE_FONT_CACHE_STRESS_2026-12-03.md) for measurements and future test scope.

## Pro native CFF 33-entry session — 2026-12-03 (archived and recovered)

- Documentation checkout `357a4dc065d8e0d01238bd9ebe5d9d1f7f47612c`; firmware remains the preserved Pro CFF candidate from `2756113f2ebd9e8c05cf33e817655f1883fa338f`.
- One eink-qemu 0.9.2 Pro guest ran 16 cycles (33 Reader entries/teardowns, 34 page turns) across two EPUBs. Exit heap remained within 197,736–198,304 B with a fixed 147,444 B largest block. The older candidate still rejects the Text Settings temp and rebuilds one stale section-cache entry; no persistence claim is made.
- Evidence bundle: 417,627 bytes, SHA-256/LFS OID `07e6a9815b037a2ebc5b4c64bdd805dbe611f2020c23f6dff89451f50ff372fe`, at `folio-nooir/s3/validation/2026-12-03-pro-native-font-33-entry-long-session/evidence.zip`. Payload commit `bec3d6d059c0b295d02327d0f4e50fdad2b90d7e`; reconciled archive history includes concurrent Picco updates without rewriting history.
- The mandatory LFS staging verifier passed. A fresh depth-one clone retrieved the object, verified the outer SHA-256, passed ZIP integrity and checked all 52 embedded hashes. Recovery/index commit `aaafeba987ef99678d172ba0b664e43df23375bf`. The disposable SD image and firmware BIN/ELF already stored in prior checkpoint bundles were excluded.

## Pro native CFF 17-entry session, Classic QEMU probe and TTF selection diagnostic — 2026-12-03

- Source/documentation checkout `f6526398ded1a61504f444e6be38075dd563e331`; preserved Pro and Classic CFF firmware candidates originate from `2756113f2ebd9e8c05cf33e817655f1883fa338f`. Exact BIN/ELF pairs remain in their earlier checkpoint bundles; this archive payload does not duplicate them.
- The Pro CFF firmware guest passed 17 Reader entries/teardowns, 18 page turns, two persisted EPUB paths, a 16→18 pt UI reflow and crash checks. Teardown heap stabilized at 197,752–198,320 B free / 147,444 B largest; minimum internal free was 168,492 B. The cache used 22–53 of 64 slots and had zero evictions, so saturation remains untested.
- The Classic CFF candidate booted under the generic x4pro QEMU model and identified Classic, but the frame was uniform, panel refresh count was zero and no Classic input model was available. This is MCU/application boot compatibility only, not Classic display or Reader validation.
- A separate TTF selection diagnostic loaded DejaVuSans and rendered from Reader. The older `2756113f` candidate then failed temp settings semantic validation and left the primary unchanged. This remains historical evidence only; current-source persistence passed as recorded in the 2026-12-04 bundle below.
- Private archive payload: `folio-nooir/s3/validation/2026-12-03-pro-native-font-17-entry-classic-qemu-probe/evidence.zip`, 391,649 bytes, SHA-256/LFS OID `8994129239c3507d5b80a9def3bd9d513b0559d55b958065b98427d9e2dcb1ec`. Payload commit `a7eaa9556c6a23dc231f5d42554bb9098e996769`; recovery/index commit `96c50ddc8a4f74c89acdfaf8b777c63fc793555f`. The mandatory staged-pointer verifier passed. A fresh shallow clone retrieved the LFS object, verified the outer hash, passed ZIP integrity, and checked all 94 embedded hashes. The bundle excludes disposable SD images and BIN/ELF files already stored in prior checkpoints.

## Pro native CFF Reader multi-book long-session — 2026-12-03

- Runner commit `c3bb4b9b61f1f669c28f635d3b065aa63a494f4d`; runner SHA-256 `494324d9e92c420af199e761793fe2b5e8c7bc6c5805efbb297a27bc2e86341a`.
- One Pro firmware-QEMU process passed 7 Reader entries/exits, 8 page turns, font-size reflow, and three repeated switches between two distinct EPUB paths. Both book paths persisted in Recent Books. Internal heap and largest block plateaued after the first teardown; the bounded 64-slot CFF cache showed at most 53 occupied slots and zero eviction. Full measurements and limitations are in `docs/validation/S3_NATIVE_FONT_LONG_SESSION_2026-12-03.md`.
- Payload `folio-nooir/s3/validation/2026-12-03-pro-native-font-multibook/evidence.zip`: 275,914 bytes, SHA-256 `5c501d768c7da87f045410bd774e9773b0f3249ea700a8c85c44b191e3cf9b6b`. Archive payload commit `073b2f294cd9f0f97221c46af6e8479847abfe49`, LFS retrieval record/index commit `994de4754530a29b9c00edeebc81b374d6f0bd40`. A fresh shallow clone fetched the LFS object, verified `evidence.sha256`, passed `unzip -t`, and checked all 54 embedded hashes. The previous one-book bundle below remains unchanged.

## Classic SDL2 static OTF/CFF — 2026-12-03

- Source commit `55a80a3b3e4e22e7d5f2382441fcd8cef0ff0ef6`; Actions run `47157678226` passed both jobs. CTest passed 732/732; Classic host simulator passed five-format lifecycle and Reader settings/restart validation. The isolated CFF simulator loaded OpenDyslexic static OTF/CFF twice, changed rendered body-text pixels relative to built-in fonts, changed pixels on page turn, and exited/reopened Reader twice.
- Validation level: Classic SDL2 host simulation. It does not claim firmware QEMU or physical validation. Details and exact screenshot/font/simulator hashes: [`S3_CLASSIC_SDL2_CFF_2026-12-03.md`](validation/S3_CLASSIC_SDL2_CFF_2026-12-03.md).
- Private archive payload `folio-nooir/s3/validation/2026-12-03-classic-sdl2-cff/evidence.zip`: 535,802 bytes, SHA-256/LFS OID `504978214a266f598615e6ce200a5e472c8163b1762a8ec65d51a5e65478ff56`. Payload commit `a6fd439aec8e5ac5c79386898c56abbba3ffce70`; recovery/index commit `84af31acf42edb60543b32351b8210781b980ace`. The mandatory staged LFS pointer verifier passed. A fresh shallow clone retrieved the object, verified the outer SHA-256, passed `unzip -t`, and checked all 52 embedded hashes.

## Pro native CFF Reader long-session baseline — 2026-12-03

- Runner source branch commit `f274fa1cdd0f2351388087627336eef2a419ae93`; runner SHA-256 `70458316cfa246c8f97d0e46b22ae73c0a75bade9a888204caf835a759f911e9`.
- Firmware is the separately preserved `2756113f` Pro CFF candidate: BIN SHA-256 `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08`, ELF SHA-256 `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445`. SDK pins remain `958720659ea289ae325e83db20049d0ea844800d` and `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Single long-lived firmware-QEMU process: four Reader entries and teardowns, five page turns, 16→18 pt UI font change and page reflow. Internal free/largest heap returned to 198,324/147,444 B for all four teardowns; session minimum free internal heap 168,900 B. PSRAM free recovered to 7,670,028 B after Reader exit; minimum was 7,189,724 B. Five 64-slot/65,536 B CFF cache teardown reports had 25–53 occupied slots and zero evictions.
- No monotonic leak was observed in this one-book workload. It does not test distinct-book switching, cache saturation, physical PSRAM, Classic, sleep/USB or peripheral coexistence. Details: `docs/validation/S3_NATIVE_FONT_LONG_SESSION_2026-12-03.md`.
- Private archive payload `folio-nooir/s3/validation/2026-12-03-pro-native-font-long-session/evidence.zip`: 106,232 bytes, SHA-256/LFS OID `5feffcfaf8e92800469b58669c8847d25837f4e813e3c93def635fe81e0870a1`. Mandatory LFS staged-pointer verification passed. Fresh clone at archive commit `6128450fef1c2b46765d1b810c12734e456d8733` retrieved the object, verified the outer SHA-256, passed `unzip -t`, and checked all 27 embedded file hashes.

## Archive organization

Repository: [toshio2011/nooir-artifact-archive](https://github.com/toshio2011/nooir-artifact-archive) (private; verified accessible 2026-12-03). The root `README.md`, `ARCHIVE_POLICY.md` and `ARTIFACT_INDEX.md` define the shared layout and contribution rules. Workstream roots are `folio-nooir/{c3,s3,cross-device}`, `mihonnooir/{android,windows,backend}` and `nooir-web-emulator`. Add dated immutable checkpoint directories under the owning workstream and update the central index. Preserve previous commits; do not force-push or replace an earlier candidate. Use Git LFS for large bundles and avoid storing byte-identical images twice.

## Durable S3 checkpoint: source 2756113f

- Source repository: `toshio2011/folio-nooir`.
- S3 branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Exact firmware source baseline: `2756113f2ebd9e8c05cf33e817655f1883fa338f`.
- S3-only CFF profile change: `e0f24c22fdf4ce9199f43bb400f16065dac80909`.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Toolchain: Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, esptool 5.1.2, Xtensa 14.2.0+20251107. TLS verification used the system CA store.
- Archive GitHub index commit: `dc6364a2a6c18f4ec4c8b7bc3802880b83ed12dc` (payload first added in `8472c1ee08e618e23cc446198cb64f89a9737321`; checksum correction in `500ffa9e8489aa749d289d8f15bd7356969c151d`).
- LFS object: `sha256:329b7c9f9bdc3be66b9ec7538f907d810c3c9cbe40bc158831e42be759b93e55`.
- Payload: `folio-nooir/s3/checkpoints/2026-12-03-2756113f/bundle.zip`, 183,887,976 bytes; outer SHA-256 `329b7c9f9bdc3be66b9ec7538f907d810c3c9cbe40bc158831e42be759b93e55`.

The ZIP includes exact-checkpoint Pro and Classic BIN/ELF pairs, the separate Pro CFF probe and integrated Pro/Classic CFF candidates, per-image manifests and checksums, sanitized compiler/dependency/regression logs, QEMU reports/logs/screenshots, heap snapshots, memory/linker analysis and source provenance. The byte-identical Pro CFF probe and integrated-profile BIN/ELF are stored once. Embedded verification lists are also preserved in this source repository as [`S3_checkpoint_2756113_SHA256SUMS.txt`](../artifacts/S3_checkpoint_2756113_SHA256SUMS.txt) and [`S3_CFF_integrated_SHA256SUMS.txt`](../artifacts/S3_CFF_integrated_SHA256SUMS.txt).

### Firmware inventory

| Candidate | Device | BIN SHA-256 | ELF SHA-256 | App flash | Runtime evidence |
|---|---|---|---|---:|---|
| Exact checkpoint | X4 Pro | `9f61f58e5f5e3db6ce02d259ff4f80758a4ae8d2446497bf58b87b7556709475` | `eaf1f32d7063e4852d4682b74f75b0d721635ed031ceffc7567b613f4499e966` | 93.7% | Compiled; image not represented as physically validated |
| Exact checkpoint | X4 Classic | `5227ce398cc50fac1284e3b0bcce4efbf039fe27b13a40a8f8264b98a5261ec4` | `20b55b855407c624c38523f5ffcad64e8eb414c95379fa3528bc265b2fa3cc6a` | 93.6% | Compiled; image not represented as physically validated |
| CFF probe / integrated Pro profile (one identical payload) | X4 Pro | `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08` | `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445` | 94.7% | Static OTF passed Pro firmware QEMU render, page-turn, exit/reopen; emulator-only |
| Integrated S3 CFF profile | X4 Classic | `875091e16ec795afc813a410b8f45d02c1eaff1d8340c21e428ff742d78ebddd` | `aac7a3de2c8d9b99b99989dd2b94db8832eebe6c06d6720080ebbd1583e88eab` | 94.6% | Firmware compiled; static OTF/CFF selection and rendering host-tested in isolated SDL2 profile; firmware QEMU and physical validation open |

The CFF Classic app has 355,485 bytes remaining in its app slot. CFF adds 64,352 bytes on Classic and 64,520 bytes on Pro relative to the corresponding no-CFF image. Static RAM, DIRAM and dedicated IRAM linker figures are unchanged. The 100% dedicated-IRAM line means 15,356 bytes `.text` plus 1,028 vector bytes fill the dedicated 16 KiB region; another 84,787 bytes `.text` is charged to the 341,760-byte DIRAM region. See [`S3_MEMORY_ATTRIBUTION_2026-12-03.md`](validation/S3_MEMORY_ATTRIBUTION_2026-12-03.md) for symbol attribution and QEMU heap/cache/timing observations.

The package sidecars retain `NOOIR_DISABLE_FIRMWARE_FLASHING=1`, `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1`, `flash_performed=false` and `is_for_flashing=false`. No physical device was flashed, and no firmware release was published.

## Recovery from a fresh Cloud workspace

1. Clone the private archive with the user's existing GitHub authorization. Do not request or copy tokens into the workspace.
2. Install/configure Git LFS, checkout the desired immutable archive commit, and run `git lfs pull`.
3. From `folio-nooir/s3/checkpoints/2026-12-03-2756113f`, run `sha256sum -c bundle.sha256`; the expected ZIP size and hash are listed above.
4. Extract into a disposable directory, then verify the embedded checkpoint and CFF manifests with `sha256sum -c` from each manifest's documented root. Compare each BIN/ELF sidecar's source, SDK and target fields to this inventory.
5. Keep recovered build artifacts under the new workspace's ignored `.cloud/` directory. Never upload or flash them as part of recovery.

This recovery was performed on 2026-12-03 from a fresh repository checkout: Git LFS delivered the 183,887,976-byte object; outer SHA-256 matched, `unzip -t` passed, and all 61 exact-checkpoint entries plus all 16 CFF entries matched their embedded SHA-256 manifests. The archive index records the private object path and verification outcome. A metadata-only clone is not considered a successful recovery test.

## Durable Actions validation evidence — 2026-12-03

- Source branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`; source commit `9913b482a0511824982c3930e3839a54321b073f`.
- GitHub Actions run: `47029144961`, all jobs passed. CTest built 200 targets and passed 725/725 checks. Classic SDL2 compiled `simulator_nooir167_x4classic`, ran scripted button/menu smoke, and saved two screenshots.
- Private archive index commit: `a0b73acc4289482c3d02e2b6c2052bf99e143d1a` (runner and SDK provenance recorded there). Payload: `folio-nooir/s3/validation/2026-12-03-actions-47029144961/evidence.zip`, 131,929 bytes, SHA-256/LFS OID `33920c4b6b91f2e2afcf651cb491ba2f0715098a1c83c2173649ecb7369a2e3c`.
- A fresh clone at the archive commit ran `git lfs install --local` and `git lfs pull`; both this payload and the checkpoint bundle passed sidecar SHA-256, `unzip -t`, and all embedded checksums (10 validation files, 61 checkpoint files, 16 CFF files).
- The evidence ZIP contains sanitized logs, CTest cost data, screenshots and embedded checksums. The menu screenshot is a Classic host simulator smoke; this does not claim book reading, format parity, firmware emulation, persistence/restart, visual-diff or physical validation.

## Settings-fix firmware and five-format SDL2 milestone — 2026-12-03

- Firmware source: S3 commit `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`, integrating C3 shared fix `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5`. At preservation time the source/docs branch had advanced to `09476c76d7ba6ed4074d6e922a48fcbee05ed540`; firmware outputs remain tied to the earlier source commit in their manifests.
- Private archive index and payload commit: `9f5b06c` (`docs: record fresh S3 artifact recovery`).
- Firmware bundle: `folio-nooir/s3/checkpoints/2026-12-03-settings-fix-30fd/bundle.zip`, 96,531,817 bytes, SHA-256/LFS OID `51ee1669f90712fd11d6cee498f75e5e9e530eebe25abf0abd4b6869a85e5e1f`. It contains the matching Pro and Classic BIN/ELF pairs, exporter manifests, sanitized build logs, both linker maps, source/toolchain/SDK provenance, static memory report and checksums.
- Validation bundle: `folio-nooir/s3/validation/2026-12-03-actions-47035220774/evidence.zip`, 424,513 bytes, SHA-256/LFS OID `9c905010f9e7127173fc1fedb41fa871c4a36d6c01bc55ebb156ca5351a115ec`. Actions `47035220774` passed CTest 732/732 and Classic SDL2 five-format reader life cycles (EPUB/TXT/XTC/XTCH/CBZ), page turns, exit and reopen.
- A separate clone at archive commit `b0523c7b9cb85361c5bf174ffd2adb27890239c9` ran `git lfs install --local`, targeted `git lfs pull`, outer checksum checks, `unzip -t`, and every embedded checksum: 13 firmware bundle files and 34 validation files passed.
- Archive LFS correction: the initial new-payload commit `1a4ac77` was made before local Git LFS filters were installed; the ZIPs consequently entered that commit as ordinary Git blobs. Follow-up `b0523c7` converted the current-tree files to LFS pointers and successfully uploaded the two LFS objects. The archive policy prohibits history rewriting, so the original blobs remain in immutable history. Future archive clones must run `git lfs install` before adding LFS-tracked payloads.
- **Historical status, superseded by the Pro settings QEMU durability section below:** guest migration/restart was unverified while QEMU state creation returned `EROFS`. The Classic SDL2 result remains host simulation only; no Classic firmware guest or physical test is claimed.

## Future milestone retention

For every meaningful firmware milestone, create a dated directory with paired BIN/ELF, SHA-256 list, sanitized source/toolchain/SDK provenance, build and regression evidence, memory report and maps, emulator/simulator evidence, known limitations and firmware-write safeguard state. Validate the bundle before upload; review privacy and ensure no credentials, signing keys, personal paths or private user data. Use Git LFS and add only one copy of byte-identical artifacts. Update the central archive index and this source branch's artifact record with archive commit, LFS object SHA-256/OID, object path and recovery test. Monitor Git LFS storage/bandwidth; never prune historical checkpoints without the repository owner's explicit decision.

### LFS pointer pre-commit gate

The source repository now provides `scripts/verify_git_lfs_staging.py`. For each future archive update, first run `git lfs install --local` in the archive checkout, stage files, then run `python3 /path/to/folio-nooir/scripts/verify_git_lfs_staging.py --repo /path/to/archive-checkout` before committing. The gate examines the staged index blobs for archive artifacts, requires the `filter=lfs` attribute, validates canonical pointer syntax and checks that pointer SHA-256 and byte size match the local payload. Stop the commit if any check fails. After push, use a fresh checkout and `git lfs pull` to verify LFS materialization, outer checksums and all embedded manifests. Existing archive history is immutable; the verifier prevents new ordinary-Git payloads without rewriting old commits.

## Pro settings QEMU durability — 2026-12-03

The XDG read-only state blocker is resolved. The reusable runner sets all three XDG directories to `.cloud/qemu`; `eink-qemu sd new/ls/put/get/mkdir/rm` and in-place guest writes work. `scripts/run_s3_pro_qemu_settings_persistence.py` passed migration and primary promotion, backup-only restoration and cold restart on firmware from `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`. BIN/ELF hashes and settings-file hashes are recorded in `PORT_HANDOFF.md` and the investigation document. The sanitized evidence payload `folio-nooir/s3/validation/2026-12-03-pro-qemu-settings-persistence/evidence.zip` is 69,038 bytes; SHA-256/LFS OID `b239feb8bf4c8d4fb89c103a2c3357e6157f913d9a469bb7970b1cee954a75e6`. It is stored at private archive commit `9810903b50c56aaf4ce6c4506d2048137ed3afd5` (payload commit `a3c27c06a2d6a81053babe01bd4448de89fc3908`). The ZIP contains logs, JSON/HTML reports, screenshots, fixture and resulting settings files, plus SHA-256 manifests; it excludes the 2 GiB disposable card images. The staged-pointer verifier passed all nine LFS-tracked payloads. A fresh checkout at the payload commit retrieved the payload and verified outer checksum, ZIP integrity and all 42 inner file checksums. QEMU is guest firmware emulation, not physical SD validation.

## Pro five-format Reader QEMU lifecycle — 2026-12-03

- Source/docs commit: `b3abc55c796ed64bd7efa778b4e445eb3aa4b869`; Pro firmware source: `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`. The Pro BIN SHA-256 is `19372ec04c272b4ccfebcb3c8326c454147bb57a48d247e5772ae9586d7cb5ea`; matching ELF SHA-256 is `93ff1ef883431aaef05189528c40637596277f32faea40ae7517a71cf1d60c32`.
- `scripts/run_s3_pro_qemu_reader_formats.py` passed EPUB/TXT/XTC/XTCH/CBZ page 1 render, page turn, Reader exit, guest cold restart on the same disposable FAT32 SD image, RecentBooks reopen and page 2 restoration. Full-screen pixels match for EPUB/TXT/XTC/XTCH. CBZ compares the stable body crop, excluding its prefetch banner/footer; the source logs still record `from=1 to=2` for the turn and `from=0 to=2` on restored render.
- Private archive commit: `318e1e85e88b50b33b4ac1d7dd0b7e5b59f51b2b`. Bundle: `folio-nooir/s3/validation/2026-12-03-pro-qemu-reader-formats-b3abc55/evidence.zip`, 451,236 bytes, SHA-256/LFS OID `1246b86ca1d06c7877a1c500d3929735eae89c441e8095c1d23bb980fa2f37ad`. It contains sanitized reports/logs, QEMU scripts, screenshots and embedded checksums; 2,050 MiB disposable card images are excluded.
- The mandatory staged-pointer verifier passed before commit. A fresh clone at `318e1e85e88b50b33b4ac1d7dd0b7e5b59f51b2b` ran targeted `git lfs pull`, outer checksum verification, `unzip -t`, and all 119 embedded SHA-256 checks. This independent recovery passed. This is firmware guest emulation, not physical validation. Reader UI setting changes remain open.


## Pro settings fault recovery — 2026-12-03

- Firmware source `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`; matching Pro BIN SHA-256 `19372ec04c272b4ccfebcb3c8326c454147bb57a48d247e5772ae9586d7cb5ea`, ELF SHA-256 `93ff1ef883431aaef05189528c40637596277f32faea40ae7517a71cf1d60c32`.
- `scripts/run_s3_pro_qemu_settings_faults.py` passed guest rejection of a truncated settings temp while preserving the primary and fallback from malformed primary to valid backup. `scripts/run_s3_pro_qemu_settings_persistence.py` passed migration/temp verification/promotion, backup-only restore and cold restart.
- Private archive payload `folio-nooir/s3/validation/2026-12-03-pro-qemu-settings-fault-recovery/evidence.zip`, 148,281 bytes, SHA-256/LFS OID `4c3dae945d08b763971c26bfb3eb91f09fd79f624d7bcc9b9700c0f93ce2840c`, payload commit `1fc1db4` (latest archive index/recovery record `92da273`). Fresh-clone retrieval, outer checksum, `unzip -t` and all 117 inner checksums passed. Card images were excluded.
- Guest reboot recovery is tested from malformed/interrupted filesystem states; this does not inject power loss at every active-write boundary. Reader UI font-size changes remain open.


## Actions 47059049283 host regression — 2026-12-03

- Source branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, commit `8b4d218603f4a09bdf76560d3a2af0b7f3aace0c`; run `47059049283` succeeded. CTest passed 732/732. Classic SDL2 build/button smoke and EPUB/TXT/XTC/XTCH/CBZ page turn plus Reader exit/reopen passed. The workflow's disposable XDG setup passed in both jobs.
- Private archive commit `566dfc089bbbe25c99719d462f83b69db4d85e93`; payload `folio-nooir/s3/validation/2026-12-03-actions-47059049283/evidence.zip`, 429,458 bytes, SHA-256/LFS OID `22c323aa3707f5a931349c3301a77e5be2d06d2d6aa8b99e60466e9fac527354`.
- The mandatory LFS pointer gate passed. A fresh clone retrieved the object, verified the outer checksum, passed `unzip -t` and all 33 embedded SHA-256 entries. This is host simulation evidence, not firmware-QEMU or physical validation.

## Pro Reader settings UI and cold-restart QEMU — 2026-12-03

- Firmware source `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`; docs/workflow checkout `ee628d4a81d916453cbe3c8b65c5d2244b8ea0f4`. Matching Pro BIN `19372ec04c272b4ccfebcb3c8326c454147bb57a48d247e5772ae9586d7cb5ea`; ELF `93ff1ef883431aaef05189528c40637596277f32faea40ae7517a71cf1d60c32`.
- Build inputs match the preserved 30fd pair: Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, Pillow 13.0.0, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, esptool 5.1.2, Xtensa 14.2.0+20251107; SDK gitlinks `958720659ea289ae325e83db20049d0ea844800d` and `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Private archive path: `folio-nooir/s3/validation/2026-12-03-pro-qemu-reader-settings-ui/evidence.zip`, 277,079 bytes, SHA-256/LFS OID `b99157def51b3b6be958043c481e8766e4e4ff430dfbfaf0d6c03bbc05f67a4a`. Index and payload commit: `af128b8b927fa81a35d0e08bffe0ea04e8df1c5c`.
- The staged LFS pointer verifier passed before commit. The evidence payload/index commit is `af128b8b927fa81a35d0e08bffe0ea04e8df1c5c`; follow-up README pin metadata is commit `111093a`, and the archive was concurrently updated with the Picco CBZ milestone. These changes were reconciled by a normal merge, without rewriting history; the final archive head is `3e5439ccfc632abc33d84a1c318cb3f4c4788945`. A clean clone at that final head pulled the object, verified `evidence.sha256`, passed ZIP integrity and all 39 embedded SHA-256 entries. The archive excludes disposable 2 GiB virtual SD images, sanitizes workspace/temp paths, and includes the runner, settings JSON, sanitized guest logs/steps, screenshots and evidence JSON.
- The central index's stale “LFS/fresh-clone verification pending” status was corrected after verifying the clean clone at `3e5439ccfc632abc33d84a1c318cb3f4c4788945`. The fresh-clone recovery record is commit `4ca52e32200b0948670a885249a170c90eca7651`; it records the 277,079-byte payload, exact outer SHA-256/LFS OID and all 39 embedded hashes. The mandatory staged-LFS verifier ran before this metadata-only commit and found no staged artifact payloads. No archive history was rewritten.
- GT911 device contact frames opened the Reader menu; a 14→16 pt UI change reflowed EPUB. The post-reflow page and font preference were restored after cold guest restart. This is Pro firmware-QEMU validation only; physical touch/font behavior remains open. No firmware write occurred.

## Classic Reader settings UI and simulator restart — 2026-12-03

- Source branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, commit `42ed80172d5d736803dea9d18a1f416665b57bcd`; exact Actions run `47070072678` passed both jobs. CTest passed 732/732. Classic SDL2 build/button smoke and five-format Reader lifecycle passed.
- `scripts/run_classic_sdl2_reader_settings.py` drove button navigation into Reader Options, changed default 14 pt to 16 pt, checked reflow via differing Reader BMPs, confirmed `fontSize: 2`, exited, and relaunched the simulator on the same folder-backed SD. Saved and restored EPUB position was spine 1/page 0; selected-size screenshot SHA-256 matched across restart.
- Private archive commit: `1ddd16c28bb98fc9a32c928be0c79dd2f80668a0`. Payload `folio-nooir/s3/validation/2026-12-03-actions-47070072678/evidence.zip`, 397,856 bytes, SHA-256/LFS OID `e456d5bbd81f1b9cf1dd36a17c502e758425d73fc7f1fd7d918e697fdcfaf4e6`.
- The staged LFS pointer verifier passed. During publication a concurrent Picco archive update appeared; S3 and Picco commits were reconciled by a normal merge and pushed without force. An independent fresh clone at the final commit retrieved the ZIP; outer checksum, ZIP integrity and every embedded SHA-256 entry passed.
- Evidence level is Classic host simulation. It does not exercise an S3 firmware image or establish physical button, storage or panel behavior. Firmware-write safeguards remained enabled; no device writes occurred.

## Repeated Pro Reader firmware-QEMU baseline — 2026-12-03

- The preserved Pro firmware BIN/ELF from source `30fd6f7b34f2aa8b58824ede5247d751c3b668dc` passed the existing Reader settings/reflow/cold-restart runner three times on separate disposable FAT32 guest cards. All three sessions restored page and font preference with matching screenshot hashes.
- Cold EPUB first-page totals: 5,150–5,172 ms; cached turn: 2,112–2,113 ms; size reflow: 2,106–2,107 ms. Reader minimum internal free heap: 166,512–166,532 B; stable largest block 139,252 B; temporary page-build largest block 131,060 B; exit recovered to 198,476 B after activity destruction.
- QEMU's PSRAM counters show one 2,204-byte pixel-cache allocation; 7,680,460 B free and 7,602,164 B largest block before that allocation. This is not native font cache allocation or physical PSRAM validation. Independent cold processes do not test in-process lifecycle leaks or BLE/USB/SDMMC coexistence.
- Private LFS archive commit `b78398f810e1bec3da71fa78919fb876e34cabc5`; payload `folio-nooir/s3/validation/2026-12-03-pro-qemu-repeated-reader/evidence.zip` (1,004,233 bytes, SHA-256/LFS OID `dd5a980b0c3c2d9d7fddb78bf7187b23317aab6fba039b3cdde19df1a02f42c1`). The staging pointer verifier passed, and a clean clone passed outer SHA-256, ZIP integrity and all embedded hashes.

## FreeInkFont host static OTF/CFF baseline — 2026-12-03

- The pinned S3 SDK host runner `freeink-sdk-s3/libs/font/FreeInkFont/test/host/run.sh` passed under ASan/UBSan using existing OpenDyslexic OTF assets from this repository: 42/42 render/options checks, 7/7 minimal profile, 7/7 explicit-off profile and four CFF face inspections/renders. CFF inputs passed in-memory and stream modes at 16 px with None/Auto/Light/Native hinting; bounded stack-frame compile checks also passed. TTF/default render output parity was unchanged (`7656bad41d252034`).
- This is SDK-level host evidence, not Nooir Reader integration, Classic SDL2 CFF rendering, firmware emulation or physical validation. It does not validate malformed-font fallback, embedded EPUB fonts, UI fallback, PSRAM cache lifecycle or dark/text-darkness rendering.
- Private archive commit `ae04ee40bece73d4d4b01ed80c17f659b76b656b`; payload `folio-nooir/s3/validation/2026-12-03-freeink-font-cff-host/evidence.zip`, 3,527 bytes, SHA-256/LFS OID `877335b5f6920d3d7061e3e34b416e3cfd155aec058dd46c54fda46d2dc6308c`. The staged pointer gate passed. A separate clean clone retrieved it and verified the outer hash, ZIP integrity and all three embedded hashes.

## Current-source builds and native TTF/CFF persistence — 2026-12-04

- Firmware source `3faf4da184ea234276bcb5a8136676b8e16daa16`; exact Pro and Classic BIN/ELF hashes, pinned SDK/toolchain, linker maps and build reports are recorded in [`S3_CURRENT_SOURCE_FONT_PERSISTENCE_2026-12-04.md`](validation/S3_CURRENT_SOURCE_FONT_PERSISTENCE_2026-12-04.md).
- Both `nooir167_x4pro_ble_exp` and `nooir167_x4classic_ble_exp` compiled with Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2 and esptool 5.1.2. PlatformIO dependency resolution and GitHub downloads used certificate verification and the system CA bundle. The alias-only package-name mismatch did not reproduce the real pinned bootstrap path.
- Pro guest runs passed settings migration, temporary-file verification and primary promotion, backup recovery, cold restart, interrupted-temp rejection, malformed-primary recovery, UI 14→16 pt reflow and preference/position restore. A family-switch run rendered OpenDyslexic static OTF/CFF → DejaVuSans TTF → OpenDyslexic CFF; verified atomic settings promotion, selected family/size after cold restart, spine/page 1/1 restoration and page-body pixel hash equality. Font changes invalidated and rebuilt stale section-cache entries successfully.
- The current-source binary/map/log and QEMU evidence bundle is at `folio-nooir/s3/checkpoints/2026-12-04-current-source-3faf/bundle.zip`; 102,557,893 bytes, SHA-256/LFS OID `86616f0522f40bf3ce57daf13540624a3e5470ef3de6e900360bc72540755c67`. Payload commit `cd452328f1de4b7d54fc4e7513ee90b753ac1a4`; reconciled/pushed archive head `1c2d6dbaccaafc7c60435cfea88e6f396494c8c4` includes concurrent C3 recovery changes. A fresh depth-one clone retrieved the object, verified the sidecar, ZIP integrity and all 280 embedded hashes. The same checkout recovered the older 417,627-byte 33-entry bundle and verified its sidecar, ZIP and all 52 embedded hashes. No force-push was used.
- Validation is X4 Pro firmware QEMU plus firmware compilation, not physical panel, touch, storage or PSRAM qualification. External SD fonts only were tested. Embedded EPUB fonts, UI fallback and lifecycle around sleep/USB remain open.
## Pro fresh-state native-font QEMU regression — 2026-12-04

- Runner/report source commit `77827f73a895701dfddf7eb08d6229541c696859`; firmware source and exact Pro pair remain `91aa1dab7c387cf0b006d1b9fe3d9f7d15a8eea8` with BIN SHA-256 `f55089b9cf6c6928b907973e62b169c5330eb4cc3e09026dc4ee7c8bb7927367` and ELF SHA-256 `35dff96edb3a01929a2be95dfac0c4faf9665459d6d3d9620ef9fb15275743ab`.
- Private LFS payload `folio-nooir/s3/validation/2026-12-04-pro-native-font-fresh-xdg/evidence.zip`: 93,022 bytes; SHA-256/LFS OID `25ee6d5761a6f5b339c1111464247c8fc956985d558ffbf136ea909dbf748ff1`. The mandatory staged-pointer verifier passed. Payload commit `737dc69d9aaa520b80905dc381f88e52bfcad125` and fresh-recovery record commit `b5ec6f8` preserve the result.
- A fresh depth-one clone retrieved the LFS object, verified the sidecar, passed ZIP integrity, and matched all 12 embedded hashes. The bundle omits host-local paths and the 2-GiB disposable SD image. It references the existing exact-checkpoint BIN/ELF bundle rather than storing duplicate binaries.
- Isolated X4 Pro firmware-QEMU test selected CFF 16 pt, switched to TTF and back, verified atomic settings promotion, stale section-cache invalidation/rebuild, persisted family/size and identical page-body output at the restored reading position. Physical panel/storage/PSRAM claims remain deferred.
## S3 owned streamed-font source adapter — 2026-12-04

- Source commit `1fbdf4dbfe81a16262f2b1fe439c680da43b1063`; exact Pro/Classic BIN/ELF pairs, path-sanitized linker maps, clean build logs, source, and fresh-state Pro QEMU evidence are stored at `folio-nooir/s3/checkpoints/2026-12-04-streamed-font-source-1fbdf4db/bundle.zip`.
- Bundle size 96,069,141 bytes; SHA-256/LFS OID `9107469a4b326f1947ba38cf592e305cdf11272aee6b4a7c9a5fe91f3a2cd0fa`. The mandatory pointer verifier passed before payload commit `1c9a04f9d45200f407d8914abd7618cbdb0a7d49`.
- A new depth-one clone pulled the LFS object, verified `bundle.sha256`, passed `unzip -t`, and matched all 25 embedded hashes. Recovery record/index update commit `4f9c020` confirms retrieval beyond this workspace. The bundle contains no disposable virtual SD image or workspace-local paths.
- The firmware profiles compiled with firmware-write safeguards enabled. Pro QEMU validates the existing SD-font source adapter only; no publisher EPUB source provider or physical behavior is claimed. See [`S3_STREAMED_FONT_SOURCE_ADAPTER_2026-12-04.md`](validation/S3_STREAMED_FONT_SOURCE_ADAPTER_2026-12-04.md).
