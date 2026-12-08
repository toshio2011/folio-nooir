# S3 continuation — 2026-12-04

## Current implementation checkpoint — native SD style resolver (2026-12-08)

Source `a3fdceb12c83bd82c1822e1e203aca7d17835ee5` adds complete static style-face discovery, one-active-face streamed TTF/OTF switching, and native SD physical-size forwarding (shared `fontSizePt` 8–22). The existing single-source native family and `.cpfont` legacy selection are preserved; embedded Noto Serif, Arabic/Quran fallback, chooser, settings and persistence are unchanged. Focused host suites pass 9/9 native adapter and 14/14 registry/compatibility cases. Exact Actions `48024507099` passed Pro/Classic builds, host CTest 851/851 and Classic SDL2 static OTF/CFF. Pro firmware-QEMU with the real SD four-face Noto family passed at 8/14/22 pt and visually confirmed mixed styles; its separate LFS evidence bundle was freshly recovered. Pro app flash is 94.6%; runtime/QEMU largest block stayed at 139,252 B after cleanup (emulator only). Physical memory/panel/SD lifecycle acceptance remains open. Picco adoption coordination is in [PR #4](https://github.com/toshio2011/folio-nooir/pull/4#issuecomment-7511620008). Full status: [`docs/validation/S3_NATIVE_SD_STYLE_RESOLVER_2026-12-08.md`](docs/validation/S3_NATIVE_SD_STYLE_RESOLVER_2026-12-08.md).

## Latest review — Noto Serif downloadable-resource compatibility (2026-12-08)

The existing Master font decision remains authoritative: Lexend Deca default, Bitter alternative, other families as optional compatible resources. Review: [`docs/validation/S3_NOTO_SERIF_RESOURCE_COMPATIBILITY_2026-12-08.md`](docs/validation/S3_NOTO_SERIF_RESOURCE_COMPATIBILITY_2026-12-08.md). The four existing OFL Noto Serif static TTFs now route through the bounded SD style resolver and shared physical point sizes; exact-source firmware, Classic SDL2 and Pro QEMU at 8/14/22 pt passed. The 1,085,376-byte CrossPoint CPFONT v4 candidate remains a separate bitmap format with only discrete sizes and cannot be fed to FreeType. The downloadable Noto pack is not accepted as a replacement; keep embedded Noto Serif and Arabic/Quran fallback. Malformed/missing-face, expanded script/fallback, SD/USB lifecycle and Picco acceptance remain. Coordinate reuse with Picco; do not create a settings/catalog/parser or CPFONT bridge. Publisher CSS activation remains gated on PR #30.

## Latest handoff — shared per-book native font activation (2026-12-08)

Source `d3470ade0b6ecb9ab5d555ef97c92503458a7539` passed exact Actions `48010780154`: Pro and Classic firmware builds, host CTest 847/847, and Classic SDL2. Pro firmware-QEMU confirmed per-book Bitter 22 pt overrides global Lexend Deca 14 pt and is restored after cold restart. The S3 adapter now reloads its existing native face after the shared `ReaderPersonalizationStore` applies the per-book snapshot; there is no competing settings model. Latest app use is Pro 6,197,158 B (94.6%) and Classic 6,194,123 B (94.5%); Noto Serif and Arabic/Quran fallback remain. PR #28 merged to unified integration at `d47c2952`; PR #30 still gates CSS face activation. QEMU heap/performance is emulator-only; physical acceptance is pending. The exact artifact bundle was uploaded and recovered from a fresh clone at private archive commits `1cdce89`/`6154007`; bundle SHA-256 is `a17c53440211f2fd000da00562b013511ccf2c11d85ca5ab606df6833e6e0fb1`. Details: [`S3_SHARED_BUILTIN_FONTS_2026-12-08.md`](docs/validation/S3_SHARED_BUILTIN_FONTS_2026-12-08.md), [`S3_ARTIFACT_ARCHIVE.md`](docs/S3_ARTIFACT_ARCHIVE.md).

The older Pro Reader settings runner currently asserts the retired global-settings temporary-validation log after a UI 14→16 pt change. Current firmware logs show the shared per-book profile was committed; the dedicated per-book cold-restart QEMU passed. Update that runner to assert the shared profile contract before reusing it.

## Historical handoff — PR #32 shared settings and initial active native fonts (2026-12-08)

S3 source `49b9a3634f0fbb509b63021c29a1a4380505572b` adopts the merged `readerFontFamilyId`/`fontSizePt` contract from PR #32 / `dc7447b0e2771eadcf644aae731f75b06ec6d110` and routes Lexend Deca/Bitter through the existing FreeInk/FreeType manager. The shared chooser, `ReaderPersonalizationStore`, legacy migration and per-book model remain authoritative; no parallel settings model or CSS parser was added. Noto Serif and Arabic/Quran fallback remain linked.

Actions `48004361162` passed Pro/Classic firmware builds, CTest **847/847**, and Classic SDL2. Pro firmware-QEMU 0.9.2 rendered Lexend Deca at 8/14/22 pt and Bitter at 14 pt; matching text-page screenshots, heap/PSRAM snapshots and timings are preserved in private LFS at [`bc89478`](https://github.com/toshio2011/nooir-artifact-archive/tree/bc894780579c28fd051c50e856a581a0930fb4d0/folio-nooir/s3/checkpoints/2026-12-08-shared-font-contract-49b9a36). The staged LFS pointer gate passed; fresh retrieval verified ZIP integrity, outer SHA-256 and all 265 embedded hashes. Archive index commit: `c9c0fab`.

Current linked app usage is 6,197,142/6,553,600 B Pro (94.6%) and 6,194,103/6,553,600 B Classic (94.5%); 504,564 B of Lexend/Bitter data is now linked, leaving 356,458/359,497 B. Static RAM is 101,556/101,396 B. QEMU samples show internal-largest recovery to 146,772/146,776 B on exit and post-exit PSRAM free of 7,669,516 B. Full figures and limits: [`docs/validation/S3_SHARED_BUILTIN_FONTS_2026-12-08.md`](docs/validation/S3_SHARED_BUILTIN_FONTS_2026-12-08.md).

At that report checkpoint PRs #28 and #30 had not yet merged, so publisher CSS face activation stayed gated. PR #28 later merged at `d47c2952`; PR #30 remains open. Classic Reader firmware-QEMU and all physical acceptance are still open. No device was flashed, no partition was changed, and firmware-write safeguards remain enabled.

## Historical handoff — stable built-in font adapter (2026-12-08)

S3 implementation commit `0973c52bc9f86a14b5f1aa4df4c4562676aebebb` consumes C3's proposed stable IDs `lexend-deca`/`bitter` and 8–22 pt values through the existing FreeInk/FreeType manager, bounded glyph cache, and Arabic fallback. Legacy numeric settings are not repurposed; persistence and chooser remain C3-owned. Focused host coverage passes 7/7.

Exact Actions `47990128834` at source `e89424a4f7230028a6dd1a1b979835fe216e5d4a` passed Pro and Classic firmware compilation, CTest 841/841, and Classic SDL2. Current firmware artifacts and evidence were uploaded through the LFS pointer gate and freshly recovered at private archive commit [`c8e2274`](https://github.com/toshio2011/nooir-artifact-archive/tree/c8e22748f618d4179b2f3265cc56a37739407862/folio-nooir/s3/checkpoints/2026-12-08-stable-font-adapter-0973c52). BIN/ELF/MAP hashes, artifact expiry and memory reports are in its manifest. Evidence ZIP SHA-256 `0911e815fd48a8a738d0c9447b366267cf0c70e5f9c33e576f18d304925663a1`.

Flash use: Pro 5,688,014 B (86.8%); Classic 5,684,855 B (86.7%); static RAM unchanged at 101,484/101,324 B. The current map shows new font arrays remain linker-discarded and Noto Serif is still linked. No replacement savings or actual selected-font runtime heap/latency have been measured. Await the C3 shared chooser/settings wiring before further integration. Pro firmware QEMU and physical typography acceptance remain open. No flashing, OTA, partition changes or release. The previously verified recovery bundle remains at `/workspace/S3_unpublished_builtin_font_adapter.bundle`, SHA-256 `a7822acfee52bd02d5dcbfe112c7f824ba6aedce57ee46e3f93377d0680e0142`.

## Historical handoff — scalable Lexend Deca/Bitter source candidate (2026-12-08)

S3 source `0681e407caca62675dedd27318ab40a128fbe945` passed Actions `47982306291`: Pro/Classic builds, CTest 840/840 and Classic SDL2. Focused S3 native-font host coverage passed 6/6 for Lexend Deca/Bitter, 8–22 pt, Regular/Bold/Italic/Bold Italic. Private LFS checkpoint `c21bb35cbbb7f3517bb19619d82334ce6d39ffbe` freshly retrieved and verified exact BIN/ELF/MAP, logs, memory reports and simulator evidence. Current linked flash: Pro 5,687,698 B (86.8%); Classic 5,684,575 B (86.7%). The exact Pro linker map (`0034deae4878ecfebcbe72405d72253285b62c39a0f14eee59f76aa18896788e`) places both new font arrays (504,564 B total) in discarded input sections at address 0, so they add 0 B to the current linked app. Noto Serif remains linked (1,080,118 B/device in the earlier section attribution); no replacement savings are realized. Dynamic heap/latency after activation and post-removal flash remain unmeasured.

C3 contract request is on [PR #30](https://github.com/toshio2011/folio-nooir/pull/30#issuecomment-7505720241): stable family IDs/default and migration for persisted family 0/1, plus shared 8–22 pt `ReaderPersonalizationStore` representation/migration. Next after contract: wire the shared chooser, preserve Arabic/Quran fallback, remove only redundant Noto Serif bitmap resources, then measure matched Pro/Classic builds and runtime typography. No physical flashing, OTA, partition change or release.


## Latest handoff — shared settings PR #6 adopted and validated (2026-12-05)

S3 source `aecd8fb66503550cc8026b38dc94e9a9db9ad371` passed Actions `47513244324`: Pro and Classic app-only builds, CTest 834/834, and Classic SDL2 button/five-format/settings/reflow/restart/static OTF-CFF/native UI font coverage. Pro firmware-QEMU using the exact current BIN/ELF passed settings migration temp validation/atomic promotion, backup-only recovery and cold restart. Matching firmware pairs/maps and sanitized evidence are privately archived at `folio-nooir/s3/checkpoints/2026-12-05-reader-settings-pr6-aecd8fb/bundle.zip`; fresh LFS recovery and all 141 inner checksums passed. Full hashes, static memory and limits: [`docs/validation/S3_SETTINGS_PR6_ADOPTION_2026-12-05.md`](docs/validation/S3_SETTINGS_PR6_ADOPTION_2026-12-05.md).

Pro/Classic app flash use is 86.7%; partition layout unchanged. PR #6 shared settings source and production-backed tests are integrated without a competing S3 model. The shared chooser callback, CSS weight/style face selection and generic glyph fallback remain master-owned dependencies in PR #5. Classic firmware QEMU and all physical hardware acceptance remain open. TLS and firmware-write guards remained enabled. No device was flashed; no stable merge or release was made.

## Latest handoff — 2026-12-05 current-source native-font validation

S3 source `433440dcb361b14f43d4cbab79e7b7fef1e68751` passed Actions `47479830906` (Pro/Classic builds, 826/826 host CTest, Classic SDL2). The OpenDyslexic CFF Pro QEMU render was repeated on this chooser-forward-port source; its screenshot matches the accepted `4eae0d35` post-fix capture pixel-for-pixel and current render/cold restart both recorded zero out-of-range draws. Current-source Pro QEMU also covered a full 64-slot glyph-cache saturation/eviction case, a narrow external-font Arabic fallback page, and malformed embedded CFF rejection/fallback/stage cleanup across restart. The private evidence bundle was freshly LFS-recovered and verified at archive commit `ae69661` (recovery/index update `f06845a`). Details and boundaries are in [`docs/S3_1.6.8_PROGRESS.md`](docs/S3_1.6.8_PROGRESS.md), [`docs/validation/S3_PRO_NATIVE_FONT_QEMU_2026-12-05.md`](docs/validation/S3_PRO_NATIVE_FONT_QEMU_2026-12-05.md), and [`docs/integration/S3_ADAPTER_INVENTORY_1_6_8.md`](docs/integration/S3_ADAPTER_INVENTORY_1_6_8.md).

Current open items: broader script and lifecycle qualification; shared C3 chooser UI/runtime style selection; Classic firmware-level Reader font rendering; SD/USB/sleep coexistence and board hardware acceptance; and bounded-slice integration review with the master owner. Picco reports missing settings snapshot fields expected by the common Reader personalization store; S3 flagged C3/master contract alignment in [PR #4](https://github.com/toshio2011/folio-nooir/pull/4#issuecomment-7432737780). The local PlatformIO nested bootstrap still has a certificate-chain issue, so Actions remains the secure build route. No physical test, flash, partition change, stable merge or public release occurred.

## 2026-12-05 — unified integration and CFF correction checkpoint

Assigned development branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`. Source checkpoint `433440dcb361b14f43d4cbab79e7b7fef1e68751` is published and passed exact-source Actions `47479830906`: Pro/Classic builds, 826/826 host CTest tests, and the full Classic SDL2 job. It includes the C3 publisher-font chooser contract forward-port, host tests, QEMU runner adjustments and post-fix CFF evidence documentation. See the concise live report [`docs/S3_1.6.8_PROGRESS.md`](docs/S3_1.6.8_PROGRESS.md) and reusable device/SDK migration inventory [`docs/integration/S3_ADAPTER_INVENTORY_1_6_8.md`](docs/integration/S3_ADAPTER_INVENTORY_1_6_8.md).

The Pro OpenDyslexic CFF layout/draw identity defect is fixed in `4eae0d35`. Exact-source firmware-QEMU comparison of the same fixture improved from 1,336 out-of-range draw records to zero; the text page rendered with normal spacing and no visible clipping, and the per-book family preference survived cold restart. Build, ELF, map, logs, frames, manifests and checksums are preserved in private LFS at `folio-nooir/s3/validation/2026-12-05-pro-opendyslexic-cff-postfix-4eae0d35/evidence.zip`, outer SHA-256 `8f4f58f85dfe84acabad3008060313115466805dee3271ee91a8ae7be49c121f`. A fresh clone verified the outer hash, ZIP and all 55 embedded hashes. Actions `47474769165` passed both S3 firmware builds, applicable host CTest and Classic SDL2, but predates the current uncommitted chooser/runner changes; those require exact-source Actions after publication.

C3 owns the shared publisher-font catalog, per-book preferences and Reader chooser/UI; S3 adds renderer and hardware adapters without a separate settings model. C3 contract reference: `13ec6a5103ba819690e6c80f69c19031da567e13`. The unified integration branch phase-0 plan is `aee44b7f21f0adbfdf1556661d900958e0e80011`; migrate components incrementally after master-owner review. Actions resolved pinned PlatformIO dependencies with TLS verification enabled. The exact-source evidence bundle is in private LFS at archive commit `acba8e1`, path `folio-nooir/s3/validation/2026-12-05-actions-47479830906/evidence.zip`; fresh clone, ZIP and all 125 inner hashes passed, and the recovery record is at `16dc6b9`. The workspace has about 1.4 GB free. No physical device was written, no partition changed, and no stable merge or public release occurred.

---

## Current follow-up — 2026-12-05 publisher CFF rendering

The latest checked source parent is `69c12d0c47de2bff33660dbd9d1d297af0044033`. A fresh visual/raw-evidence diagnosis of the fbcba9c2 Pro CFF fixture is archived privately at `folio-nooir/s3/validation/2026-12-05-pro-publisher-cff-renderer-diagnosis/evidence.zip` (SHA-256 `a656e39550973445c8bef3a598b1bfe9ed742b6c0fe0bbdfdf3b05582c722e89`); fresh LFS recovery and all inner hashes passed. Source inspection finds a likely S3 integration mismatch: section layout/cache identity used the profile font ID, while page drawing used the active publisher font ID. A narrow S3 helper now aligns both initial and incremental layout with the selected face. Its current-source compile and Pro QEMU visual result remain pending; see `docs/validation/S3_PUBLISHER_CFF_SPACING_DIAGNOSIS_2026-12-05.md`.

Read-only C3 head `f24e51d139480205dbf4baf8cc59aba653de8d4b` has the stable 64-bit per-book family ID plus shared catalog/provider/discovery, but no chooser wired in the EPUB Reader menu. C3 and Picco have been contacted directly about the chooser callback/cache invalidation contract and reusing the S3 layout correction. Source test passes 5/5 and `git diff --check` passes. Local pinned PlatformIO compilation is not yet validated; it currently fails in its nested Python dependency setup, so exact-source Actions remains the compile gate. Do not claim Classic firmware font rendering, Pro post-fix rendering, lifecycle coexistence, or physical acceptance until those checks pass.

---

The latest S3 integrated-resource checkpoint is `fbcba9c2bb3ada2f7f7952bbb92b39337ef81d38`. Exact-source Actions `47354386390` passed Pro/Classic app-only builds, host CTest and Classic SDL2. C3 pack formats and adaptive cache architecture now supply 30 external UI languages plus nine CPHY v1 packs with built-in English fallback. Matched app-flash savings were 548,524 B Pro and 548,564 B Classic; partitions remain unchanged. Pro firmware QEMU rendered embedded TTF normally and checked CFF resource lookup, per-book isolation, cold restart, and stage cleanup. The OpenDyslexic CFF output is clipped and not visually accepted; see the CFF follow-up report below.

C3 current read-only head is `11fdb42dcb8ddabee9febeeec7370bbb60d0fe30`. Its shared catalog and per-book store do not yet include a publisher-family chooser; selection is verified from seeded records only. Keep chooser and style/weight preference common and C3-owned. Picco received staging-cleanup visibility at `9aa9ae2` on its existing branch. Firmware-write safeguards remain active; there was no flashing, partition change, stable merge or public release.

---

# Latest S3 source/evidence clarification — 2026-12-04

The resource and publisher-font source checkpoint remains `fbcba9c2bb3ada2f7f7952bbb92b39337ef81d38`; exact-source Actions `47354386390` passed CTest, Pro/Classic builds and Classic SDL2. A visual review of the preserved Pro QEMU screenshots found that embedded TTF layout is normal, while the OpenDyslexic static CFF fixture is severely over-spaced and clipped (1,336 out-of-range draw records per page run). CFF staging, per-book lookup, cold restart and cleanup passed, but this fixture is not visually accepted. A host-system Nimbus CFF probe rendered normally but is diagnostic only and not a licensed acceptance fixture. See `docs/validation/S3_PUBLISHER_CFF_VISUAL_FOLLOWUP_2026-12-04.md`.

Read-only C3 continuation head is `11fdb42dcb8ddabee9febeeec7370bbb60d0fe30`; it still has no shared publisher-family chooser. S3 uses the authoritative `ReaderPersonalizationStore` per-book family field, seeded in QEMU, and must not add a competing menu or preference model. UI-driven family selection and runtime weight/style choice remain pending the C3-owned shared action/chooser contract. The fresh visual evidence bundle is indexed at `folio-nooir/s3/validation/2026-12-04-pro-publisher-cff-visual-followup/evidence.zip`; checksum and fresh-clone recovery are recorded in `docs/S3_ARTIFACT_ARCHIVE.md`.

---

## CURRENT — 2026-12-04 — S3 current-source continuation after shared touch-policy acceptance

### Latest progress — Pro native-font family endurance

Exact Pro firmware source remains `bf3f8f6d38c9118e0240c57d8668693606cbda15` (BIN SHA-256 `0f4b1d170f0bfda6467e0468b9e4cccfe6f567948a590dfd77c7ebb0f08906ec`; ELF SHA-256 `9acd1c3cc3822a889b894c4003ab2a3946a0da11b1d7b9482b7be3e70348fea0`). Current test checkout is `8122491cb3fdb3da278659b6a903c2e57cc6fb1d`. A fresh CTest configure/build passed 752/752, including five injected `S3NativeFontSource` tests. Pro QEMU repeated TTF↔CFF in one long-lived guest, passed six temporary-file verification/atomic-promotion checks, seven stale section-cache invalidations and rebuilds, and cold-restart family, 16 pt and reading-position restoration. Cache peak was 55/64 with no eviction in this run; keep separate cache-saturation results as eviction evidence. Internal heap at reader exit: 198,152 B free, 139,252 B largest block, 168,088 B minimum. The runner did not report PSRAM. Full measurements and static flash/IRAM review: [`docs/validation/S3_NATIVE_FONT_FAMILY_ENDURANCE_2026-12-04.md`](docs/validation/S3_NATIVE_FONT_FAMILY_ENDURANCE_2026-12-04.md).

C3 retains ownership of publisher CSS parsing/catalog/per-book preferences and language/hyphenation package architecture. The bounded `@font-face` discovery and ZIP-backed staged provider were validated by the C3 owner in Actions `47306568342`; S3 consumes those shared sources and keeps only its streamed renderer/storage adapters. The exact S3 resource implementation remains bound by the separate Pro/Classic evidence and physical lifecycle gates. Partition layouts remain unchanged; no physical firmware writes were performed.

Exact firmware checkout `bf3f8f6d38c9118e0240c57d8668693606cbda15` passed Pro and Classic firmware builds, CTest 752/752, Pro five-format QEMU page-turn/cold-restart position restoration, and Pro external TTF/CFF family switching with settings promotion, cache invalidation/rebuild and cold-restart persistence. The current-source QEMU runner enhancement is committed at `12d6ddd69a189fad5f3504020d621a465218f5a1`; the latest S3 branch contains the current validation record and handoff. Full source provenance, hashes, memory attribution and validation boundaries are in [`docs/validation/S3_CURRENT_SOURCE_RESUME_2026-12-04.md`](docs/validation/S3_CURRENT_SOURCE_RESUME_2026-12-04.md). The 98,858,390-byte evidence bundle is at `folio-nooir/s3/checkpoints/2026-12-04-resume-bf3f8f6d/bundle.zip`, LFS OID/SHA-256 `ce6efc31a60417ddfc98a65a033476e003720169047389a18f9f976f0275f160`. A fresh clone retrieved it and verified outer hash, ZIP and all 315 inner hashes. Latest private archive index head: `10bc91dc439c8b0316d6fa26b72adebbae5e3a2c`; long-session payload commit `969ff97f9f22e3fcbafd508933892213b20615cd` was freshly retrieved and all 383 embedded hashes passed. Firmware app headroom remains limited: 339,682 B Pro and 342,961 B Classic under the unchanged slot. No safe feature-preserving reduction was established. Firmware-write safeguards stayed enabled; no device write occurred.

Pro current-source long-session follow-up: runner commit `12d6ddd69a189fad5f3504020d621a465218f5a1` ran the exact checkpoint Pro BIN through 33 Reader opens/exits in one QEMU guest. Internal free heap varied 580 B across Reader-exit samples, largest block stayed 147,444 B, and the 64 KiB glyph cache reached 53/64 slots without eviction. Logs/heaps/screenshots are preserved in private archive bundle `folio-nooir/s3/validation/2026-12-04-pro-native-font-current-source-long-session/evidence.zip` (3,353,718 B; SHA-256/LFS OID `562813f53f80ad9e828e2b9e81d3890bf7ad8f3fa94320ae969f421b69c91f01`). Detailed measurements and limits: [`S3_PRO_QEMU_LONG_SESSION_CURRENT_SOURCE_2026-12-04.md`](docs/validation/S3_PRO_QEMU_LONG_SESSION_CURRENT_SOURCE_2026-12-04.md). This is emulator evidence only.

Historical archive source-access snapshot: the initial bundle was prepared before C3 face discovery existed; its immutable `source-manifest.json` records that earlier state. The current C3 head and integration gate are recorded above and in [`docs/investigations/S3_PUBLISHER_EMBEDDED_FONT_INTEGRATION_2026-12-04.md`](docs/investigations/S3_PUBLISHER_EMBEDDED_FONT_INTEGRATION_2026-12-04.md). S3 has not compiled C3 language/hyphenation storage against its hardware backend. Continue with the C3 formats and cache design; keep CSS discovery and per-book models C3-owned, and implement only the S3 streamed-font/storage adapters after current-source validation and target-specific tests. The CFF/TTF QEMU run remains external-font evidence.

## CURRENT — 2026-12-04 — current-source Pro typography and Classic SDL2 validation

Current firmware source is S3 commit `3faf4da184ea234276bcb5a8136676b8e16daa16` on `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`; base/S3 SDK gitlinks remain `958720659ea289ae325e83db20049d0ea844800d` and `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Python 3.12.14, pioarduino 6.2.0.post1, semantic-version 2.10.0, Espressif32 55.03.37, Arduino-ESP32 3.3.7, ESP-IDF 5.5.2, esptool 5.1.2 and Xtensa 14.2.0+20251107 were preserved. TLS verification used the system CA bundle and strict PlatformIO SSL.

Both required profiles compiled. Pro BIN/ELF SHA-256: `305f63a8731654f6c605e2c9a933877b321a0373c91fbffd5107f4e5275ca4eb` / `99d7485be1562227df7d17eac6d18b7890be9e578f4f43c94e33c94d09afb691`; app slot 6,207,338/6,553,600 B (94.7%), static RAM 99,164/327,680 B (30.3%). Classic BIN/ELF SHA-256: `0262f9801087653d1d63d4843c75bef26e94cfcbe158394155c7957dcf02859f` / `5b8fbd106c4773bfbc29d1cbfe329773982e00e50eea0be07be7baff470d9082`; app slot 6,197,135/6,553,600 B (94.6%), static RAM 99,004/327,680 B (30.2%). Dedicated IRAM linker region reports 16,384/16,384 B; this is separate from total IRAM/DIRAM. Full maps, binaries and build logs are in the private current-source artifact bundle listed in `docs/S3_ARTIFACT_ARCHIVE.md`.

The PlatformIO blocker was resolved without config or source changes. Explicit `platformio @ URL` reproduced an archive metadata alias mismatch, but the actual pinned Espressif32 bootstrap passes a bare URL. In an isolated Python 3.12.14 environment, its full 47-package dependency set resolved and both profiles compiled successfully. TLS stayed enabled.

On the exact Pro BIN, QEMU passed settings migration/temp validation/promotion, backup-only restore, cold restart, truncated-temp rejection, malformed-primary backup recovery, Reader UI 14→16 pt reflow and a CFF→TTF→CFF family selection. Both font setting writes passed semantic validation and atomic primary promotion; cold restart restored OpenDyslexic, 16 pt and spine/page 1/1. The body-page SHA-256 matched before/after restart; the small footer difference was excluded from the page-body comparison. Two stale cache parameter sets were invalidated and rebuilt successfully. Exact report: [`docs/validation/S3_CURRENT_SOURCE_FONT_PERSISTENCE_2026-12-04.md`](docs/validation/S3_CURRENT_SOURCE_FONT_PERSISTENCE_2026-12-04.md). The old `2756113f` settings-save failure remains historical evidence, not current-source acceptance.

Publisher-embedded EPUB fonts remain an implementation gap. Current CSS parsing explicitly ignores `@font-face`, and the S3 registry selects one external native font path per family. The shared parser/catalog and per-book preference boundary versus S3 streamed-font/cache ownership are documented in [`docs/investigations/S3_PUBLISHER_EMBEDDED_FONT_INTEGRATION_2026-12-04.md`](docs/investigations/S3_PUBLISHER_EMBEDDED_FONT_INTEGRATION_2026-12-04.md); preserve C3 ownership of common models and coordinate that seam before implementation.

eink-qemu 0.9.2 exposes x3, x4, x4pro and picco machines, but no x4classic machine. Generic x4pro execution of Classic confirms boot compatibility only; it does not validate Classic screen/buttons. Continue SDL2, SDK host and mocked input work. No firmware writes occurred.

The 33-entry Pro CFF bundle is now independently recovered from private LFS: 417,627 bytes, SHA/LFS OID `07e6a9815b037a2ebc5b4c64bdd805dbe611f2020c23f6dff89451f50ff372fe`, all 52 embedded hashes verified in a clean depth-one clone. Current-source bundle recovery is recorded alongside it in `docs/S3_ARTIFACT_ARCHIVE.md`.

Archive HTTPS write permission succeeded through the managed Git/LFS proxy even though no token binding was visible in runtime metadata; no credential was exposed or persisted. The C3 artifact-recovery workflow inspected read-only uses the built-in `github.token` for Actions artifact retrieval and has no `FOLIO_NOOIR_ARTIFACT_READ_TOKEN` requirement in the inspected branch. That separate secret is not bound in the active Cloud runtime, so its presence cannot be verified. Shared Cloud configuration was left unchanged.


Classic host follow-up: Actions `47234768088` on docs/source commit `e5eb282075ea709cd9f95b69f85618b9373b076b` passed five-format SDL2 Reader lifecycle, button-driven 14→16 pt settings/reflow/restart with EPUB position restoration, isolated static OTF/CFF rendering, and CTest 732/732. Its private LFS evidence was fresh-clone recovered at archive commit `64eaba3`; outer checksum, ZIP and all 54 embedded hashes passed. This remains host-only. CBZ page 2 restoration is confirmed by logs; its before/after screenshots differ only by the transient prefetch banner. Full report: [`docs/validation/S3_CLASSIC_SDL2_ACTIONS_47234768088_2026-12-04.md`](docs/validation/S3_CLASSIC_SDL2_ACTIONS_47234768088_2026-12-04.md).

## Prior — 2026-12-03 — Pro native CFF 33-entry session and Classic QEMU feasibility

The expanded Pro CFF runner passed 16 cycles in one long-lived QEMU process: 33 Reader entries/teardowns, 34 page turns, repeated switching between two EPUB paths, and 16→18 pt UI reflow. Exit internal heap stayed within 197,736–198,304 B; the largest block was 147,444 B at all 33 exits, and minimum free heap was 168,504 B. Captured PSRAM free ranged from 7,253,804 B to 7,670,028 B; minimum was 7,189,724 B. The per-session minimum free heap varied by 284 B across exit samples; this workload showed no progressive loss. The 64-slot cache occupied 22–53 slots with no eviction in these smaller books; saturation/eviction is separately demonstrated with a Latin-1 stress fixture. This older image still rejects the Text Settings temp on semantic validation and logged one stale section-cache entry that it invalidated/rebuilt; do not count its preference as persistent. Full evidence and limitations are in [`docs/validation/S3_NATIVE_FONT_LONG_SESSION_33_ENTRY_2026-12-03.md`](docs/validation/S3_NATIVE_FONT_LONG_SESSION_33_ENTRY_2026-12-03.md). The earlier 17-entry run is retained as a separate archive record.

The 33-entry evidence bundle is prepared and LFS-staged locally (417,627 bytes; SHA-256 `07e6a9815b037a2ebc5b4c64bdd805dbe611f2020c23f6dff89451f50ff372fe`; local archive commit `bec3d6d059c0b295d02327d0f4e50fdad2b90d7e`) but could not be pushed to the private artifact repository because this session lacks archive-repository write credentials. It remains workspace-local under ignored `.cloud/`, so treat durable recovery as pending. The already-published cache-saturation bundle remains independently retrievable.

Classic firmware booted under the generic eink-qemu `x4pro` model and identified as X4 Classic, but the captured display was a uniform frame, there were zero panel refreshes, and the model has no Classic button input. The emulator has no `x4classic` machine. This probe establishes only MCU/application boot compatibility; it does not validate Classic Reader, CFF rendering, display, input, or peripheral behavior. Classic CFF remains SDL2 host evidence. Do not alter production behavior to fit the emulator.

The run used the preserved `2756113f` CFF Pro candidate (BIN SHA-256 `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08`; ELF SHA-256 `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445`) and pinned SDK gitlinks. It did not rebuild or write firmware. Private LFS payload SHA-256 `8994129239c3507d5b80a9def3bd9d513b0559d55b958065b98427d9e2dcb1ec`, payload commit `a7eaa9556c6a23dc231f5d42554bb9098e996769`; recovery/index commit `96c50ddc8a4f74c89acdfaf8b777c63fc793555f`. The staged-pointer verifier passed, and a fresh shallow clone verified outer SHA-256, ZIP integrity and all 94 inner hashes.

The UI-driven DejaVuSans TTF family switch itself also loaded and rendered in Pro QEMU. However, leaving Text Settings on this older candidate rejected the temp settings file (semantic validation lacked `fadingFix`) and kept the primary OpenDyslexic setting. This image predates the integrated shared settings correction and does not establish current-branch behavior. A fresh S3 CFF build from `f6526398` was blocked by the pinned Espressif32 platform's internal package bootstrap (`platformio` 6.1.19 URL metadata identifies as `pioarduino-core`); GitHub-to-codeload download was reachable with TLS verification enabled. The Python/PlatformIO pins remain intact and esptool was restored to 5.1.2. Details: [`docs/investigations/S3_PRO_NATIVE_FONT_FAMILY_SWITCH_2026-12-03.md`](docs/investigations/S3_PRO_NATIVE_FONT_FAMILY_SWITCH_2026-12-03.md).

The follow-up Pro cache stress run filled the bounded CFF glyph cache to 64/64 and rendered through 2,326 LRU evictions on a deterministic 94-codepoint Latin-1 EPUB. Seven page renders/six turns passed in one guest; internal heap recovered from 188,548 B active to 198,416 B at Reader exit, with the largest block returning from 142,952 B to 143,236 B. This is a short emulator stress result with an external OTF, not embedded-font or physical memory qualification. Exact evidence, fixture/font hashes, limitations and private LFS recovery are in [`docs/validation/S3_PRO_QEMU_NATIVE_FONT_CACHE_STRESS_2026-12-03.md`](docs/validation/S3_PRO_QEMU_NATIVE_FONT_CACHE_STRESS_2026-12-03.md) and `docs/S3_ARTIFACT_ARCHIVE.md`.

Next: after resolving the pinned platform bootstrap in the reviewed Cloud environment, rebuild from current source and verify family-change save, backup/atomic promotion and cold restart; then expand to multiple font families, broader supported glyph coverage, repeated font changes/reflow across longer sessions and larger EPUB content. Continue publisher-font discovery, UI fallback, malformed/missing-glyph recovery, and lifecycle checks around sleep and USB/SD ownership. Keep C3 ownership of shared preferences. The consolidated physical gates are in [`docs/hardware/S3_CONSOLIDATED_PHYSICAL_ACCEPTANCE.md`](docs/hardware/S3_CONSOLIDATED_PHYSICAL_ACCEPTANCE.md). OTA remains disabled and first-boot rollback is unproven; no generic `firmware.bin` fallback.

## Prior — Pro native CFF Reader multi-book long-session

From runner commit `c3bb4b9b61f1f669c28f635d3b065aa63a494f4d`, one Pro firmware-QEMU guest on the preserved `2756113f` CFF candidate passed 7 Reader entries/exits, 8 page turns, a UI-driven 16→18 pt change/reflow, and three switches between two EPUB paths. Persisted Recent Books contained both. Internal free heap after six steady exits stayed 197,744 B with 147,444 B largest; the first exit was 198,320 B. Session minimum was 168,484 B. PSRAM free ranged 7,253,804 B in active work to 7,670,028 B on exit, with minimum 7,189,724 B. The bounded 65,536 B / 64-slot native glyph cache reached at most 53 occupied slots with zero eviction. Sixteen page-render samples ranged 1,248–5,183 ms (median 2,171 ms), including panel refresh; this is emulator timing, not a controlled physical benchmark. Details and limits: [`docs/validation/S3_NATIVE_FONT_LONG_SESSION_2026-12-03.md`](docs/validation/S3_NATIVE_FONT_LONG_SESSION_2026-12-03.md).

The reusable runner [`scripts/run_s3_pro_qemu_native_font_long_session.py`](scripts/run_s3_pro_qemu_native_font_long_session.py) checks the candidate BIN hash and writes only disposable QEMU/SD outputs; it neither rebuilds nor writes firmware. The distinct-book paths were verified in persisted Recent Books. A separate runner, [`scripts/run_s3_pro_qemu_native_font_cache_stress.py`](scripts/run_s3_pro_qemu_native_font_cache_stress.py), filled the 64-slot cache and verified rendering through evictions on a supported Latin-1 fixture; both outputs are archived independently. Publisher fonts, native UI fallback, malformed/missing-glyph fallback, multi-family long-session behavior, Classic firmware-QEMU rendering and hardware coexistence remain open. Earlier archive history remains intact, as recorded in [`docs/S3_ARTIFACT_ARCHIVE.md`](docs/S3_ARTIFACT_ARCHIVE.md).

`docs/S3_DEVICE_AWARE_UPDATE_REQUIREMENTS.md` records Pro/Classic device identity, partition, authentication and recovery requirements for the C3-owned updater contract. S3 OTA enablement remains blocked: generic `firmware.bin` fallback is prohibited, and first-boot rollback/health confirmation is unproven. Experimental firmware-write macros remain enabled.

Read-only coordination: C3 continuation at `d4588f0aa6c1be23fbb9eef573eb89232ed59a31`; Picco at `d42b6ebc6a92d1dae8c15c2dbbac358d38d00526`. C3 owns reader settings and Metalio research; no duplicated investigation or shared models were added. Picco's owner owns its port; S3 hardware interfaces remain reusable for review.

## 2026-12-03 — XDG-backed Actions regression

Source commit `8b4d218603f4a09bdf76560d3a2af0b7f3aace0c` passed Actions run `47059049283`. Both jobs automatically created disposable `.cloud/qemu` XDG data/config/cache directories. CTest passed 732/732. Classic SDL2 build, button/menu smoke and EPUB/TXT/XTC/XTCH/CBZ page-turn and Reader exit/reopen coverage all passed. This remains host simulation; firmware QEMU and physical validation are recorded separately.

Private archive commit `566dfc089bbbe25c99719d462f83b69db4d85e93` stores `folio-nooir/s3/validation/2026-12-03-actions-47059049283/evidence.zip` (429,458 bytes, SHA-256/LFS OID `22c323aa3707f5a931349c3301a77e5be2d06d2d6aa8b99e60466e9fac527354`). A fresh clone retrieved the LFS object, verified the outer sidecar, passed `unzip -t` and checked all 33 embedded hashes.

## 2026-12-03 — Classic Reader settings parity runner

From source `42ed80172d5d736803dea9d18a1f416665b57bcd`, Actions run `47070072678` passed both jobs: CTest 732/732 and Classic SDL2 build, button smoke and EPUB/TXT/XTC/XTCH/CBZ Reader lifecycle. The new runner also passed button navigation through Reader Menu and Text Settings, 14→16 pt change, different post-reflow page screenshot, persisted settings JSON `fontSize: 2`, Reader exit, and simulator process restart against the same folder-backed SD. It restored EPUB spine 1/page 0, and the selected-size UI screenshot hash matched across restart. The first attempt `47068797220` exposed a missing Down/Confirm pair after reopening; the corrected exact-head run passed. This remains host simulator validation, not firmware QEMU or physical validation. No production behavior was changed.

The result is durably archived at private archive commit `1ddd16c28bb98fc9a32c928be0c79dd2f80668a0`, payload `folio-nooir/s3/validation/2026-12-03-actions-47070072678/evidence.zip` (397,856 bytes, SHA-256/LFS OID `e456d5bbd81f1b9cf1dd36a17c502e758425d73fc7f1fd7d918e697fdcfaf4e6`). The mandatory LFS staged-pointer gate passed before commit. A separate clean clone pulled the object, verified the outer sidecar, passed ZIP integrity and checked all embedded hashes. This archive update raced with a Picco Actions archive commit; changes were reconciled by a normal merge and push, without rewriting history. See `docs/investigations/S3_CLASSIC_READER_SETTINGS_UI.md` and `docs/S3_ARTIFACT_ARCHIVE.md`.

The stale Pro Reader settings row in the private archive index was corrected after re-reading from a fresh clone at `3e5439ccfc632abc33d84a1c318cb3f4c4788945`: the 277,079-byte LFS object had the recorded outer SHA-256 and all 39 embedded hashes passed. The central archive update is commit `4ca52e32200b0948670a885249a170c90eca7651`; the mandatory staged LFS verifier ran and reported no staged artifact payloads. Classic settings and simulator restart validation is now complete at the host-simulation level as recorded above.

## 2026-12-03 — Repeated Pro Reader performance baseline

Three independent firmware-QEMU runs used the preserved Pro BIN/ELF from source `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`; no firmware was rebuilt. Each run passed the existing UI font-size/reflow/cold-restart regression. Cold first-page rendering measured 5,150–5,172 ms, cached page turns 2,112–2,113 ms, and reflow 2,106–2,107 ms. Minimum internal free heap was 166,512–166,532 B; the stable largest block was 139,252 B and the temporary page-build low was 131,060 B, returning after cleanup. Each run recovered to 198,476 B free after Reader activity destruction. One 2,204-byte PSRAM pixel-cache allocation was observed; no native font glyph-cache statistics were produced. These are separate QEMU processes and do not check repeated Reader entry/exit in one long-lived session, physical PSRAM, or peripheral coexistence. Details are in [`docs/validation/S3_MEMORY_ATTRIBUTION_2026-12-03.md`](docs/validation/S3_MEMORY_ATTRIBUTION_2026-12-03.md).

The three-run evidence bundle is at private archive commit `b78398f810e1bec3da71fa78919fb876e34cabc5`, path `folio-nooir/s3/validation/2026-12-03-pro-qemu-repeated-reader/evidence.zip`, 1,004,233 bytes, SHA-256/LFS OID `dd5a980b0c3c2d9d7fddb78bf7187b23317aab6fba039b3cdde19df1a02f42c1`. The mandatory LFS pointer check passed, and a clean clone verified its outer checksum, ZIP integrity and all inner hashes.

## CURRENT — 2026-12-03 — FreeInkFont host TTF/CFF baseline

The pinned `freeink-sdk-s3` `FreeInkFont/test/host/run.sh` suite passed with ASan/UBSan and the repository's existing OpenDyslexic OTF fixtures: 42/42 render/options checks, 7/7 minimal-profile checks, 7/7 explicit-off checks, four CFF faces inspected and rasterized through memory and stream inputs, and compiler stack-frame checks passed. Default raster output parity hash remained `7656bad41d252034`. At that earlier checkpoint this was SDK host-component evidence only. The later integrated Nooir Classic SDL2 CFF host comparison passed at source `55a80a3b3e4e22e7d5f2382441fcd8cef0ff0ef6`; it does not establish firmware-QEMU or physical behavior. Publisher fonts, malformed-font fallback, and C3 `.cpfont` compatibility remain separate validation items. No firmware write occurred. Original SDK evidence is in `docs/investigations/S3_FREEINKFONT_HOST_CFF_2026-12-03.md` and private archive commit `ae04ee40bece73d4d4b01ed80c17f659b76b656b`.

## 2026-12-03 — Pro five-format firmware-QEMU lifecycle

**Source/docs:** branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, five-format run source `b3abc55c796ed64bd7efa778b4e445eb3aa4b869`. **Firmware:** matching `nooir167_x4pro_ble_exp` BIN/ELF from `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`; BIN SHA-256 `19372ec04c272b4ccfebcb3c8326c454147bb57a48d247e5772ae9586d7cb5ea`, ELF SHA-256 `93ff1ef883431aaef05189528c40637596277f32faea40ae7517a71cf1d60c32`. SDK and toolchain pins are unchanged from the sections below.

`scripts/run_s3_pro_qemu_reader_formats.py` passed on eink-qemu 0.9.2 / X4 Pro / UC8279-68 for EPUB, TXT, XTC, XTCH and CBZ. Each guest opened the book, rendered page 1, turned to page 2, exited Reader, cold-restarted on the same disposable 2,050 MiB FAT32 image, reopened RecentBooks and restored page 2. Full-screen pixels matched across turn/restart for EPUB/TXT/XTC/XTCH. CBZ restored page 2 and its stable reader-body crop matched; the crop excludes the prefetch banner and footer. The fixture hashes, commands, logs, HTML reports and screenshots are in the evidence bundle. A follow-up investigation found that the QEMU CLI `swipe:` path missed this Pro gesture, while timed GT911 device contact frames open and render `EpubReaderMenu`; do not change production gestures to accommodate the CLI path. The reusable UI runner now changes 14→16 pt, observes EPUB reflow, and verifies reading position and preference after cold restart.

The private Git LFS archive index is current at `566dfc089bbbe25c99719d462f83b69db4d85e93`; it contains `folio-nooir/s3/validation/2026-12-03-pro-qemu-reader-formats-b3abc55/evidence.zip`, 451,236 bytes, SHA-256/LFS OID `1246b86ca1d06c7877a1c500d3929735eae89c441e8095c1d23bb980fa2f37ad`, indexed at archive commit `318e1e85e88b50b33b4ac1d7dd0b7e5b59f51b2b`. The staged-pointer verifier passed; a fresh private clone retrieved the LFS payload, verified the outer checksum, passed `unzip -t`, and checked all 119 embedded file hashes. The bundle omits disposable virtual card images and sanitizes Cloud/temp paths. This is firmware QEMU evidence, not physical validation.

**Completed in this continuation:** Pro writable QEMU SD and disposable XDG setup; legacy settings migration, validated temp promotion, backup-only recovery and cold-restart persistence; malformed/interrupted-state guest checks; five-format Reader page turn/exit/cold restart/position restore; Pro touch-driven 14→16 pt change, EPUB reflow, position preservation and font preference restoration after cold restart; Classic SDL2 button-driven 14→16 pt change/reflow, saved setting, exit, simulator restart and EPUB position restoration. **Remaining:** publisher-embedded fonts, native UI fallback, full scalable TTF/CFF behavior, Classic CFF rendering, font lifecycle, repeated-session memory/performance measurements and hardware integration. Preserve prior exact/CFF candidates. Do not flash, merge stable, publish firmware or weaken firmware-write safeguards.

## 2026-12-03 — Pro Reader touch and font-size UI validation

The investigation and reusable runner are documented in [`docs/investigations/S3_PRO_QEMU_READER_SETTINGS_UI.md`](docs/investigations/S3_PRO_QEMU_READER_SETTINGS_UI.md) and [`scripts/run_s3_pro_qemu_reader_settings.py`](scripts/run_s3_pro_qemu_reader_settings.py). The exact Pro firmware was sourced from `30fd6f7b34f2aa8b58824ede5247d751c3b668dc` (BIN SHA-256 `19372ec04c272b4ccfebcb3c8326c454147bb57a48d247e5772ae9586d7cb5ea`; ELF SHA-256 `93ff1ef883431aaef05189528c40637596277f32faea40ae7517a71cf1d60c32`). Documentation/workflow HEAD at validation was `ee628d4a81d916453cbe3c8b65c5d2244b8ea0f4`; the `EpubReaderActivity.cpp` source matches the firmware source.

The initial scripted swipe used CLI pointer injection and did not open the menu. Orientation transforms and recognizer thresholds were inspected; timed QEMU GT911 contact frames opened the menu and produced the correct visible list. The initial stale screenshot was due to capture timing before the new frame; a later settled screenshot was correct. This is a QEMU input/capture limitation, not a reproduced production gesture defect; physical touchscreen behavior remains unvalidated.

The Pro guest tapped Reader Options, changed Text Settings from 14 pt to 16 pt, reflowed the EPUB and retained the reading page. After a cold guest restart, the page screenshot hash and selected-size screen hash matched the post-change values. Extracted `/.crosspoint/settings.json` has `fontSize: 2`, `orientation: 0`, and `touchReaderControls: 1`. Logs confirm temp validation, primary promotion and `save_result=written`. The mandatory staged LFS pointer verification passed; a clean clone recovered the 277,079-byte payload from final private archive head `3e5439ccfc632abc33d84a1c318cb3f4c4788945`, passed outer SHA-256 and ZIP integrity, and verified all 39 embedded file hashes. See `docs/S3_ARTIFACT_ARCHIVE.md` for retrieval details.

Observed QEMU Reader minimum internal heap was 166,532 B; Reader steady state showed 182,708 B free and 139,252 B largest block. During settings reflow the largest block was 131,060–139,252 B. Reader teardown increased free heap from 192,480 B before section release to 198,476 B after Activity destruction. These measurements are emulated and fixture-specific; they do not represent physical PSRAM or coexistence with BLE/USB/SDMMC. No device was flashed.

The Cloud environment draft was reviewed read-only at revision 22 against S3 and the Picco experimental requirements. It pins S3 SDK/tooling, CA/TLS behavior and QEMU download hashes and builds Pro/Classic. It does not declare a separate Picco checkout/profile and has no proven restricted egress allowlist. The current active policy is unrestricted and enforced. `docs/S3_CLOUD_ENVIRONMENT_SPEC.md` records a common reproducible specification, including isolated XDG state and separate device outputs. The shared draft/published configuration and network policy were not modified; owner review and publication remain required before applying changes.

Cross-workstream read-only refresh on 2026-12-03: the designated C3 continuation branch is at `bdfa01469400b43ec90faf6ee0213d6f5505265d`. Its latest note confirms exact shared settings fix `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5`; Actions `47061502034` passed 866/866, C3 firmware compile and QEMU boot on descendant `66319727c7c215d737c169fe68b790d23cda20ad`. This does not replace S3 migration/QEMU evidence. C3 remains owner of Metalio research; S3 did not duplicate it. Picco branch latest docs are `b24efb6ebe132a1574c5b71860cb7b46c148d676` over code head `1ab8958624ad66411a522a39316b9253f0f76c0a`, with draft PR #4 open. Actions `47066245910` passed its firmware identity/write guards and five-format SDL2 host tests including CBZ touch/page-ready checks. QEMU guest Reader entry and changed-setting restart remain open because its input path lacks a working Confirm interaction; physical stock recovery and hardware behavior remain unvalidated. No shared application models or Picco code were copied into S3.

---

## 2026-12-03 — Pro writable QEMU SD and persistence acceptance

**Current source/docs branch:** `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, starting source commit `c6d78d9b0d0d32153280b84e96f1b0ce025ab2dc`. **Firmware under test:** matching Pro BIN/ELF from firmware source `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`; BIN SHA-256 `19372ec04c272b4ccfebcb3c8326c454147bb57a48d247e5772ae9586d7cb5ea`, ELF SHA-256 `93ff1ef883431aaef05189528c40637596277f32faea40ae7517a71cf1d60c32`. Both shared SDK gitlinks and Python/PlatformIO dependencies remain as listed in the prior checkpoint below.

The previous writable-card blocker came from eink-qemu 0.9.2 trying to create XDG data under a read-only `/home/agent`. Each CLI call now sets `XDG_DATA_HOME`, `XDG_CONFIG_HOME` and `XDG_CACHE_HOME` below ignored `.cloud/qemu`; QEMU SD creation, listing, put/get, mkdir/rm, and in-place guest writes succeed. The QEMU tool and generated cards remain in the Cloud workspace. No TLS or firmware-write safeguards changed.

`python3 scripts/run_s3_pro_qemu_settings_persistence.py` passed all three Pro firmware-QEMU cases using disposable 2050 MiB FAT32 images:

- Legacy settings at `/.crosspoint/settings.json` were read, parsed and validated. The generated temp passed semantic validation and logs confirmed primary promotion. The migrated main and backup retained legacy identity fields and hidden device settings.
- Cold restart selected the valid primary, re-entered RecentBooks and left `settings.json` byte-identical: SHA-256 `6a42ec2512e82efcd62c30373524f2ba240a3f01c6a2b710715127e868fb1d36`.
- On an isolated copy with primary removed and valid `.bak` retained, firmware selected `bak`, restored main and entered RecentBooks. Restored JSON matched the migrated primary.

This confirms the fix addressed the production serializer/validator mismatch, not just a bad fixture. The earlier manual fixture was initially placed at the wrong root; the reusable test now uses the firmware's actual `/.crosspoint/` directory. QEMU remains emulator evidence, not physical SD validation. Sanitized report, logs, panel screenshots and checksums are durably archived at private archive commit `9810903b50c56aaf4ce6c4506d2048137ed3afd5` (payload commit `a3c27c06a2d6a81053babe01bd4448de89fc3908`), path `folio-nooir/s3/validation/2026-12-03-pro-qemu-settings-persistence/evidence.zip`, 69,038 bytes, SHA-256/LFS OID `b239feb8bf4c8d4fb89c103a2c3357e6157f913d9a469bb7970b1cee954a75e6`. Fresh checkout retrieval, outer checksum, ZIP integrity and all 42 embedded file checksums passed. Five-format Pro QEMU and malformed/interrupted guest-state recovery are complete. Reader/font preference UI persistence and physical validation remain open. Classic five-format evidence remains SDL2 host simulation only.

The user-designated 1.6.8 continuation branch was refreshed read-only at `bdfa01469400b43ec90faf6ee0213d6f5505265d`; its latest commit records the shared settings correction test evidence. No Metalio findings were added in this commit. Do not repeat that investigation; adopt only reviewed S3-specific findings when available.

The source repository now includes `scripts/verify_git_lfs_staging.py`. Before each private archive commit, initialize Git LFS filters, stage payloads, then run this verifier against the archive worktree. It requires `filter=lfs`, validates canonical pointer bytes in the Git index, and compares pointer SHA-256/size with the working payload. This blocks a repeat of the previous ordinary-Git-bundle mistake without rewriting existing archive history.

---

## 2026-12-03 — integrated settings fix and Classic reader lifecycle

**Latest validated S3 implementation/workflow commit:** `09476c76d7ba6ed4074d6e922a48fcbee05ed540` on `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`. The compiled Pro/Classic firmware pair is from clean source `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`, integrating the exact C3 shared settings correction `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5`. Firmware baseline remains `2756113f2ebd9e8c05cf33e817655f1883fa338f`; base SDK `958720659ea289ae325e83db20049d0ea844800d`; S3 SDK `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Toolchain is Python 3.12.14, pioarduino 6.2.0.post1 and semantic-version 2.10.0; strict TLS verification used the system CA bundle.

### Paired S3 firmware after the shared settings fix

| Profile | BIN bytes / SHA-256 | Matching ELF SHA-256 | App slot | Static memory |
|---|---|---|---:|---|
| `nooir167_x4pro_ble_exp` | 6,207,872 / `19372ec04c272b4ccfebcb3c8326c454147bb57a48d247e5772ae9586d7cb5ea` | `93ff1ef883431aaef05189528c40637596277f32faea40ae7517a71cf1d60c32` | 6,207,338/6,553,600 (94.7%, 346,262 bytes free) | RAM 99,164/327,680 (30.3%); DIRAM 184,426/341,760 (53.96%); IRAM 16,384/16,384 (100%) |
| `nooir167_x4classic_ble_exp` | 6,197,680 / `14f7f56ff1959cd6317cb4faf4ff575ed83ce114b915f5176174cd59c324d177` | `267d5e87077e3203c6c6e6efe704c0be99ede05b6a4ca5974c7874ad23fb5399` | 6,197,135/6,553,600 (94.6%, 356,465 bytes free) | RAM 99,004/327,680 (30.2%); DIRAM 183,791/341,760 (53.78%); IRAM 16,384/16,384 (100%) |

Exact BIN/ELF pairs, exporter manifests, sanitized compiler logs and linker maps are durably stored in private archive repository `toshio2011/nooir-artifact-archive`, archive commit `9f5b06c`. Checkpoint payload `folio-nooir/s3/checkpoints/2026-12-03-settings-fix-30fd/bundle.zip` has SHA-256/LFS OID `51ee1669f90712fd11d6cee498f75e5e9e530eebe25abf0abd4b6869a85e5e1f`. Fresh-clone LFS retrieval, outer checksum, ZIP integrity and all 13 embedded checksums passed at recovery commit `b0523c7b9cb85361c5bf174ffd2adb27890239c9`.

### Persistence fix and regression evidence

The C3-owned shared correction was cherry-picked exactly; S3 commit `30fd6f7b` separates the persisted model catalog from device-visible controls. Pro frontlight controls remain present, while unsupported Classic tilt remains hidden. Serialization validation remains strict and requires `fadingFix`. C3 reported 866/866 host checks before publication. S3 Actions run `47035220774` passed **732/732** CTest checks, including settings current/legacy documents, hidden field preservation, validation, atomic replacement, backup recovery and interrupted-write coverage. The workflow's Python schema-contract registration was corrected after run `47034499151` found the `.py` test lacked a discovered interpreter.

Actions run `47035220774` passed both 732/732 CTest checks and the Xvfb-backed Classic SDL2 workflow. Classic EPUB, TXT, XTC, XTCH and CBZ lifecycle coverage opened Reader, captured differing page-turn frames, then exited and reopened Reader twice. The report, per-format logs and 15 screenshots are durably archived in validation payload `folio-nooir/s3/validation/2026-12-03-actions-47035220774/evidence.zip` (424,513 bytes; SHA-256/LFS OID `9c905010f9e7127173fc1fedb41fa871c4a36d6c01bc55ebb156ca5351a115ec`); fresh-clone LFS retrieval, outer checksum, ZIP integrity and all 34 embedded checksums passed at recovery commit `b0523c7b9cb85361c5bf174ffd2adb27890239c9`. This is host simulation only; it does not execute the Classic BIN or prove cold-boot settings durability. **Historical status, superseded by the first handoff entry:** Pro QEMU migration/restart was pending while SD writes returned `EROFS`; the writable XDG state fix and Pro firmware persistence run are now verified.

### Next gates

1. Pro firmware QEMU EPUB, TXT, XTC, XTCH and CBZ page turn, exit, cold-restart and reading-position restoration are complete. Pro UI-driven font-size change, EPUB reflow, reading-position preservation and cold-restart preference restoration are complete. Classic SDL2 button-driven settings, reflow and process-restart persistence are complete; continue Pro native family/font preferences and Classic CFF rendering coverage.
2. Guest boot recovery from a truncated/interrupted temporary file, malformed primary with valid backup, backup-only restoration, migration, validated promotion and cold restart are complete. The interrupted-file test validates recovery from the resulting filesystem state, not power loss at every write boundary.
3. Continue typography, linker/IRAM, internal heap/largest block/PSRAM, touch/frontlight, Classic buttons/tilt, BLE/USB/Wi-Fi/Nearby/storage and power work without changing partition tables or sacrificing features.
4. Preserve shared application ownership and coordinate against C3/1.6.8 and the forthcoming Picco workstream when its branch/contracts are published; do not implement Picco independently.

---

## 2026-12-03 — continuation, artifact archive and cross-device state

**Source branch:** `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`. **S3-only CFF profile change:** `e0f24c22fdf4ce9199f43bb400f16065dac80909`; exact firmware baseline: `2756113f2ebd9e8c05cf33e817655f1883fa338f`. Base SDK: `958720659ea289ae325e83db20049d0ea844800d`; S3 SDK: `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Both S3 profiles compile with the pinned Python 3.12 / pioarduino / semantic-version toolchain. CFF is enabled only in the S3 experimental profile. The clean Actions validation used source `9913b482a0511824982c3930e3839a54321b073f`; its archive and handoff documentation were subsequently recorded in `2d1516db9c052af68b691d742a15cc5da0591945`. This follows the user's starting checkpoint `7d305b2f8a302a210f4b93c312caaf9b94efcb8e`.

### Artifact preservation

`docs/S3_ARTIFACT_ARCHIVE.md` is the inventory and recovery procedure for exact-checkpoint Pro/Classic pairs, separate CFF candidates, sanitized logs, QEMU screenshots/reports, heap snapshots, memory data and manifests. They are durably stored in private GitHub repository `toshio2011/nooir-artifact-archive`, under `folio-nooir/s3/checkpoints/2026-12-03-2756113f/bundle.zip`. The sanitized firmware ZIP is 183,887,976 bytes with SHA-256/LFS object OID `329b7c9f9bdc3be66b9ec7538f907d810c3c9cbe40bc158831e42be759b93e55`. Validation evidence for Actions run `47029144961` is also archived at `folio-nooir/s3/validation/2026-12-03-actions-47029144961/evidence.zip`; it is 131,929 bytes with SHA-256/LFS OID `33920c4b6b91f2e2afcf651cb491ba2f0715098a1c83c2173649ecb7369a2e3c`. Both are indexed at private archive commit `a0b73acc4289482c3d02e2b6c2052bf99e143d1a`. A new isolated checkout initialized Git LFS, retrieved both objects, passed both outer checksums and ZIP integrity checks, and verified all 61 exact-checkpoint, 16 CFF and 10 Actions evidence entries. The private archive remains separate from the public source repository; no firmware release was made.

Exact checkpoint BIN/ELF hashes and the CFF pairs are in the inventory, manifests and embedded `SHA256SUMS`. All preserve `NOOIR_DISABLE_FIRMWARE_FLASHING=1`, `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1`, and mark `flash_performed=false` and `is_for_flashing=false`. No hardware was flashed.

### Memory and runtime status

The integrated Classic CFF candidate uses 6,198,115/6,553,600 app bytes (94.6%; 355,485 bytes remaining), static RAM 99,004/327,680 bytes (30.2%), DIRAM 183,791/341,760 bytes (53.78%) and the dedicated PlatformIO IRAM metric 16,384/16,384 bytes (100%). The linker map splits 15,356 bytes of `.text` plus 1,028 vector bytes into dedicated IRAM; another 84,787 bytes of `.text` is charged to the 341,760-byte DIRAM region. Largest dedicated-IRAM symbols are ESP-IDF flash, heap, sleep, backtrace, GPIO, IPC and clock routines; no application code was moved. Exact/CFF comparison shows the CFF profile adds 64,352 bytes on Classic and 64,520 on Pro, while static RAM, DIRAM and dedicated IRAM values stay unchanged. See `docs/validation/S3_MEMORY_ATTRIBUTION_2026-12-03.md`. Per-device map/source attribution is resolved; the report also records Pro QEMU CFF cache, heap and timing observations. Physical heap/PSRAM margin and coexistence remain open.

Pro QEMU evidence remains emulator-only: TTF render/exit/reopen passed 24/24 steps, malformed-font built-in fallback 14/14, static OTF/CFF candidate 24/24, and the integrated settings migration/promotion, backup-only recovery and cold-restart regression passed. The serializer mismatch was corrected by the shared C3 fix; S3 does not fork persistence. Classic SDL2 static OTF/CFF coverage is now accepted at Actions run `47157678226`; Classic firmware QEMU and physical checks remain open.

### C3 coordination and environment

The designated C3 continuation head `bdfa01469400b43ec90faf6ee0213d6f5505265d` records the shared settings fix and points to Actions `47061502034`, which passed 866/866 host checks, C3 compile and C3 QEMU boot on descendant `66319727c7c215d737c169fe68b790d23cda20ad`. The C3-owned Metalio research remains separate and was not repeated here. Keep shared 1.6.8 settings, persistence, menus, sync protocols and plugin systems C3-owned; S3 supplies device-specific rendering, input, storage, memory and connectivity adapters. The updated cross-device matrix is `docs/S3_C3_FEATURE_PARITY.md`.

The current published Cloud policy is enforced unrestricted egress. `api.registry.platformio.org` and `api.registry.nm1.platformio.org` returned HTTP 200 with TLS verify result 0. Pinned Python 3.12.14, pioarduino 6.2.0.post1 and semantic-version 2.10.0 pass `pip check`; the pinned ESP32 platform setup and both S3 dependency resolvers completed with the system CA bundle and strict TLS enabled. The package resolvers reported already up to date. This instance has no root/sudo, CMake or SDL2 development headers. The saved onboarding draft has been revised to preserve firmware setup without failing when SDL2 cannot be installed; it requires review/publication before use. Actions run `47029144961` passed all jobs: clean-runner CTest built 200 targets and passed 725/725 tests; Classic SDL2 built `simulator_nooir167_x4classic`, injected scripted button input and captured two BMP screenshots. The evidence is preserved in the private LFS archive and has been independently recovered and checksum-verified. Egress narrowing remains unvalidated; no firmware release, stable merge or physical flash occurred.

### Settings migration root cause — 2026-12-03

The disposable Pro QEMU FAT32 image was read without mutation. Its legacy primary `settings.json` has the full validator identity, including `fadingFix: 1`. After migration, the 2,419-byte failed temp file was readable and valid JSON (`read=1 parse=1`), but omitted `fadingFix`; semantic validation returned false. The failure occurred before replacing the primary. This diagnosis is historical; the shared fix is integrated as documented in the current entry above.

Root cause: `CrossPointSettings::toJson()` iterated the UI-effective list and touch-profile filtering omitted `fadingFix`, while semantic validation required it. C3 fixed this in shared commit `435787a8f2a4e5bdad8c532a71ecb29bc21ab2b5`; S3 cherry-picked it into `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`. Host regression now passes, including temp verification, atomic replacement and backup/restart cases. **Historical status, superseded by the first handoff entry:** guest validation waited on QEMU's read-only XDG state path. See `docs/investigations/S3_QEMU_SETTINGS_MIGRATION.md` for the completed Pro QEMU result and remaining gates.

### Regression refresh and Classic SDL2 cloud smoke

On 2026-12-03, host FreeInk font regressions passed 42/42 checks; the real static OTF fixture loaded successfully; minimal and explicit-off option suites passed 7/7 each; default-render output hashes matched across the tested optional-module configurations. `S3RasterGlyphAdapterTest` passed 3/3, firmware artifact contracts 5/5, and firmware-write safeguards 1/1. The clean GitHub Actions run `47029144961` configured and built 200 CTest targets and passed 725/725 tests. The initial CTest attempts identified and corrected stale BLE memory predicate test calls and added generation for ignored localization headers.

The same `ubuntu-24.04` workflow compiled the Classic SDL2 app, injected scripted button input, and captured two screenshots: an empty Recent shelf and the File Transfer menu. This initial run was host simulator smoke only. The expanded Actions run `47035220774` subsequently passed 732/732 CTest checks and Classic Reader entry/page-turn/exit/reopen for EPUB/TXT/XTC/XTCH/CBZ. It remains host simulation evidence; no firmware QEMU or physical device test is implied. Sanitized logs, costs, screenshots and checksums are preserved in the private LFS archive.

## 2026-12-02 — Codex Cloud continuation and candidate-06 evidence (historical)

This status was accurate at the earlier handoff only. The successful exact-checkpoint and CFF Cloud builds below supersede its build-pending statements; see the 2026-12-03 continuation above.

**Workstream status: ACTIVE — prepared for Codex Cloud.** This entry supersedes the earlier Dec 2 text that said no native-font loader existed and no font-rendering runtime had been exercised. The authoritative isolated checkout remains the S3 development branch; the pre-publication branch head was a813188726288d2efb28e78e099cd5c49eae55aa, and the exact Cloud start commit is reported with the published checkpoint.

### Pinned inputs and Linux build guide

- Nooir repository: https://github.com/toshio2011/folio-nooir, branch codex/nooir-crosspoint-hardware-foundation-feasibility-20261127.
- Base SDK gitlink: 958720659ea289ae325e83db20049d0ea844800d.
- S3 SDK gitlink: 4d01f71ec5f322987cad4a309684ae2f6f6dc047, published on toshio2011/freeink-sdk branch codex/nooir-s3-capability-20261201; it corresponds to local SDK commit 241820166e4cfd120e969ead80e31d70e284c946. The parent gitlink already pins this exact revision.
- Reproducible Linux build steps, environment variables, profile names, outputs, and safeguards are in [docs/S3_CLOUD_BUILD.md](docs/S3_CLOUD_BUILD.md). Use pioarduino 6.2.0.post1 and semantic-version 2.10.0 with Python 3.12; do not substitute standard PlatformIO Core 6.2.0. The pioarduino platform URL is pinned at release 55.03.37 in platformio.ini.
- At the start of this historical handoff, the Cloud build had not yet been run. That pending state was superseded by the successful paired Cloud builds recorded above. Prior Windows/WSL tools, caches and evidence are separate historical material and are not prerequisites for the reproducible Cloud setup.

### Latest firmware evidence: candidate-06 Pro

- X4 Pro BLE experimental BIN: 6,145,936 bytes, SHA-256 22e69b1230a8cffcf00c3f44e2ff3943ba07d3de0b76d22ca6b172c9630227f3.
- Matching ELF: 102,923,492 bytes, SHA-256 73e1130444217ec63939e72b71bdfc98b0503fef053526010649ac573a6dba1e.
- App slot use: 6,145,402 / 6,553,600 bytes (93.8%); RAM 99,164 / 327,680 (30.3%); DIRAM 184,426 / 341,760 (53.96%); IRAM 16,384 / 16,384 (100%).
- The build uses board esp32-s3-devkitc1-n16r8, 16 MiB DIO flash at 80 MHz, 8 MiB OPI PSRAM, unchanged partition table SHA-256 98e02c50532c388d85cc3b7c96d004142dc713b23368d293c881ecdcb419e44e. It was produced from dirty source at commit a813188726288d2efb28e78e099cd5c49eae55aa; its exporter sidecar records source-delta SHA-256 d6340f27a7ce52882404dbb2364c50c9d8687bace54ba2e66f1f173232a5fcc1. It remains experimental, app-only, flash_performed=false and is_for_flashing=false.
- The exact build log and hash, matching ELF, app sidecar, QEMU-only flash image, QEMU report, serial evidence, screenshot, and focused host test record are documented in [docs/validation/S3_NATIVE_FONT_CANDIDATE06_2026-12-02.md](docs/validation/S3_NATIVE_FONT_CANDIDATE06_2026-12-02.md). Candidate-06 runs under <prior-local-archive> do not replace it.

The exact X4 Pro QEMU 0.9.2 X4 Pro machine run passed 18/18 Reader steps. DejaVu Sans TTF loaded and rendered the first page, a next page rendered, and Reader exit returned to RecentBooks. Render totals were 2,247 ms and 1,447 ms; median 1,847 ms, with display refresh dominating. The 64 KiB PSRAM glyph cache logged 13,698 hits, 55 misses/inserts, and no evictions. Stack high-water left 7,624 bytes free from the 16 KiB Reader render stack. The QEMU serial log includes the absent virtual IMU, a minimal settings fixture migration/save failure, and a sample EPUB missing-TOC warning. Reader progress persistence after restart is not claimed.

### Classic result and current implementation boundary

The candidate-06 Classic build attempt stopped during compilation because the earlier local storage was full; it produced no BIN/ELF and did not alter prior Classic pairs. The failure log's hash remains in the historical validation record. The next paired Pro/Classic Cloud builds succeeded as recorded above.

Native TTF discovery/loading now feeds FreeInk FtFont/FontChain into Nooir's EpdFont/GfxRenderer path; layout uses FreeType glyph metrics, the bounded PSRAM cache is active, and the selected TTF completed Pro QEMU first-page and next-page rendering. Existing cpfont support remains. Static OTF was discovered by extension but has not been runtime-verified. Publisher EPUB fonts, native UI fallback, comprehensive font-family/size UX, Dark Mode/Text Darkness, and physical PSRAM allocation remain open. Pro touch drawers remain adapters only until the shared 1.6.8 ReaderSettingsDrawerModel is available; Classic remains touchless.

### Physical validation still required

No physical Pro or Classic was flashed. Before any future firmware write: establish exact model and hardware revision; capture and verify a full stock firmware/partition backup; independently validate a recovery route and external recovery media; confirm device-specific panel, touch/buttons, SDMMC, flash/PSRAM, power/sleep, BLE and USB behavior; then request separate flashing approval. Keep NOOIR_DISABLE_FIRMWARE_FLASHING=1 and NOOIR_EXPERIMENTAL_DEVICE_BUILD=1 enabled. No stable merge, firmware release, or deployment is authorized.

Local-only simulator files with absolute local/WSL paths remain preserved but are excluded from the Cloud branch: tools/simulator-launchers/Build-Simulators-Once.bat and tools/simulator-launchers/build-simulators-ext4.sh. Raw build logs remain on local; the published validation folder contains the firmware sidecar, sanitized serial log, QEMU script and screenshot. They can be reviewed locally through their hashes in the evidence report.

---
## 2026-12-02 — S3 FontChain and bounded font-memory build checkpoint

**Workstream status: ACTIVE.** This checkpoint supersedes the 2026-12-01 note that no firmware build had been attempted for the native-font allocator branch. The reproducible local PlatformIO wrapper is working: PlatformIO Core `6.2.0.post1`, `semantic_version` available, pinned package home under `<prior-local-archive>`, Espressif32 `55.3.37`, Arduino-ESP32 `3.3.7` / ESP-IDF `5.5.2`, esptool `5.1.2`, Xtensa `14.2.0+20251107`. `<separate-legacy-platformio-installation>` remains unchanged at Core `6.1.19`.

### Implementation and validation

- `FreeInkRasterEpdAdapter` now accepts either one `RasterFont` or a style-aware FreeInk `FontChain`. Its callbacks route glyph coverage, metrics, rasterization, kerning and ligatures through Nooir's `EpdFont` interface; the 8-bit FreeInk coverage is converted into the existing 2-bit EPD bitmap format using caller-owned bounded storage. The pinned SDK's `FontChain` and TtfFont implementation are linked in the focused host target. This is renderer-adapter integration, **not** a completed native-font feature: no TTF/OTF discovery, file loader, selection UI, embedded EPUB font path, UI fallback policy, or glyph cache uses it yet. Existing `.cpfont` behavior is unchanged.
- `FreeInkFontMemory` installs a process-wide FreeType allocation callback before any `FtFont` initialization in the S3 display/font setup. Each allocation is bounded by separate PSRAM free/largest-block reserves and a 24 KiB internal-heap reserve; it uses byte-addressable PSRAM first with safe internal fallback, and allocate-copy-free growth so the temporary peak is also checked. It does not touch DMA, framebuffer, stack, or other hardware buffers. Both S3 firmware environments compiled this path. **No FtFont instance has been created at runtime**, so actual allocator placement, fragmentation, and runtime memory use remain unverified.
- Focused host coverage passed **8/8** (FreeInk EPD adapter + S3 memory policy), log `<prior-local-archive>`, SHA-256 `645e85c00880fd905a73da936428069821e9200ce30edb5a9a299676985c18f6`.
- Pro and Classic firmware builds both succeeded with their separate BLE-enabled S3 environments. Each is ESP32-S3 DevKitC-1 N16R8, 16 MiB DIO flash at 80 MHz, 8 MiB OPI PSRAM, unchanged app slot `0x640000` bytes and partition-table SHA-256 `98e02c50532c388d85cc3b7c96d004142dc713b23368d293c881ecdcb419e44e`. Both manifests say app-only, experimental, `flash_performed=false`, `is_for_flashing=false`, and `physical_validation=pending`.

| Device / profile | BIN (bytes, SHA-256) | Matching ELF (bytes, SHA-256) | Build result and static memory |
|---|---|---|---|
| X4 Pro / `nooir167_x4pro_ble_exp` | `6,069,776`; `cadf2693f5f01624dfd54cb5be420a49348c530ee83bb3e45352ebf3d149586b` | `101,676,592`; `698f73fb61d77290137d0a9cd6b10a90683e316fb105a6d377431c1a2c8cd311` | SUCCESS, 8:57; RAM `99,132/327,680` (30.3%); Flash `6,069,230/6,553,600` (92.6%); DIRAM `184,394/341,760` (53.95%); IRAM `16,384/16,384` (100%). |
| X4 Classic / `nooir167_x4classic_ble_exp` | `6,060,144`; `de0f5ec6ec2cc4cdf33fdf4a2e84a1e6abbe55b88fb1a73305625683c0d1db31` | `101,329,096`; `0dcd57f08a3621727cf1a08678c896aa2b65a1800d1a3c6b5e5e8baac5384015` | SUCCESS, 7:58; RAM `98,988/327,680` (30.2%); Flash `6,059,611/6,553,600` (92.5%); DIRAM `183,775/341,760` (53.77%); IRAM `16,384/16,384` (100%). |

The build logs are `<prior-local-archive>` (SHA-256 `223d6aa4ad0a181feb7f2c5e41114a8d5aee417fcf5fbf1ab8e01777052ae0a2`) and `<same local evidence folder>` (SHA-256 `462633a90ebda1ad90fa33804cd37ddb31e54a95ceb8d076a36f55eb1811caba`). Existing warnings include Arduino `FILE_READ`/`FILE_WRITE` macro redefinitions and explicit-`Rect` aggregate initialization; both builds linked successfully. App images use 92.5–92.6% of the app slot. IRAM was already at 100% in the prior BLE checkpoints and remains at 100%; this needs continued attention before adding more code.

The Dec 1 BLE-enabled pairs were re-hashed and remain unchanged: Pro BIN/ELF `83150d07b2d8f78362959564ecfbfcd1bbafb2c0dea1b8342499ddae56397205` / `9289cf5916a1e837d5805a30708965acdd5e365832f283c9a5528d0d3096e8ec`; Classic `10719a315a977788b8a6cd23bf593d4dff8011757ad7d6123bf1e3e1e5247b7c` / `97a207a535b0f17345f253470c29361bd6280ea01c41875d4d4a630aa5ad629d`. New outputs are preserved separately under `<prior-local-archive>`; do not replace the older candidates.

Build-sidecar `source_commit` is `a813188726288d2efb28e78e099cd5c49eae55aa`; the build captured its then-dirty source list and source-delta hash `bd1dc3df7b9bb3a0af2bf69d73896b26fc44ca54b825d3309f391f76894046d5`. This checkpoint's source manifest records the exact post-build source hashes; the build was not produced from a clean committed tree. The only source cleanup after compilation restored four malformed punctuation marks in comments; firmware behavior and generated bytes are unaffected.

### Still open / next work

1. Integrate FreeInk `FtFont`/FontChain instances into the existing SD font registry and reader-font owner lifecycle behind the S3 capability gate. Reuse existing Nooir font-family selection and preserve `.cpfont`; do not introduce a duplicate shared typography model. Add supported static TTF/OTF file handling only after bounded streaming, fallback and cleanup behavior are verified. Publisher EPUB fonts, UI fallback, scalable settings convergence, dark-mode/text-darkness interaction, and glyph caching remain pending.
2. Keep Pro touch work on the device-specific adapter side and wait for the shared 1.6.8 `ReaderSettingsDrawerModel` before wiring drawers, live preview, sliders or actions. Do not create another settings/action model. Classic remains touchless and button-driven.
3. Validate native font cold/warm rendering and internal/PSRAM high-water separately after a real font loader exists. Continue the IRAM budget, BLE/USB MSC/Wi-Fi/SDMMC coordination and sleep-lifecycle review. Do not repeat the previous QEMU/SDL2 runs: these new BINs have not been run in an emulator.

No physical device was flashed. No firmware was released, merged or deployed. Firmware update and recovery safeguards remain enabled; stock backup/recovery and all Pro/Classic physical panel, touch/button, SDMMC, PSRAM, frontlight, BLE/USB, sleep/wake and power behavior remain unverified.

---

## 2026-12-01 — S3 native-font rendering-path checkpoint

**Workstream status: ACTIVE - resumed 2026-12-02.**

The local PlatformIO environment is usable through `<prior-local-archive>`. This wrapper was verified with PlatformIO Core 6.2.0.post1, `semantic_version` available, the pinned local package home, and the ESP32 platform list. `<separate-legacy-platformio-installation>` remains unchanged at Core 6.1.19; builds must use the wrapper and its pinned home. No firmware build was started because the font integration is not yet fully wired to discovery and selection.

A FreeInk RasterFont bridge now enters Nooir’s ordinary EpdFont/GfxRenderer measurement and draw path through runtime glyph, coverage, bitmap, kerning and ligature callbacks. Raster storage is caller-owned and bounded; the adapter itself performs no allocation or I/O. Runtime families can be registered with a point size and removed safely. Focused host validation passed 3/3 in `<prior-local-archive>` (SHA-256 `0122e350880b7bf1ebd06d0b5b9d0b77719be870cf78bb5a4bfa477fcaa31b7c`).

This is rendering-path integration groundwork, not a complete native-font feature: no font file discovery/opening, UI family selection, scalable-size catalogue, EPUB embedded-font loading, UI fallback policy, cache policy, or firmware compilation is verified. Existing cpfont support remains in place. Dark Mode/Text Darkness and single-pass rendering have not been validated with FreeInk glyphs.

The local toolchain, caches, temporary files, logs and all preserved outputs remain on local. Existing BLE-enabled app-only candidates remain unchanged: Pro BIN/ELF SHA-256 `83150d07b2d8f78362959564ecfbfcd1bbafb2c0dea1b8342499ddae56397205` / `9289cf5916a1e837d5805a30708965acdd5e365832f283c9a5528d0d3096e8ec`; Classic BIN/ELF `10719a315a977788b8a6cd23bf593d4dff8011757ad7d6123bf1e3e1e5247b7c` / `97a207a535b0f17345f253470c29361bd6280ea01c41875d4d4a630aa5ad629d`. They were built from the earlier source checkpoint and do not contain these edits.

Pro Reader drawer work remains pending: the shared 1.6.8 `ReaderSettingsDrawerModel` is not present in this checkout; the S3 edge gesture classifier has no rendered drawer, live-page preview, controls, or action wiring. Do not add a second settings model. Classic remains touchless.

The worktree is based on branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127` at `ad853e864122284dd41eec89c78786bf79532d59`, equal to the fetched authorized remote branch before this checkpoint. `codex/local-pre-api-sync-20261201` preserves the prior local history at `f7d49f8acdf4809b62d303642bfa5957880582b2`. The font bridge, S3 font dependency/configuration, focused test, and handoff updates form the reviewed commit. Separate pre-existing USB MSC/watchdog, firmware exporter, host simulator and launcher edits remain local and are not included in that commit.

No new binaries were produced, and no simulator replay or physical test was run. No firmware was flashed; write safeguards remain enabled. Hardware validation, BLE/USB/Wi-Fi/SDMMC coexistence, sleep lifecycle, memory telemetry, update/recovery safety, Pro touch behavior and Classic hardware execution remain open.

> **Current checkpoint — 2026-12-01, ACTIVE.** Preserved BLE-enabled Pro and Classic BIN/ELF pairs remain unchanged. The SDK reliability commit is now backed up on `toshio2011/freeink-sdk` branch `codex/nooir-s3-capability-20261201` at `4d01f71ec5f322987cad4a309684ae2f6f6dc047`; its tree exactly matches local commit `241820166e4cfd120e969ead80e31d70e284c946`. The parent Nooir development branch now pins that exact published SDK commit and user-fork URL; verified backup commit b05ba2f111c1c366b9c1a93b217ce1b6beed45e4 (https://github.com/toshio2011/folio-nooir/commit/b05ba2f111c1c366b9c1a93b217ce1b6beed45e4) has the reviewed local source tree 6c8fdfd963826916b25216ee89c1ef22ff2bd3f3. A focused `.cpfont` glyph-bitmap allocator now uses PSRAM for caches at least 8 KiB when both 64 KiB free and 16 KiB largest-block reserves remain, with the existing internal admission path as fallback. Its pure policy tests passed 2/2; the ESP32 allocator path has not yet been firmware-compiled. The local PlatformIO launcher still lacks `semantic_version`, and the cache-assisted Core 6.1.19 does not match the prior build identity 6.2.0.post1, so no firmware build was attempted. No physical device was flashed.

> **Previous checkpoint — 2026-12-01, ACTIVE.** The BLE-enabled BIN/ELF pairs, bounded PixelCache/XTC policy, USB/BLE source contracts, and toolchain status recorded in the previous current checkpoint remain valid as historical evidence. This later checkpoint adds the cpfont bitmap cache policy and resolves the SDK remote backup status.

> **Historical checkpoint — 2026-12-01, BLE-disabled baseline.** Native Windows PlatformIO produced baseline Pro and Classic app-only pairs before the later BLE-enabled candidates. The SDK Nearby ESP-NOW policy and BLE keyboard host checks were recorded after those baseline builds. This paragraph preserves that earlier checkpoint only; the current BLE-enabled pair and subsequent memory/USB updates are recorded at the top of this handoff.

> Artifact checkpoint (2026-11-24; historical): the preserved Pro and Classic v1.6.7 BIN/ELF pairs passed their recorded build checks. The exact Pro pair passed 27/27 and 30/30 Reader checks in native eink-qemu; the Classic SDL2 host build and scripted Reader run passed. These results apply to the earlier artifact source checkpoint, not to the later feature-parity changes now in this branch.
>
> Earlier Pro compile (2026-11-25): five incomplete-type errors in HalStorage::StorageLock were fixed by moving the USB methods after the complete nested class definition; method bodies and lock behavior were unchanged.
>
> Historical failed Pro and Classic builds (2026-11-25; superseded by 2026-12-01 native builds): both failed at missing SdCardFontSystem::releaseForStorage and MappedInputManager::consumePowerGesture calls in UsbDriveActivity. No new BIN/ELF was produced. The preserved pairs and all local evidence remain unchanged; no physical device was flashed.

Updated: 2026-12-01

**Workstream status: ACTIVE — S3 feature-parity and integration work resumed 2026-12-01.** The 2026-11-25 USB API compile blocker is superseded by the successful native Windows Pro/Classic baseline builds recorded below. The new Nearby transport work is later than those builds and is not included in either firmware image. No physical device was flashed, and nothing was merged, released, or deployed.

The last artifact-backed software checkpoint was the Classic SDL2 host replay plus the exact-build Pro native eink-qemu Reader replay (30/30 checks in run03; run01 was 27/27). Those runs belong to the preserved earlier artifacts. Physical compatibility, Pro deep sleep/wake, Classic firmware execution, physical touch/swipe, and safe recovery remain open. See the 2026-11-25 closing checkpoint at the end of this file.

## Scope and safety

This isolated source tree is based on the official Folio Nooir `1.6.6` source tag. It adds separate experimental ESP32-S3 build identities and device profiles for X4 Pro and X4 Classic. The original C3 profile and v1.6.6 application sources remain represented by the archived source snapshot. No changes were made to the physical v1.6.7 workspace, BLE project, or browser emulator.

No physical Pro or Classic was flashed. No bootloader, eFuse, security setting, or physical partition was changed. The two S3 outputs are app-only experiments and remain explicitly marked `EXPERIMENTAL-NOT-FOR-FLASHING`; they have not been released or published. The full-flash image below is only for eink-qemu and is explicitly **NOT FOR PHYSICAL FLASHING**.

The official source archive is preserved at `.provenance/folio-nooir-1.6.6-source.zip` (SHA-256 `caa9ec28400ce4cb87178b47f74d5dff8744221d52081556ba9b9e8420d1b9f4`), from commit `b6d428a3187afc25d434fcb475e9ab436099c1ba`. The official release page is [Folio Nooir v1.6.6](https://github.com/toshio2011/folio-nooir/releases/tag/1.6.6). No official release `.bin` asset is present in this isolated `artifacts/` directory; do not treat the C3 intermediate described below as that release asset.

The ambiguous `artifacts/firmware.bin` was verified as a generated C3 `gh_release` intermediate, not an official release asset and not an S3 image. It was renamed in place, without changing its bytes, to:

- `artifacts/QUARANTINED-Folio-Nooir-v1.6.6-C3-gh_release-intermediate-NOT-OFFICIAL-RELEASE-NOT-FOR-S3-NOT-FOR-FLASH.bin`
- Size: `6,082,400` bytes
- SHA-256: `5e05dfc31001aa27cf635f795c77b3447f1bfab70713ad522c850b6a64d6147e`
- Classification sidecar: same filename plus `.manifest.json`

The generic filename no longer exists. The quarantined bytes are preserved; this source tree does not currently contain a separate `.pio/build/gh_release/firmware.bin` copy.

## Source, SDK, and partition identity

- Official source: tag `1.6.6`, commit `b6d428a3187afc25d434fcb475e9ab436099c1ba`.
- Base C3 FreeInk SDK: `7bd6aebe9b40198d7dddf455400cee9225430726`.
- S3 FreeInk SDK: `5e94fe7480f019c89fbf691aef87523eb1b46704`, kept separately under `freeink-sdk-s3/`.
- `partitions.csv` remains byte-identical to v1.6.6; SHA-256 `98e02c50532c388d85cc3b7c96d004142dc713b23368d293c881ecdcb419e44e`.
- Both OTA app slots remain `0x640000` bytes. App0 begins at `0x10000`; app1 begins at `0x650000`.
- `PORT_SOURCE_DELTA.json` compares current source files with the archived official source. It excludes build-generated outputs, diagnostics, binaries, and the separately inventoried SDK snapshots.

## Build identities and preserved artifacts

Windows experimental firmware builds used PlatformIO Core `6.1.19`, Espressif32 platform `55.3.37`, Arduino-ESP32 `3.3.7` / ESP-IDF `5.5.2`, esptool `5.1.2`, and Xtensa toolchain `14.2.0+20251107`.

Both S3 profiles target the ESP32-S3 DevKitC-1 N16R8 definition: 16 MiB flash, DIO flash mode, and 8 MiB OPI PSRAM (`dio_opi`). The existing v1.6.6 partition table is retained. BLE and USB mass storage are disabled. `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1` hides OTA and SD-update menu/recovery routes and makes `OtaUpdater::checkForUpdate()` / `installUpdate()` return `NO_UPDATE`; `NOOIR_DISABLE_FIRMWARE_FLASHING=1` separately blocks SD `FirmwareFlasher` validation and write APIs. These protections are detailed in the latest safety audit below. The PlatformIO upload guard rejects hardware-writing targets for these profiles.

| Output | Profile / role | Size | SHA-256 |
|---|---|---:|---|
| `artifacts/Folio-Nooir-v1.6.6-X4PRO-EXPERIMENTAL-NOT-FOR-FLASHING.bin` | `x4pro`, ESP32-S3 application only | 5,671,248 bytes | `7e4ac1c63a24005383a7ebf2a63fd988a96bbb1bd421c990c334e5466e800494` |
| `artifacts/Folio-Nooir-v1.6.6-X4CLASSIC-EXPERIMENTAL-NOT-FOR-FLASHING.bin` | `x4classic`, ESP32-S3 application only | 5,676,432 bytes | `3309e364639d53ffe1602befb6b2c9fc62e66d088e0bc383833e2cf0c55f804a` |
| `artifacts/QUARANTINED-Folio-Nooir-v1.6.6-C3-gh_release-intermediate-NOT-OFFICIAL-RELEASE-NOT-FOR-S3-NOT-FOR-FLASH.bin` | generated original C3 `gh_release` intermediate; quarantined | 6,082,400 bytes | `5e05dfc31001aa27cf635f795c77b3447f1bfab70713ad522c850b6a64d6147e` |

Each S3 image fits the unchanged `6,553,600`-byte app slot. Their adjacent JSON manifests record target, app-only role, size, hash, `flash_performed: false`, `is_for_flashing: false`, and `physical_validation: pending`. These images are preserved unchanged.

## Automated artifact checks

On 2026-11-06, `py -3 test/python/test_firmware_artifacts.py -v` passed all five checks:

- Both targets retain the original app-slot bound.
- Exported images are target-marked, app-only, and never overwrite an existing artifact.
- The upload guard permits builds and preserves the C3 behavior.
- The upload guard blocks hardware-writing targets for experimental profiles.
- Wrong-target and unsafe artifact metadata are rejected.
## X4 Pro eink-qemu diagnosis

The investigation used official eink-qemu `0.9.2` artifacts, checksum manifest SHA-256 `099feabb7808c5861e54e1d9d0e116c269ba2edf94fb1a1bf903ad295164d501`. The Windows CLI archive SHA-256 is `d1a0dc3c6a3b02af8e197979018a3aa153bb1825082807c244f5acd464571295`; the Xtensa softmmu archive SHA-256 is `dd64bacb45359cacb790822695d68883e53e4172ea63b3a5713d58bc25774e52`. The release source is [eink-qemu](https://github.com/serialx/eink-qemu/releases).

Use the `x4pro` machine (`x4pro,panel=uc8279-68` in the captured runs). Two boot compositions were compared:

1. App-only image supplied to eink-qemu, using its default virtual bootloader and partitions.
2. A 16 MiB virtual flash composed from the matching Pro build directory, using that build's bootloader, partition table, and application.

The emulator-only full-flash image is preserved at `diagnostics/eink-qemu-0.9.2/Folio-Nooir-v1.6.6-X4PRO-EMU-ONLY-NOT-FOR-PHYSICAL-FLASH-16MiB.bin`. It is 16,777,216 bytes with SHA-256 `26ae6518b77cf8c268679f64fd40754212fb1cb6f84f3cc838223f5e18eb39cd`. The app bytes at `0x10000` were compared against the preserved Pro app image and match exactly. Composition used bootloader at `0x0`, partition table at `0x8000`, and app0 at `0x10000` (app1 remains at `0x650000`). The reproducible command form is:

```powershell
eink-qemu flash .pio/build/x4pro diagnostics/eink-qemu-0.9.2/Folio-Nooir-v1.6.6-X4PRO-EMU-ONLY-NOT-FOR-PHYSICAL-FLASH-16MiB.bin --machine x4pro
```

That command composes a virtual flash for QEMU. The output filename and metadata explicitly prohibit physical flashing. Do not pass it to esptool or a device installer.

Both compositions were run headlessly on `x4pro`, with UART0 and USB console captures. Both remained blank; the 480x800 screenshot SHA-256 is `701199968b22a20c1cc68b494543684e73ed1d4d850e2e6b019a9cf528d0857e`, and eink-qemu reported zero panel refreshes. The extended full-flash run lasted 120 guest seconds. Its preserved evidence is in `diagnostics/eink-qemu-0.9.2/pro-full-flash-extended-04/`:

- `log.txt` SHA-256 `4c5088db0c3e63e6a266d39fc7db50f3f742df6c5d39595c1fdacd9b2eeca0b6`
- `console.jsonl` SHA-256 `c6591427d291abf335f5047a75310925f2cfebbdb7e4b35a4ecd87f3d356a0ea`
- `run.jsonl` SHA-256 `6b037bfe290d791e89ab1e1dc825a5afe019bf172301990bd578548c3156baf5`

The console shows ROM startup (`ESP-ROM:esp32s3-20210327`, `rst:0x1 (POWERON),boot:0x4 (SPI_FLASH_BOOT)`) and no Nooir/ESP-IDF application log lines, panic, Guru Meditation, or reset. Captured CPU PCs entered the ESP32-S3 flash-mapped application address range, so application code execution after ROM/bootloader is verified. The register snapshot at 120 seconds has `PC=0x4037a265`, `EPC1=0x4223c974`, `EPC4=0x4037b30e`, `EXCCAUSE=4`, and `EXCVADDR=0`; `EXCCAUSE=4` is the level-1 interrupt path and is not itself a panic.

A WSL rebuild of the same Pro source/config was used for a provisional symbol map. Its key `platformio.ini`, `src/main.cpp`, and device/firmware identity headers matched this worktree byte-for-byte, but the rebuilt app was 5,671,104 bytes with SHA-256 `aaeb1d9d5cdd694b6050c10f9b7497496802dfcca18821b6cb66cc764e263bf7`, 144 bytes shorter than the preserved Pro app. Its ELF mapped the 20–40 second PCs into ESP-IDF `s_test_psram` and the 120-second PC into the FreeRTOS idle hook. Because that rebuild is not byte-identical to the app in the QEMU flash, the symbol attribution and PSRAM-test completion are indicative, not exact-build proof.

### Staged Pro boot status

| Milestone | Result | Evidence / limit |
|---|---|---|
| 1. Bootloader reaches Nooir app | **Confirmed** | Captured PCs entered the S3 flash-mapped app range; full-flash app bytes match the preserved app at `0x10000`. |
| 2. Nooir startup logs | **Not observed** | UART0 and USB captures show ROM only. This is the first failed observable milestone; no panic explains it. |
| 3. PSRAM initializes | **Not fully verified** | Provisional ELF map shows execution in the ESP-IDF PSRAM test and later idle, but the ELF is not an exact match to the preserved app. |
| 4. Runtime profile says X4 Pro | **Not observed** | No Nooir `Hardware detect: X4 Pro` log. |
| 5. Display initializes / Home renders | **Not reached** | Blank 480x800 output and zero panel refreshes. |
| 6. Virtual SD mounts through SDMMC | **Not confirmed** | QEMU reports SDMMC/DWC accesses and `Slocal Optional CMD52 not implemented` / `Slocal Optional CMD5 not implemented`; there is no mount-success log. |
| 7. Library and EPUB reading | **Not reached** | No Home or library. |
| 8. Reader exit and progress persistence | **Not reached** | No reader session. |

The first failed observable milestone is Nooir startup logging, after confirmed execution in the app address range. The exact first blocking call remains unknown. `src/main.cpp` calls `Storage.begin()` before display setup, so the SDMMC activity is a plausible place to instrument next, but the QEMU messages do not prove that SD initialization is the cause. Display initialization is not established as the cause. The Nooir board-detection log and hardware initialization are also unverified. Do not infer Pro Home/Reader compatibility from this boot.

## X4 Classic Linux/WSL SDL2 simulator

The Windows host initially lacked `sdl2-config`; the Classic simulator was built and run in an existing Ubuntu 24.04.4 WSL environment with SDL2 `2.30.0` and PlatformIO Core `6.1.19`. The application source was kept shared; simulator-only platform compatibility shims were added under `scripts/simulator_*_compat.py` and `simulator_compat/`. They cover host GPIO, clock, storage, heap, network, PNG/string/system/Wi-Fi APIs. The Classic profile reports touch disabled. No app workaround was added for the missing Windows SDL2 tool.

`simulator_x4classic` compiled successfully. A native SDL run used a folder-backed virtual SD directory containing a generated 24-paragraph EPUB. The simulator BMP captures and runtime log are preserved under `diagnostics/eink-qemu-0.9.2/`:

- Runtime log: `classic-simulator-multipage-run.log`, SHA-256 `6fa86af701634ed6862da44219b6d7c2abdedad356b7cf5cff002be1cb3a04bf`
- Sample EPUB: `classic-simulator-multipage-sample.epub`, SHA-256 `c8e8de68968636258d0417b2ca059ec993f88f4c1d6d82779f91dca2cfbb68bc`
- Home: `classic-simulator-multipage-home.bmp`, SHA-256 `db3953f07f2970264c3ae866a324e555bb57c62d0e51871f8afb962c7ee8c911`
- Library: `classic-simulator-multipage-library.bmp`, SHA-256 `16fe87bc1173b44e723f26413bf1db0d14d474b1e7925094df038ac69effc3cb`
- Reader page 0: `classic-simulator-multipage-reader-page0.bmp`, SHA-256 `681e17e852ccfe02e7f68faa38f0c1e4504894c1c82d64dd94e8482d6e3701fd`
- Reader page 1: `classic-simulator-multipage-reader-page1.bmp`, SHA-256 `3db4f98dfb1ed3c0b1158b99b30bed310bd7ef8e234f93b34192d9d0c2584eca`
- After exit: `classic-simulator-multipage-after-exit.bmp`, SHA-256 `87442aa57a4517b293da2c4cf890f4aa8a8dd74c9694bc1c6cc801cf3a46de61`

The run log records `Hardware detect: X4 Classic`, `Display initialized`, Boot → RecentBooks → FolioLibrary → Reader → EpubReader, a page turn from page 0 to page 1, progress saves (10% to 20%), and reader-exit saves for recent/book state/reading statistics. The input sequence used `RIGHT` to change the shelf tab, `LEFT` to select Library, `CONFIRM` to open the EPUB, `DOWN` to turn a page, and `BACK` to exit. No touch events were sent; Classic capability is touch-disabled in the simulator profile. Storage was a host folder, not a real SDMMC bus. This proves the native UI/library/reader flow only for the simulator profile; it does not validate physical Classic storage, panel, PSRAM, or GPIO.

## Reference implementations and remaining device-specific gaps

CrossPoint provides an S3 N16R8 / `dio_opi` build reference and a Classic simulator profile; see [CrossPoint platformio.ini](https://github.com/crosspoint-reader/crosspoint-reader/blob/develop/platformio.ini). CrossInk and the pinned S3 SDK provide the X4 Pro/Classic board, pin, display, touch, and SDMMC references; see [CrossInk](https://github.com/uxjulia/CrossInk) and `freeink-sdk-s3/docs/xteink-x4pro-support.md` / `xteink-x4c-support.md`.

Remaining gaps are physical validation of the Pro and Classic board revisions, actual PSRAM training, SDMMC/card power and mounting, panel/controller variant and orientation, key GPIOs, Pro GT911 touch, power/sleep/wake behavior, battery/RTC, and frontlight. The current Nooir firmware build profiles keep frontlight support disabled. eink-qemu's Pro panel and peripheral model do not replace those hardware checks. The Pro native application simulator has not established Pro Home or Reader behavior.

## Physical-flashing prerequisites

Physical flashing was not authorized or attempted. Before any future device-writing work, require a separate explicit authorization, verified retail model/board/panel identity, a read-only record of current boot/security/eFuse state, a tested recovery method and known-good backup of the existing firmware and user data, and a model-matched bootloader/partition/app composition validated against the device's existing layout. Then validate PSRAM, display, input, touch (Pro), and SDMMC on the physical target in a separately approved session. None of those prerequisites is established by this handover; the preserved S3 binaries and QEMU full-flash image remain non-flashing experiments.

No commit, push, merge, release, deployment, or physical flash was performed.


## 2026-11-10 local migration and stop handover

### Scope and stop status

The combined migration-validation prompt was accidental. This handover remains focused on the experimental v1.6.6 X4 Pro / X4 Classic ESP32-S3 port. No X4 build, test, emulator, simulator, flash, release, or Git operation was run in this stop turn. The earlier Pro boot failure predates the local migration; it is not a migration regression without comparative evidence.

At the 2026-11-10 stop checkpoint, the separate v1.6.7 page-aware C3 validation build had exited successfully and the process scan found no build, simulator, emulator, or local web server running. The 2026-11-11 X4 Classic simulator run described below completed later and is now stopped. The Windows SDL2/browser preview was not started. No physical device was flashed; no bootloader, eFuse, security, or partition data on real hardware was changed. No commit, push, merge, release, publish, or deploy was made.

Tomorrow, resume only from `<prior local archive>`. Keep all Nooir sources, build outputs, caches, logs, and temporary files on local. Do not recreate or rely on the deleted C: workspace. The protected migration archive must otherwise remain unchanged; this handover is the requested update to the X4 port notes.

### local paths, migration integrity, and Git state

- Isolated X4 Pro / Classic source: `<prior local archive>`.
- Migrated primary tree: `<prior local archive root>`.
- Protected migration archive: `<prior local archive>`.
- Migration log: `<prior local archive>`.
- No `.git` metadata exists in the isolated S3 source directory. Git resolves to the parent local repository, branch `codex/folio-nooir`, HEAD `b846e1550d18fe4e48014fcfec54b35e9da1ab57`. Do not attribute this parent commit to the isolated v1.6.6 port. The parent tree already had tracked edits in `lib/I18n/translations/english.yaml`, `src/CrossPointSettings.cpp/.h`, `src/SettingsList.h`, `src/activities/settings/StatusBarSettingsActivity.cpp`, and `src/components/themes/BaseTheme.cpp`; it also reports `logs/`, the migration archive, its log, and `e_blepa_1106/` as untracked. This session made no Git changes.
- The migration copy log records 223,614 files, zero failed files, and one failed directory. The errors were limited to inaccessible `.venv-platformio` symlink entries (`bin/python*` and `lib64`); do not repair the protected archive. The active local Python environment and PlatformIO Core are available at `<prior local archive>` and `<prior local archive>` (PlatformIO Core 6.1.19).
- A separate active local venv was used for the accidental 1.6.7 build, but Python’s base runtime was under `<prior user-home path>`. This is not the deleted workspace, but it is a C: runtime dependency to assess before claiming fully self-contained tooling. Do not change global tools today.

### Preserved X4 port artifacts and evidence

The source is the official Folio Nooir v1.6.6 archive/commit recorded above. `PORT_SOURCE_DELTA.json` reports 21 changed and 17 added files, with zero missing files; the original C3 definition remains separate. Existing Pro and Classic application binaries remain app-only experimental files, unchanged and not for flashing:

- Pro: `artifacts/Folio-Nooir-v1.6.6-X4PRO-EXPERIMENTAL-NOT-FOR-FLASHING.bin`, 5,671,248 bytes, SHA-256 `7e4ac1c63a24005383a7ebf2a63fd988a96bbb1bd421c990c334e5466e800494`.
- Classic: `artifacts/Folio-Nooir-v1.6.6-X4CLASSIC-EXPERIMENTAL-NOT-FOR-FLASHING.bin`, 5,676,432 bytes, SHA-256 `3309e364639d53ffe1602befb6b2c9fc62e66d088e0bc383833e2cf0c55f804a`.
- The ambiguous original C3 intermediate remains quarantined under `artifacts/QUARANTINED-Folio-Nooir-v1.6.6-C3-gh_release-intermediate-NOT-OFFICIAL-RELEASE-NOT-FOR-S3-NOT-FOR-FLASH.bin`, 6,082,400 bytes, SHA-256 `5e05dfc31001aa27cf635f795c77b3447f1bfab70713ad522c850b6a64d6147e`. It is not the official v1.6.6 release image.
- Pro QEMU-only full virtual flash remains at `diagnostics/eink-qemu-0.9.2/Folio-Nooir-v1.6.6-X4PRO-EMU-ONLY-NOT-FOR-PHYSICAL-FLASH-16MiB.bin`, 16,777,216 bytes, SHA-256 `26ae6518b77cf8c268679f64fd40754212fb1cb6f84f3cc838223f5e18eb39cd`. Its bootloader, partition table, and app offsets are 0x0, 0x8000, and 0x10000 respectively. It is strictly for the emulator and must never be passed to an actual device tool.
- Existing artifact safety checks passed 5/5. These are the prior recorded results; no X4 tests were rerun during migration validation.

### Pro and Classic status at the stop point

The X4 Pro diagnosis remains exactly as documented in the earlier section: eink-qemu 0.9.2, machine `x4pro` / panel `uc8279-68`, app-only and correctly composed full virtual flash both show ROM startup and a blank panel. The application flash-mapped address range is reached. The first failed observable milestone is Nooir startup logs; no panic or reset was recorded. PSRAM symbol attribution is provisional because the reference rebuild differs from the preserved application by 144 bytes. No X4 Pro Home, display initialization, SD mount, Library, or Reader milestone is verified. The cause remains unknown; display initialization has not been established as the cause.

Classic has prior Linux/WSL SDL2 simulator evidence: Ubuntu 24.04.4, SDL2 2.30.0, and PlatformIO 6.1.19; Home, Library, EPUB opening/page turn, reader exit, and progress save completed using folder-backed virtual SD. Touch was disabled and no touch event was used. This does not validate physical SDMMC, panel, PSRAM, GPIO, or power behavior. During the combined migration-validation session, `wsl --list` / `wsl --status` returned `WSL/E_ACCESSDENIED`; no WSL state was changed. Tomorrow, confirm the local native simulator toolchain and run the Classic simulator independently if the authorized environment is available.

The extended Pro console SHA-256 was re-verified on 2026-11-11 against the file in this diagnostics directory; the handoff typo is corrected and the JSON value already matched the file.

### Accidental 1.6.7 build record for its dedicated session

During the combined prompt, a fresh build was run from `<prior local archive>`, profile `gh_release_spiarray_ble_epub_pageaware_20261106_01`, with local PlatformIO core/cache, local temporary directory, and a new output name. Build identity was forced to `1.6.7+unknown` so it would not inherit the unrelated parent Git hash. The first attempt stalled after a Windows cp1252 Unicode output exception and was stopped. The UTF-8 captured retry completed successfully in 1,494.45 seconds (24m54s); no upload target was run.

New, separate validation outputs (preserve; do not treat as release or flash images):

- `<prior local archive>`, 6,106,512 bytes, SHA-256 `79D60934C7FB0AB2EFED831A3B7BF4419E060C85026A01302414E76606B838A1`.
- `<prior local archive>`, 87,614,728 bytes, SHA-256 `942A79AB4C41AAD414E3C2D02E6A50D1354DE01EA8DBDE2823EED45F343591C7`.
- Captured build logs: `<prior local archive>` and `pio-build-attempt-02.stderr.log`; temporary files are under `<prior local archive>`. The earlier interrupted attempt may have left incremental files under the active project’s `.pio` directory; preserve them.

Build hooks regenerated ten source-manifest files and removed two generated profile sdkconfig files. Those 12 files were restored from the verified archived project copy. The active and archived v1.6.7 source each then matched all 3,796 source-manifest entries with zero missing or mismatching files. The prior preserved experimental BIN/ELF and control BIN/ELF hashes were unchanged. The fresh build’s source generators produced the compiled image before the source files were restored; its output is retained for the dedicated 1.6.7 session to assess. The final disk-space observation was 57,294,573,568 bytes free on C: and 246,303,178,752 bytes free on local. Do not attribute the observed C: usage change without evidence.

### Tomorrow’s X4-only checklist

1. Recheck the isolated source inventory, current `PORT_SOURCE_DELTA.json`, Pro/Classic BIN hashes, partition table, separate device definitions, and the quarantined C3 intermediate.
2. Establish a working S3 toolchain rooted on local; confirm dependencies and temporary outputs do not use the deleted C: workspace.
3. Independently validate the Classic SDL2 native simulator, including input mapping, touch-disabled behavior, virtual storage, and framebuffer output.
4. Reproduce the Pro serial boot with detailed eink-qemu logs on `x4pro`, first app-only/default composition and then a full virtual flash composed from the matching build’s bootloader, partition table, and app at verified offsets.
5. Record the exact last successful and first failed boot milestones. The known first failure is Nooir startup logging, and it predates migration; do not claim a migration regression without evidence.
6. Keep every full-flash image clearly marked emulator-only. Do not flash Pro or Classic, change eFuse/security/bootloader/partition data, publish firmware, or perform Git operations.
## 2026-11-11 X4-focused resume and verification

### Source integrity, build outputs, and Git

- Work continued only in <prior local archive>. All 38 source-delta entries, including today’s compatibility handoff, match their recorded SHA-256 values; 0 mismatches. The official v1.6.6 source identity, C3 profile, S3 Pro/Classic profiles, and partition table remain unchanged.
- The preserved Pro, Classic, quarantined C3 intermediate, emulator-only Pro full flash, and partitions.csv hashes were rechecked and match the earlier manifest. No S3 firmware build or export was run today.
- The Classic native executable is a host simulator output, not ESP32 firmware: .pio/build/simulator_x4classic/program, 15,092,112 bytes, SHA-256 3cb2f787d85be6248cacbfeb3f189fa41ca21946e32a40bec263017698a6e445.
- First native build attempt used one job and was stopped with Ctrl+C after partial compilation. Its log remains at <prior local archive>; status is in build-attempt-01.status. The four-job run completed successfully in 1,529.16 seconds. The successful log and exit status are build-attempt-02-parallel.log and build-attempt-02.exit. PlatformIO re-scanned and recompiled simulator objects during the retry. It emitted non-fatal warnings for date formatting, a nonnull string call, and explicit Rect construction; no source change was made to silence them.
- Pre-build hooks regenerated nine generated HTML headers: ClippingsPageHtml, FilesPageHtml, FontsPageHtml, HomePageHtml, LibraryPageHtml, SettingsPageHtml, StatsPageHtml, ToDoPageHtml, and js/jszip_minJs (all .generated.h). They are intentionally excluded from PORT_SOURCE_DELTA.json’s source comparison. No active source, simulator-compatibility script, or PlatformIO configuration refers to the retired C: workspace. Eight generated Arabic-font headers retain old C: command strings as comments; archived QEMU logs also retain their original C: command lines. These are metadata/history, not active build dependencies.
- WSL Ubuntu 24.04.4, Python 3.12.3, SDL2 2.30.0, g++ 13.3.0, and PlatformIO 6.1.19 were used. The existing PlatformIO launcher remains in WSL’s system environment; its new Core/packages/cache were directed to <prior local archive>. Temporary compiler files and run logs are under <prior local archive>. Emscripten (emcc) is not installed.
- A read-only Git check confirmed the isolated port folder has no .git; Git resolves to parent <prior local archive root>, branch codex/folio-nooir, HEAD b846e1550d18fe4e48014fcfec54b35e9da1ab57. The parent has the existing edits/untracked migration state listed above in the 2026-11-10 section. Today’s local PlatformIO Core directory and validation outputs are untracked under that parent. Nothing was staged or committed.

### X4 Classic native simulator result

The local build used simulator_x4classic and the pinned host simulator library. It compiled Nooir application sources for Linux/WSL and ran with SDL’s dummy video driver. The fresh virtual SD folder was <prior local archive>; it contained the preserved sample EPUB (1,243 bytes, SHA-256 c8e8de68968636258d0417b2ca059ec993f88f4c1d6d82779f91dca2cfbb68bc). The scripted input was RIGHT, LEFT, ENTER, DOWN, ESCAPE, then QUIT; no touch input was sent.

Confirmed in the new log: Hardware detect: X4 Classic, display initialization, RecentBooks → FolioLibrary → Reader → EpubReader, page 0 render/save, page 1 render/save, reader exit saves for recent/book state/reading statistics, and return to RecentBooks. The simulator wrote the expected progress/book-state/statistics files to the virtual card. Initial “open failed” lines are cache-miss probes on the empty card; the cache files were subsequently created and the run exited successfully.

| Capture | SHA-256 |
|---|---|
| Home screen (Finished shelf selected by the first key) | 075261a1acab5c0232bbe3bf4f13333936d93497f11dc33cc12ce867872c136e |
| Library | b365864df890baf57ec47b9611d86353d49a4cab86a6f421c30b0c0d7bece060 |
| Reader page 0 | 681e17e852ccfe02e7f68faa38f0c1e4504894c1c82d64dd94e8482d6e3701fd |
| Reader page 1 | 3db4f98dfb1ed3c0b1158b99b30bed310bd7ef8e234f93b34192d9d0c2584eca |
| After exit | 87442aa57a4517b293da2c4cf890f4aa8a8dd74c9694bc1c6cc801cf3a46de61 |

All captures are 480x800 BMPs. Runtime log SHA-256 is 562ec89ace26042898ed691406e4870ced1a3cc40bfd5a2689bf535ca982d4d2. The new run proves the host simulator flow from local, not Classic SDMMC, PSRAM, panel controller, physical key GPIO, power, BLE, RTC, battery, or real e-paper behavior.

### X4 Pro boot diagnosis refinement

- The prior tests used x4pro,panel=uc8279-68. App-only/default and matching full virtual flash both failed to render Nooir Home.
- Captures were reviewed by QEMU serial route. ARDUINO_USB_MODE=1 and ARDUINO_USB_CDC_ON_BOOT=1 mean Arduino Serial selects the hardware USB Serial/JTAG CDC route. The 25-second app-only run and 20-second full-flash CPU-state run captured that route; each shows ROM startup but no Nooir application log. Longer 60/120-second captures wired to UART0 are not the application’s primary Serial route, so UART0 silence alone is not conclusive.
- ROM evidence is ESP-ROM:esp32s3-20210327, power-on reset and SPI flash boot, ending at entry 0x403c8898. QEMU CPU snapshots enter the flash-mapped application range (0x42185479, 0x421854d2). The 120-second UART0 trace ends at PC=0x4037a265, EXCCAUSE=0x4, EXCVADDR=0x0; this is not a panic signature. No Guru Meditation, panic, reset loop, or panel refresh was recorded. The 480x800 panel image remained blank.
- QEMU reports Slocal Optional CMD52 not implemented and Slocal Optional CMD5 not implemented in the extended run. These are emulator/card-model diagnostics, not Nooir serial logs and not proof of a mount failure.
- Source order in src/main.cpp is BoardConfig::holdPowerRails(), serial setup, HalSystem::begin(), GPIO/power/tilt/clock setup, device identity log, Storage.begin(), then settings and display setup. Thus the SDMMC traffic makes storage startup the strongest next breakpoint area, because it is before display initialization; it does not prove the guest is stuck there. Board identity is compile-time selected by the Pro profile, but its Nooir log was not captured.
- The existing PSRAM function-symbol mapping remains provisional: the rebuilt ELF’s app is 144 bytes shorter than the preserved Pro binary. PSRAM initialization is not yet proven against an exact ELF.
- Last confirmed stage: guest execution reached the flash-mapped app; QEMU also observed SD command traffic in the long full-flash run. First failed observable stage: expected Nooir startup logging on the USB Serial/JTAG route. Exact blocking function remains unknown. Display initialization/Home/Reader and successful SD mount remain unverified. This failure predates the local migration; no migration regression is established.

### Web Emulator handoff

A separate, copy-ready compatibility note is docs/WEB_EMULATOR_S3_COMPATIBILITY_HANDOFF_2026-11-11.md. It recommends a host-HAL browser path for Classic, a separate Pro touch/Home mode, and genuine S3 guest execution through eink-qemu for Pro after the startup block is localized. It specifies which controls/peripherals are simulated, what can be shared safely, the current Classic QEMU gap, and the limits of Espressif’s general S3 emulator. No Web Emulator files were changed.

### Remaining hardware gaps and safety

No Pro or Classic was physically flashed or tested. The app-only S3 images still fit the inherited 6,553,600-byte app slot, but the retail X4 S3 partition/bootloader layout and exact board/panel revision have not been validated against a device. S3 PSRAM training, SDMMC card power/mount, panel/controller and orientation, physical keys, Pro GT911/Home, power/sleep, battery/RTC, BLE and frontlight remain hardware questions.

Any future device-writing session still requires a separate explicit authorization, retail model/board/panel confirmation, read-only existing flash/partition/security/eFuse inventory, a verified full backup and recovery route, and a model-matched app/partition plan validated against that unit. Do not modify a real bootloader, eFuse/security state or partition data. All S3 binaries remain experimental and not for flashing; the 16 MiB QEMU flash is EMULATOR ONLY — NOT FOR PHYSICAL FLASHING. No Git write operation, release, publish, physical flash or Web Emulator change was performed today.

Tomorrow’s next engineering action: build the Pro app and matching ELF from this local source with dedicated local PlatformIO/core/temp outputs, then use x4pro QEMU/GDB breakpoints through setup, Storage.begin() and display setup while capturing USB Serial/JTAG and UART0. Preserve Classic simulator success as a separate host-only result; begin Classic guest-emulation work only after a dedicated board model exists.


## 2026-11-11 later resume â€” Pro export evidence and paired-output status

This section supersedes the earlier same-day statement that no S3 firmware build or export had run. A later local diagnostic record now proves successful Pro-only firmware builds. It does not complete the requested Pro/Classic matched-output set.

- Build record: diagnostics/s3-revalidation-20261111/pio-x4pro-rebuild.log, SHA-256 A553D0EDDDEA3859F8363F744EEC322B122F324236193B0660EB34E03651F4A9; matching exit file pio-x4pro-rebuild.exit contains 0. The log records two successful x4pro environment runs and app-only exports. It identifies the target as board esp32-s3-devkitc1-n16r8 on the pinned pioarduino ESP32-S3 platform.
- Two separately named exports are present: artifacts/Folio-Nooir-v1.6.6-X4PRO-EXPERIMENTAL-NOT-FOR-FLASHING-2.bin and ...-3.bin. Each is 5,671,104 bytes, SHA-256 5C261706D52D35B73879CA65918FB012F36AA65DCDF44B24D8F51251D9B011DC. Their separate manifests identify X4PRO, ESP32-S3 app-only, 6,553,600-byte app slot, and physical validation pending. These are fresh Pro BIN exports; they are not release or flash images.
- The current .pio/build/x4pro/firmware.bin is 5,671,104 bytes with SHA-256 0A0B5BB6EAA47EC4CDACC2A6AF7F1D2A7166FF913658D86C555AAC23AAA69BA9. The current .pio/build/x4pro/firmware.elf is 86,746,476 bytes with SHA-256 BD768427C55B500A87B2FFE3A39542A7053E102139B884AC103A9224765017E2. The live BIN digest differs from both exported BIN digests. Because the exporter copies the image bytes unchanged, the current ELF cannot be certified as the matching ELF for the preserved -2/-3 exports from this filesystem snapshot. Keep the files intact and treat the Pro BIN/ELF pairing as unresolved until a single captured build record ties both exact files together.
- No .pio/build/x4classic output directory or fresh Classic firmware BIN/ELF pair is present. The prior protected Classic app-only BIN remains 5,676,432 bytes, SHA-256 3309E364639D53FFE1602BEFB6B2C9FC62E66D088E0BC383833E2CF0C55F804A. The prior protected Pro app-only BIN remains 5,671,248 bytes, SHA-256 7E4AC1C63A24005383A7EBF2A63FD988A96BBB1BD421C990C334E5466E800494.
- Classic SDL2/native validation remains a host-only pass: the 2026-11-11 simulator build and scripted EPUB navigation/exit/progress-save run are recorded under <prior local archive>. Later classic-replay-02 and classic-replay-03 logs under diagnostics/s3-revalidation-20261111 also return exit status 0. None uses the ESP32-S3 firmware BIN.
- The fresh Pro outputs have not been shown to boot in QEMU. The earlier X4 Pro QEMU investigation still stops before captured Nooir startup/Home/Reader; physical X4 Pro/Classic behavior is unverified. No device was flashed.
- Prebuild generated-source record: diagnostics/s3-revalidation-20261111/prebuild-generated-manifest.json covers 12 generated files. All 12 saved backup files match their recorded prebuild hashes. The current versions of nine generated HTML headers differ from those hashes; the three generated I18n files match. These generated files are excluded from PORT_SOURCE_DELTA.json. Preserve the saved copies and current files; do not treat the source snapshot as byte-identical to the prebuild state until the generator inputs and output drift are reviewed.
- The original source comparison remains 38 entries (21 changed, 17 added, 0 missing). This documentation update refreshes only PORT_HANDOFF hash references in PORT_SOURCE_DELTA.json; firmware source-delta entries and their recorded source hashes are otherwise preserved. The prior PORT_HANDOFF SHA-256 was 593A31C09F8E37F633ECA6969D8E9ADF7D064DB034013A730CC4264646A78736; the prior PORT_SOURCE_DELTA.json SHA-256 was F00E7B869DCAA2BBBD612D1305DE6814E55E80AAFF4B54DB16A4849B7289958F.

### Next safe S3 work

1. Preserve the current Pro exports, manifests, build log, ELF, BIN, prebuild backups, and simulator/QEMU records. First reconcile the exported Pro digest with the current .pio BIN/ELF before calling them a matched pair.
2. In a future build session, produce separate fresh Pro and Classic outputs with an ELF and build log tied to each BIN by exact hashes. Keep output names device-specific and never overwrite preserved artifacts.
3. Re-test the fresh Pro candidate in the available QEMU setup and record the first failing startup milestone. Keep the known startup issue open.
4. Keep physical flash, release, push, merge, and publication out of scope unless separately authorized.

## 2026-11-11 local S3 port revalidation — fresh Classic and Pro results

This section supersedes the earlier same-day statements that no fresh Pro build existed or that Pro had never reached Nooir Home. It records the local revalidation only. It does not establish physical-device safety.

### Scope, source and preservation

- Authoritative source used: `<prior local archive>`. The project is based on Folio Nooir v1.6.6 source commit `b6d428a3187afc25d434fcb475e9ab436099c1ba`; no firmware source changes were made during this revalidation.
- The isolated directory has no `.git`; Git resolves to parent `<prior local archive root>`, branch `codex/folio-nooir`, HEAD `b846e1550d18fe4e48014fcfec54b35e9da1ab57`. Parent status marks the whole isolated directory untracked. This is the existing migration/worktree shape, not a clean per-file branch diff. Nothing was staged, committed, pushed or merged.
- Original X3/X4, v1.6.7, BLE, SPI-array, FAT and Web Emulator source were not modified. No device was flashed. Every new build, temporary file, log, card and capture from this work is on local.
- Existing official/previous experimental artifacts were left intact. Preserved app-only Pro remains 5,671,248 bytes, SHA-256 `7e4ac1c63a24005383a7ebf2a63fd988a96bbb1bd421c990c334e5466e800494`; preserved Classic remains 5,676,432 bytes, SHA-256 `3309e364639d53ffe1602befb6b2c9fc62e66d088e0bc383833e2cf0c55f804a`.

### Toolchain and S3 firmware builds

Both PIO environments built successfully from the local source with PlatformIO Core 6.1.19, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, esptool 5.1.2 and Xtensa GCC 14.2.0+20251107. PlatformIO package/cache and TEMP/TMP were directed to local. Logs and exit markers are in `diagnostics\s3-revalidation-20261111\pio-x4pro-rebuild.log`, `pio-x4pro-rebuild.exit`, `pio-x4classic-rebuild.log` and `pio-x4classic-rebuild.exit`.

| Target | Build | App slot use | Current PIO app BIN | Current PIO ELF |
|---|---|---|---|---|
| `x4pro` | PASS | 5,670,559 / 6,553,600 B (86.5%); RAM 66,724 / 327,680 B (20.4%) | 5,671,104 B, SHA-256 `0a0b5bb6eaa47ec4cdacc2a6af7f1d2a7166ff913658d86c555aac23aaa69ba9` | 86,746,476 B, SHA-256 `bd768427c55b500a87b2ffe3a39542a7053e102139b884ac103a9224765017e2` |
| `x4classic` | PASS | 5,675,751 / 6,553,600 B (86.6%); RAM 66,724 / 327,680 B (20.4%) | 5,676,288 B, SHA-256 `a1ece7c1897ab39ac24c6e30d0e0331b29a62925d28fcf52657d39cb92dcabab` | 86,770,716 B, SHA-256 `bc412ce4b3587fe6248b80aa5c51793704f7e2d8b228a68c3ed1ccd44549e44c` |

The exact target names remain distinct; both use the ESP32-S3 DevKitC-1 N16R8 build profile, 16 MiB DIO flash and 8 MiB OPI PSRAM. They are not interchangeable with C3 or with each other. Existing partition CSV/hash remains unchanged; physical bootloader, retail partition layout and board revision remain unverified.

Artifact reproducibility is **PARTIAL**, not a bit-for-bit clean-build pass. Fresh app-only exports were append-only and preserved:

- Pro `...X4PRO...-2.bin` and `...-3.bin` are each 5,671,104 B and byte-identical, SHA-256 `5c261706d52d35b73879ca65918fb012f36aa65dcdf44b24d8f51251d9b011dc`.
- Pro `...X4PRO...-4.bin` is 5,671,104 B, SHA-256 `0a0b5bb6eaa47ec4cdacc2a6af7f1d2a7166ff913658d86c555aac23aaa69ba9`; it matches the current `.pio\build\x4pro\firmware.bin` used in the passing QEMU Home capture. Its manifest remains `EXPERIMENTAL-NOT-FOR-FLASHING`, app-only, physical validation pending. The logged PIO build records `-2` and `-3`, not the later `-4` creation, so the full exporter/build provenance chain still needs reconciliation.
- Classic `...X4CLASSIC...-2.bin` is 5,676,288 B, SHA-256 `a1d73922e1c0c1bf3764e37dc5e37464fb945a1e34050956ac35b47105b8b33c`; `...-3.bin` is 5,676,288 B, SHA-256 `a1ece7c1897ab39ac24c6e30d0e0331b29a62925d28fcf52657d39cb92dcabab`, matching the current `.pio\build\x4classic\firmware.bin`. The primary Classic build log records `-2`; the later matching `-3` should not be described as an independently reproducible rebuild until its build log is tied to it.
- Thus both device configurations compile and fit the inherited app slot. The differing same-size Pro and Classic export hashes mean reproducibility across separate invocations is unresolved. Preserve every output; do not replace old artifacts or infer that the hashes differ only due to timestamps.
- `test\python\test_firmware_artifacts.py -v` passed 5/5; record: `diagnostics\s3-revalidation-20261111\firmware-artifact-tests-corrected.log`. A preceding invocation using an invalid unittest import form failed before running; the corrected direct invocation is the passing result.

The build hook regenerated nine compressed HTML headers with gzip time metadata. Before restoring anything, the build-generated versions were copied to `postbuild-generated-backup` with `postbuild-generated-manifest.json`. All 12 files in `prebuild-generated-backup` matched their pre-build manifest; all 12 generated sources were then restored and rehashed to the exact pre-build SHA-256 values. No I18n generated file changed. The generator timestamp is a potential reproducibility input, but it has not been shown to explain the differing app BINs.

### X4 Classic SDL2 simulator — PASS

A fresh run of `simulator_x4classic` completed from local using WSL Ubuntu 24.04.4, SDL2 2.30.0 and the existing CrossPoint host simulator. Simulator executable: `.pio\build\simulator_x4classic\program`, 15,092,112 B, SHA-256 `3cb2f787d85be6248cacbfeb3f189fa41ca21946e32a40bec263017698a6e445`. Full replay is `diagnostics\s3-revalidation-20261111\classic-replay-03`; its log is `simulator.log`, SHA-256 `ade16960e1e39a45fa984b67f93a4bf41c047644217e3ccd732b64698e4dc8d9`.

With a folder-backed host SD and a 1,243-byte multipage EPUB (SHA-256 `c8e8de68968636258d0417b2ca059ec993f88f4c1d6d82779f91dca2cfbb68bc`), the scripted sequence rendered Home, navigated to Library, opened Reader, rendered page 0 then page 1, saved reading progress/book state/statistics, exited Reader, returned to RecentBooks and quit with exit code 0. Five BMP captures and their hashes are preserved in the run folder. This validates the Nooir host simulator flow only; it does not test the S3 firmware BIN, real SDMMC, PSRAM, panel controller, GPIO, power, BLE, RTC or physical e-paper.

### X4 Pro QEMU startup — Home reached; normal powered interaction still incomplete

The current `.pio\build\x4pro\firmware.bin` and matching current `firmware.elf` were run together in pinned eink-qemu 0.9.2 on `x4pro,panel=uc8279-68`. The command used the valid disposable sparse 2 GiB FAT32/MBR card at `diagnostics\s3-revalidation-20261111\pro-qemu-sd-2g-16k.img`; the card has one 1,243-byte test EPUB and was reused in place. QEMU temporary flash/log paths were directed to local.

Confirmed sequence in `diagnostics\s3-revalidation-20261111\pro-qemu-fresh-home-capture-12` (exit 0): ROM boot; X4 Pro UC8279 panel detection; SDMMC card mounted; settings loaded as first-boot defaults; `Starting CrossPoint version 1.6.6-x4p-exp-no-flash`; display initialized; Boot activity; RecentBooks activity; shelf `render_ready`; panel refresh completed. The Home frame is `frames\0002-51049ms.png`, 480x800, SHA-256 `ed22e869007ea9531c5abd9840e2dc8e906e697cf4b7b553cf4f620085571f9b`. The same capture is also in `shots\home.png`. This is a software-emulator Home render, not hardware validation.

Root cause of the earlier “no Nooir logs/Home” observation is now localized for this QEMU setup:

1. The fresh ELF maps the slow early S3 path into Espressif OPI PSRAM initialization/test (`s_test_psram`; earlier HMP/ELF mapping recorded in `pro-qemu-exact-elf-03`). Nooir's first application log is deliberately delayed in `src\main.cpp` until after `verifyPowerButtonWakeup`, with a source comment explaining this avoids changing power-button timing.
2. In the fresh QEMU traces, that check is reached at about 48.8 seconds of firmware time after the S3/PSRAM startup path. eink-qemu's X4 Pro default cold-boot hold is 1,500 ms. It releases Power long before Nooir reaches the check. `HalGPIO::verifyPowerButtonWakeup` then rejects the stale/released Power wake and requests deep sleep. The short run therefore stops before the first Nooir log; HMP showed the CPU in the idle/finish-check path, EXCVADDR=0, EXCCAUSE=level-1 interrupt, with no panic/reset evidence.
3. A 50,000 ms hold produced a visible Home frame, but the continued long Power event caused normal power handling to enter low-power mode; it is not a clean interactive boot. A 49,000 ms hold passed the boot check and reached RecentBooks, but still generated a low-power transition after release. This is an emulator input/startup-timing interaction, not a firmware crash and not evidence that retail hardware needs a 49-second physical key hold.
4. The standard eink-qemu `ready` detector is not a reliable Pro oracle here: it reported two of three expected boot refreshes and timed out although logs show `RecentBooks`, `render_ready`, a completed panel refresh and the automatic Home frame. The first log-wait attempt also used the default 60-second timeout, shorter than the observed host runtime; it was rerun with a 240-second bound. The final log-driven sequence (wait for app version, RecentBooks and render; wait 3 guest seconds; capture) exited 0.
5. The `shots/home.png` explicit capture and automatic settled frame share the exact SHA-256 above; the Home UI is confirmed in the automatic frame. Do not rely on the earlier pre-settle `frames/0002-50827ms.png`, which was captured before the shelf waveform completed.

A first disposable card was formatted as a superfloppy and QEMU reported `p1 type=0x00`; this was a fixture defect. The corrected sparse card is MBR/FAT32 type `0x0c`, QEMU `sd ls` sees the test EPUB, and the latest run logs `SDMMC card mounted`. Therefore that earlier mount failure is not a remaining Pro firmware failure. QEMU still logs `[ERR] [GYR] SDK IMU not found`; that optional IMU is not modeled and did not block Home. Pro Library navigation, touch/Home input, EPUB reading, progress, wake/sleep, physical SDMMC and real panel behavior remain untested.

### Migration findings versus existing S3/QEMU limits

- **No S3 source migration regression established:** both PIO targets compile from the authoritative local tree; the Classic native replay passes; the Pro fresh build reaches Home in its QEMU model. Active project build/temp paths used here are local.
- **local fixture issue found and corrected:** initial Pro test card lacked an MBR; no firmware change was required. A first earlier QEMU invocation had used the default C: temporary directory, but that transient was removed after its run; all runs in this revalidation set `TEMP`/`TMP` to the local diagnostics directory. Existing C: text in archived logs/generated comments is historical, not an active dependency.
- **Pre-existing/current emulator limitations:** S3 OPI PSRAM execution is very slow in this QEMU model; the default 1.5-second Power hold expires before app code. A long synthetic hold later produces the app's normal Power/low-power input. The CLI ready detector expects a refresh sequence not present in this run. No X4 Classic QEMU machine is available. These are not evidence of a local migration fault.
- The isolated source folder still inherits parent Git metadata and is entirely untracked at parent level. This is a repository/migration state issue, not a firmware regression. Do not repair/reset it as part of S3 validation.

### Web Emulator integration handoff

The copy-ready integration document `docs\WEB_EMULATOR_S3_COMPATIBILITY_HANDOFF_2026-11-11.md` has been updated with the evidence and interface plan. In brief: the C3 QEMU backend cannot execute ESP32-S3 firmware. Start Classic with a source-built host-simulator browser backend (not the Classic S3 BIN); keep Pro as a distinct profile with GT911 tap/hold/swipe and a separate capacitive Home input. For real Pro BIN execution, use a separate S3/eink-qemu WASM backend and carry its measured PSRAM/power-startup behavior into the user experience. There is no verified Classic S3 QEMU machine. Share the logical display surface and test-book/card fixture through a browser storage adapter; do not duplicate multi-gigabyte SD images. No Web Emulator code was opened or changed.

### Next steps

1. Reconcile the byte-identical app BIN, ELF and exporter log for each target. Preserve the older/newer exports; use isolated output/build directories for any repeatability test rather than cleaning or overwriting the current `.pio` evidence.
2. For Pro guest emulation, investigate an emulator-side power event that satisfies the initial wake check and then releases without being interpreted as an ordinary long press. Do not patch Nooir firmware for QEMU. Until resolved, Home-render evidence is partial functionality, not a normal interactive Pro session.
3. Add a log-driven Pro test instead of `ready` until the pinned CLI readiness heuristic is calibrated; test Pro touch/Home and a book only after the key lifecycle is correct.
4. Keep the S3 handoff separate from Web Emulator implementation. Require exact board/revision, pin map, controller, partition/security data and physical recovery evidence before any device writing. No binaries are approved for flashing or distribution.
5. Keep all follow-up build/test output, temporary files, cards and logs on local. Preserve both generated-source backup trees and this handoff backup.
## 2026-11-11 fresh X4 Pro / Classic firmware builds and Pro guest boot

This latest section supersedes earlier same-day statements that no fresh S3 builds existed, that the matching Pro ELF was unresolved, or that Pro Home had not been reached. The port source remains based on official Folio Nooir v1.6.6 commit b6d428a3187afc25d434fcb475e9ab436099c1ba. Current PORT_SOURCE_DELTA.json source entries were rechecked: 38 entries, 0 missing or mismatching. No application source or device configuration was changed for these builds.

### Fresh device-specific artifacts

Both requested builds succeeded with the isolated local PlatformIO installation and their existing, separate environments. These are app-only experimental images; no hardware was flashed.

| Device | BIN / size / SHA-256 | Matching ELF / size / SHA-256 | App identity |
|---|---|---|---|
| X4 Pro | artifacts/fresh-20261111/folio-nooir-v1.6.6-x4pro-EXPERIMENTAL.bin; 5,671,104 bytes; 0a0b5bb6eaa47ec4cdacc2a6af7f1d2a7166ff913658d86c555aac23aaa69ba9 | artifacts/fresh-20261111/folio-nooir-v1.6.6-x4pro-EXPERIMENTAL.elf; 86,746,476 bytes; bd768427c55b500a87b2ffe3a39542a7053e102139b884ac103a9224765017e2 | Folio Nooir X4 Pro; 1.6.6-x4p-exp-no-flash |
| X4 Classic | artifacts/fresh-20261111/folio-nooir-v1.6.6-x4classic-EXPERIMENTAL.bin; 5,676,288 bytes; a1ece7c1897ab39ac24c6e30d0e0331b29a62925d28fcf52657d39cb92dcabab | artifacts/fresh-20261111/folio-nooir-v1.6.6-x4classic-EXPERIMENTAL.elf; 86,770,716 bytes; bc412ce4b3587fe6248b80aa5c51793704f7e2d8b228a68c3ed1ccd44549e44c | Folio Nooir X4 Classic; 1.6.6-x4c-exp-no-flash |

Both images identify as ESP32-S3 and use board esp32-s3-devkitc1-n16r8, 16 MiB DIO flash at 80 MHz, dio_opi 8 MiB OPI PSRAM configuration, and the unchanged partitions.csv (SHA-256 98e02c50532c388d85cc3b7c96d004142dc713b23368d293c881ecdcb419e44e). Each app slot is 6,553,600 bytes; the Pro and Classic images occupy approximately 86.5% and 86.6%. Pro touch is enabled; Classic touch is disabled. Original X4/X3 target macros are off in both builds, and the matching Pro or Classic macro is on.

esptool image-info identified each target, project name, version, DIO/80 MHz flash settings, and valid checksum/image hash. The embedded ELF SHA-256 in each BIN exactly matches its standalone ELF. Both builds report 66,724 / 327,680 bytes static RAM. Manifests beside each canonical BIN include these identities, partition settings, build-log hashes, and a no-flash safety declaration.

Build environment was PlatformIO Core 6.1.19 from <prior local archive>, PIO home <prior local archive>, platform pioarduino/espressif32 55.03.37, Arduino-ESP32 3.3.7, ESP-IDF 5.5.2, Xtensa 14.2.0+20251107, and esptool 5.1.2. Successful logs are:
- Pro: <prior local archive>; exit 0; 119.60 seconds; SHA-256 ed32d1a71b09411251e8a192392025654c94948a40cb6f32834670a3369c4b5a.
- Classic: <prior local archive>; exit 0; 145.68 seconds; SHA-256 642efa96b0a295f7387c42da764766ac1bd67bc46e505fd6f9e447df52babe53.

The only warning in either final build log was that Windows Long Path Support is disabled. A prior Classic parallel attempt failed with a Windows object-file lock; its log also reported wolfSSL macro redefinitions. The serial retry succeeded using cached objects. A Pro attempt launched from the C: conversation directory failed immediately because that directory was not a PlatformIO project; the next Pro attempt hit a CP1252 logger encoding exception and was interrupted. Logs are retained. No global toolchain or SDK was changed.

The previously preserved app-only BINs remain byte-identical: Pro 5,671,248 bytes, SHA-256 7e4ac1c63a24005383a7ebf2a63fd988a96bbb1bd421c990c334e5466e800494; Classic 5,676,432 bytes, SHA-256 3309e364639d53ffe1602befb6b2c9fc62e66d088e0bc383833e2cf0c55f804a. Their original matching ELF files are not present in the isolated tree or local build/log inventory; their BIN headers retain previously recorded ELF digests (Pro f68a42e00843ddcc8b22cc88954b074688b3260fc6cf4e78da08a39a3ce63e5b; Classic cbfd346868bcca08d0c63eed947850dbce4e3bc82ae3376122718bb947766408). These images and all collision-suffixed exports remain preserved. Additional auto-export BINs are noncanonical: Pro -2 and -3 each hash to 5c261706d52d35b73879ca65918fb012f36aa65dcdf44b24d8f51251d9b011dc; Pro -4 matches the fresh canonical Pro BIN; Classic -2 hashes to a1d73922e1c0c1bf3764e37dc5e37464fb945a1e34050956ac35b47105b8b33c; Classic -3 matches the fresh canonical Classic BIN. None was deleted or overwritten.

The earlier five firmware-artifact checks remain recorded as 5/5 passed (2026-11-06); they were not rerun in this build turn. Fresh build validation used successful environment-specific builds, esptool image-info, file size and SHA-256 verification, and embedded-ELF-hash comparison. The prior Classic SDL2 host simulator pass was not rerun; it remains host-only and does not execute these S3 binaries.

### X4 Pro exact-build QEMU results

The latest Pro image was composed into a distinct 16 MiB QEMU-only flash and run with its exact matching ELF on eink-qemu 0.9.2, machine x4pro, panel uc8279-68, USB Serial/JTAG console, guest error/unimplemented diagnostics, and a virtual 2050 MiB SD card. This resolves the earlier blank-screen diagnosis: the default virtual Power hold is only 1,500 ms, while this app reaches its power-duration check at about 48.7 guest seconds after the S3 PSRAM startup test. With the default hold, gpio.verifyPowerButtonWakeup(...) fails and the app takes its deep-sleep branch before display setup. Holding virtual Power for 50,000–55,000 ms let the same BIN/ELF proceed. This is an emulator input-timing issue; it is not evidence of a firmware display-init defect.

The successful staged logs contain ROM startup (ESP-ROM:esp32s3-20210327, power-on SPI flash boot, entry 0x403c8898), then Nooir/ESP-IDF logs. The exact fresh ELF maps the early PC into s_test_psram; a 60-second heap capture reports PSRAM with 8,283,560 bytes free, 0 corrupt blocks. Runtime logs identify Hardware detect: X4 Pro, select UC8279 at 800x480, report [SD] SDMMC card mounted, and later [MAIN] Display initialized. The UI emits render_ready theme=Main; the 480x800 Home screenshot is diagnostics/eink-qemu-0.9.2/pro-fresh-build-20261111-run01/qemu-powerhold-55000/shots/after-60s.png (SHA-256 ed22e869007ea9531c5abd9840e2dc8e906e697cf4b7b553cf4f620085571f9b). There was no panic or reset. QEMU reports an unsupported IMU and virtual flash/optional SD commands; these are emulator-model limits.

A separate touch run reached Home and switched to FolioLibrary. Another run opened the virtual Books folder and displayed the staged EPUB row. Its first --put destination accidentally created a folder named Nooir-QEMU-Pro.epub, so the EPUB was nested one level deeper than intended. A follow-up selected its metadata/cover preview but did not enter Reader. The corrected /Books staging run stalled on its first touch and remained at RecentBooks; it was stopped with Ctrl+C after the guest kept running without a screen change. These runs had no guest panic, but EPUB open, page turn, Reader exit, and progress persistence are not confirmed. Best verified boot stage: application entry and Nooir logs, PSRAM allocator available, X4 Pro identity, SDMMC mount, display initialization, Home render, and Library navigation in the successful touch run. First unverified functional stage is opening the EPUB Reader.

QEMU evidence is under diagnostics/eink-qemu-0.9.2/pro-fresh-build-20261111-run01/:
- qemu-exact-build-trace-02/: exact-build USB serial, QEMU diagnostics, heap/PC mapping; run log SHA-256 23fdff676e2c113e05ca50355b88bfa4a938162067e7835d92f244d7fe3b5ee5.
- qemu-powerhold-55000/: Home, 2 panel refreshes, exact ELF heap map; run.jsonl SHA-256 a6db2e4874684f8d44a792e256637a8254cbdb63ab19b7ef324daceb2f4c08c5.
- qemu-home-input-04/: Home and Library touch; run.jsonl SHA-256 52cb256fb3376557f31dcf9797ca0f08a40b0c2bf0a1905165441bfe1416d35f.
- qemu-books-input-05/: Books folder and EPUB row; run.jsonl SHA-256 19e48b567730d5e08f535a2c531a509fac9af1a32021e14889b941298b54a113.
- qemu-reader-06/: preserved mis-staged EPUB/metadata-preview attempt; run.jsonl SHA-256 c09db5c3d5c79b2a235f235dc979bd44186906991d20629845070ede4d58ca54.
- qemu-reader-corrected-07/: corrected card staging, no reliable touch transition, preserved stopped run; run.jsonl SHA-256 a3bbfb5fc7462e481bce67dbd2f5017bda0cc8983234f8edba6dde69138c0db.

The latest emulator-only full flash is diagnostics/eink-qemu-0.9.2/Folio-Nooir-v1.6.6-X4PRO-FRESHBUILD-EMU-ONLY-NOT-FOR-PHYSICAL-FLASH-20261111-16MiB.bin, 16,777,216 bytes, SHA-256 b8389fa4e55be012411a6e5bac9e6a10724e04903b9dbbb0e8764023a61c392d. It uses the matching .pio/build/x4pro bootloader, partitions.csv table, and fresh Pro application at verified offsets 0x0, 0x8000, and 0x10000; app1 remains at 0x650000. Bootloader slice: 18,736 bytes, SHA-256 09c6a477ac9b33721e9ea455fda1e29dc5b2f35c85d0b858b693defcab6f19fb. Partition slice: 3,072 bytes, SHA-256 bd0f7954aca2ef7d925ee21aaa1f3dc8822d1d6ce5cbbd26a135e5886bfff6ce. App slice exactly matches the fresh Pro BIN. Reproducible composition command form:

    eink-qemu flash .pio/build/x4pro diagnostics/eink-qemu-0.9.2/Folio-Nooir-v1.6.6-X4PRO-FRESHBUILD-EMU-ONLY-NOT-FOR-PHYSICAL-FLASH-20261111-16MiB.bin --machine x4pro

This 16 MiB image is for QEMU only and must never be used with esptool or a physical installer.

### Classic status, local policy, and safety

The fresh X4 Classic S3 BIN compiled successfully with the correct touch-disabled profile. The Linux/WSL SDL2 simulator’s prior EPUB open, page-turn, exit, and progress-persistence result remains valid as a host test; it was not rerun and does not validate this firmware BIN or physical SDMMC/GPIO/panel/PSRAM/power behavior. eink-qemu has no X4 Classic machine, so there is no Classic guest boot result.

Project source, canonical firmware artifacts, manifests, build logs, PIO caches, and QEMU outputs were kept on local. One completed Pro touch run (qemu-home-input-04) recorded QEMU's temporary synthesized flash under ${WINDOWS_TEMP}\eink-qemu-GbLZmw\flash.bin because that process inherited Windows TEMP. This path is disclosed as a one-run temporary-location exception; it was not a source/build output, no C: workspace was recreated, and no cleanup was attempted. All later QEMU runs explicitly set TEMP/TMP/TMPDIR to the local task temp directory. The earlier misdirected Pro PlatformIO command also records the C: shell directory in its failed log, but exited before starting a project build.

No Pro or Classic was flashed. No bootloader, eFuse, security setting, or real partition data changed. The original published v1.6.6 source archive, original S3 app-only images, and unrelated v1.6.7/Web projects were not changed. No release, publish, push, merge, or deployment occurred. No Git operation beyond read-only status was done; the isolated source has no .git, and the parent local repository remains dirty with pre-existing edits/untracked migration folders (branch codex/folio-nooir, HEAD b846e1550d18fe4e48014fcfec54b35e9da1ab57). No build, simulator, or QEMU process remains running.

Physical flashing remains explicitly out of scope. Any future device-writing session requires separate explicit authorization, exact retail board/revision/panel identification, a read-only existing boot/security/eFuse/partition inventory, verified complete backup and tested recovery method, and a model-matched bootloader/partition/app plan validated against that unit. None of those prerequisites is established here.
## 2026-11-11 exact build feature switches and latest Pro boot capture

The `x4pro` and `x4classic` environments share the v1.6.6 S3 configuration: PSRAM-backed framebuffer and block-device support are enabled; BLE HID host, USB mass storage, frontlight, and warm light capabilities are disabled; serial logging is enabled at log level 2. Both profiles set `NOOIR_DISABLE_FIRMWARE_FLASHING=1` and `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1`. The former blocks SD `FirmwareFlasher` APIs; the latter hides updater/recovery routes and makes the OTA updater return `NO_UPDATE` (the updater object still compiles). Pro and Classic device identity macros remain separate; Pro touch is enabled and Classic touch is disabled. These build switches do not establish retail hardware behavior. Pro Reader behavior is now confirmed in the X4 Pro QEMU machine only, as recorded below.

The newest exact-build Pro capture is `diagnostics/s3-revalidation-20261111/pro-qemu-fresh-home-capture-12` (eink-qemu 0.9.2, `x4pro,panel=uc8279-68`, USB Serial/JTAG, 49,000 ms virtual boot Power event, matching current `x4pro` BIN/ELF and 16 MiB emulator flash). Its serial trace records `ESP-ROM:esp32s3-20210327`, POWERON/SPI flash boot, `[MAIN] Hardware detect: X4 Pro`, `[SD] SDMMC card mounted`, `Starting CrossPoint version 1.6.6-x4p-exp-no-flash`, `[MAIN] Display initialized`, and `[SHELF] render_ready theme=Main`. The run completed two panel refreshes and captured Home at `frames/0002-51049ms.png` / `shots/home.png` (SHA-256 `ed22e869007ea9531c5abd9840e2dc8e906e697cf4b7b553cf4f620085571f9b`). `run.jsonl` SHA-256 is `2e9dcb6471947e66edeada8d499179c3bc7ad27fc2f5ed61931d6d44d88d54ae4`; `console.jsonl` SHA-256 is `2654535bd377bc75b69a93b27d7ccedb0fb0a504a0f7a8d6596d796a9348bb45`; `log.txt` SHA-256 is `f9e6dbf7f824d451d19405425294eae30e639a39857905d0abc3b6a99c8bb933`.

This latest capture confirms application startup through Home in the emulator. Earlier exact-build logs and heap capture provide the PSRAM allocator evidence; separate input capture reached FolioLibrary. EPUB Reader entry, page turning, reader exit, and progress persistence remain unverified. The emulator's long virtual Power timing can subsequently trigger its power/low-power path, so this is not a normal interactive session or physical compatibility result. Classic remains a successful prior host SDL2 simulator result only; its S3 BIN has not been run in an ESP32-S3 guest.

## 2026-11-11 Pro Reader validation, Classic review, and update-safety audit

This newest section supersedes older same-day statements that the Pro Reader had not been reached or that its EPUB behavior was unverified. It does not change application source or firmware. No rebuild, physical flash, release, push, merge, or deployment occurred. All new QEMU outputs, screenshots, temporary flash, and logs are under `diagnostics/s3-reader-validation-20261111/` on local.

### Exact Pro firmware and emulator setup

The run used the certified, unchanged X4 Pro pair:

- BIN `artifacts/fresh-20261111/folio-nooir-v1.6.6-x4pro-EXPERIMENTAL.bin`, 5,671,104 bytes, SHA-256 `0a0b5bb6eaa47ec4cdacc2a6af7f1d2a7166ff913658d86c555aac23aaa69ba9`.
- ELF `artifacts/fresh-20261111/folio-nooir-v1.6.6-x4pro-EXPERIMENTAL.elf`, 86,746,476 bytes, SHA-256 `bd768427c55b500a87b2ffe3a39542a7053e102139b884ac103a9224765017e2`.
- The unchanged canonical X4 Classic pair was re-hashed: BIN `a1ece7c1897ab39ac24c6e30d0e0331b29a62925d28fcf52657d39cb92dcabab`; ELF `bc412ce4b3587fe6248b80aa5c51793704f7e2d8b228a68c3ed1ccd44549e44c`.

Pinned eink-qemu 0.9.2 ran the matching Pro build directory and ELF with machine `x4pro`, panel `uc8279-68`, USB Serial/JTAG logs, guest diagnostics, and a virtual 2050 MiB SD card. It composed its virtual flash from the matching build's bootloader at `0x0`, partition table at `0x8000`, and application at `0x10000`. The preserved QEMU-only 16 MiB composition is `diagnostics/eink-qemu-0.9.2/Folio-Nooir-v1.6.6-X4PRO-FRESHBUILD-EMU-ONLY-NOT-FOR-PHYSICAL-FLASH-20261111-16MiB.bin`, 16,777,216 bytes, SHA-256 `b8389fa4e55be012411a6e5bac9e6a10724e04903b9dbbb0e8764023a61c392d`. Keep this file strictly for the emulator. Do not pass it to a physical flasher.

The cold-boot virtual Power hold remains required: use `--power-hold 50000` (50,000 guest ms) on the supported X4 Pro machine. The default 1,500 ms hold ends before the application finishes its OPI PSRAM startup/power-button check, causing the firmware to take its sleep branch before Home. This is a QEMU boot-input timing workaround; it does not change the image.

### Pro Reader results

| Milestone | Result | Evidence / limit |
|---|---|---|
| Bootloader reaches app; Nooir startup logs | **Pass in QEMU** | ESP32-S3 ROM POWERON/SPI-flash boot followed by application logs. No panic or reset. |
| PSRAM initialization and profile | **Pass in QEMU** | Heap snapshots show a healthy PSRAM allocator; runtime log identifies `Hardware detect: X4 Pro`. This does not validate physical PSRAM training or margin. |
| Display and Home | **Pass in QEMU** | UC8279 800×480 initialization, `Display initialized`, and Home screenshot. |
| Virtual SDMMC | **Pass in QEMU** | `[SD] SDMMC card mounted`; the virtual card served the staged EPUB and accepted progress writes. Physical card/power behavior remains unverified. |
| EPUB open / Reader initialization | **Pass in QEMU** | `Reader` and `EpubReader` activity-entry logs; Reader page-render pipeline completed. The captured Reader screenshot shows page 3/10 because input/progress advanced before the capture; it is not an isolated page-1 screenshot. |
| First content page | **Rendered in the initial session** | Initial progress writes start at spine 0/page 0; the first preserved post-entry frame was later in the book. The logs prove EPUB rendering, but no dedicated screenshot of the exact first page was retained. |
| Next/previous navigation | **Pass in QEMU** | `down` and `up` each caused a completed render; screenshots differ for next and return to the prior page. |
| Reader exit | **Pass in QEMU** | `home` entered RecentBooks; a touch returned to FolioLibrary. The final Library screenshot matches the prior Library capture hash. |
| Progress save / reopen | **Pass in QEMU** | `progress.bin` writes report success at spine 0/page 2, then page 3 and back to page 2. A subsequent QEMU session using the same virtual SD reopened at the saved 3/10 position, then navigated forward and back. |
| Clean deep sleep and wake | **Not verified** | The run logs show CPU low-frequency entry/restore, not a deep-sleep transition. QEMU 0.9.2 exposes a cold-boot Power hold and short post-boot key presses, but no configurable long post-boot power hold for the firmware's sleep action. No clean sleep/wake claim is made. |

Three representative runs are preserved:

- `run02-full-reader-flow/`: timing-control attempt; reached Home, but the scripted tap arrived after the guest had entered low-power mode. Exit 1 at `wait-screen`; this is a harness timing failure, not evidence of a touch defect. `run.jsonl` SHA-256 `dcb8228a030c154b8cbdc10f8a705246943f30f573391214ded96a90caebc4aa`.
- `run03-reader-open-corrected-card/`: Reader opened, rendered EPUB content and saved progress. A synthetic left swipe did not produce a settled screen transition before timeout (exit 1). The screenshot stayed on the rendered page. Treat swipe as an ineffective QEMU gesture in this sequence, not a demonstrated firmware page-render defect. `run.jsonl` SHA-256 `39fd98f22cf80a0be9d7dfbd93ee93570c9244e9af3f37e464c8c10a55084dca`; `console.jsonl` SHA-256 `d669c16f349f9d4a69827628f86bfe514f761832e134cd77725b9aaafc9d93ff8`.
- `run04-reopen-progress-page-keys-exit/`: final 27-step run passed, exit 0, 73.4 seconds. `run.jsonl` SHA-256 `072fc25e9f691724555b43cca8065fb7a842d5e68023f0b07791abe0bdc3f1e2`; `console.jsonl` SHA-256 `867a88b10065d31d9550121520c88851b4b1c4bb1ffb43af33df13cca56fab66`; `metrics.json` SHA-256 `dd849be107baF39421ba8c3e53dc53174b1a81c1c79f34095e4b240abfd67b65`.

The final Reader screenshot is `run04-reopen-progress-page-keys-exit/shots/reader-reopened.png` (480×800, pixel SHA-256 `0cae4b130409464b5cb20f75d879d5480802474dfc7488ded332437bb32d7a8e`). The next-page image hash is `faff833e08d88f5cb2f68f0c4007da4c2e83859166c1470a073177815fb7d650`; the previous-page capture returns to the reopened image hash. QEMU rendered three page events in the final run: first total 2,120 ms, then 1,324 and 1,314 ms; median 1,324 ms. It recorded 24 panel refreshes, 26 screen updates, zero warnings, and two error-level lines: the optional IMU was absent from the emulator model and fresh virtual NVS used defaults. No panic/reset was recorded. These are emulator timings, with no comparable same-settings port baseline for a performance claim.

Heap snapshots during the round trip showed PSRAM free between 8,283,560 and 8,288,684 bytes, largest block 8,283,552 bytes, and no corrupt blocks. Internal DRAM free was 258,404 bytes in Reader (largest 215,408) and 263,892 bytes after Reader exit (largest 222,304). This short run found no allocation failure or corruption; it is not a sustained memory-stress or physical PSRAM test.

### X4 Classic results and boundary

The prior Linux/WSL SDL2 run against the isolated Classic host-simulator profile remains the available result; it was not needlessly repeated in this turn. Its input replay covered button-style navigation, Library, EPUB open/render, page 0→1, Reader exit, and saved progress/book state/reading statistics. The log is `<prior local archive>` (SHA-256 `562ec89ace26042898ed691406e4870ced1a3cc40bfd5a2689bf535ca982d4d2`). Its host-folder virtual SD and SDL event loop do not execute or certify the fresh Classic S3 BIN, nor test physical SDMMC, GPIO, panel, PSRAM training, power, or buttons. A saved-progress reopen after simulator restart is not established by the preserved replay. eink-qemu 0.9.2 lists x3/x4/x4pro/picco machines and has no Classic machine, so Classic S3 guest boot remains unavailable.

The Classic firmware remains a separate device profile and build identity, with touch disabled. Do not infer Classic compatibility from the Pro QEMU result or SDL2 output.

### OTA, SD flashing, and recovery audit

Both S3 profiles set `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1` and `NOOIR_DISABLE_FIRMWARE_FLASHING=1`. These are distinct guards:

- `NOOIR_DISABLE_FIRMWARE_FLASHING=1` protects the SD `FirmwareFlasher::validateImageFile()` and `flashFromSdPath()` APIs: both return `FLASHING_DISABLED`. This flag alone is not an OTA guard.
- `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1` makes `OtaUpdater::checkForUpdate()` log that remote update is disabled and return `NO_UPDATE`; `installUpdate()` also returns `NO_UPDATE`. The generic OTA updater source/object is still compiled, but its transfer/install path is not reached under this build flag.
- The same experimental flag removes the Check for Updates and SD firmware-update entries/launch routes from Settings and compiles out the boot-time SD recovery key path in `main.cpp`. The SD firmware activity may be compiled, but its normal menu/recovery callers are excluded; direct flasher calls are blocked separately.
- OTA and SD firmware update/recovery were not invoked in QEMU. OTA slots remain in the unchanged v1.6.6 partition table. The experimental profiles therefore have no available in-device OTA or SD recovery route. If future tests flash a unit and it fails to boot, recovery would require an independently prepared external/model-correct restore method.

No OTA source or flag was changed in this validation. Before any future decision to enable OTA, require a device-specific signed/compatible manifest and image, app-slot and boot-selection/rollback validation, and a tested recovery route. Do not point these profiles at the generic public v1.6.6 C3 `firmware.bin`.

### Board-profile review and outstanding physical checks

The S3 SDK reference profiles keep Pro and Classic separate. Both builds configure 16 MiB DIO flash at 80 MHz, 8 MiB OPI PSRAM (`dio_opi`), `FREEINK_FB_PSRAM=1`, and one-bit SDMMC on CLK 41/CMD 42/DAT0 40. The QEMU Pro run demonstrates the configured PSRAM allocator/framebuffer path and virtual SDMMC path only.

- **X4 Pro:** touch enabled; reference profile uses GT911, including its GPIO2 active-low power enable, and a separate GPIO3 power key/side-button mapping. SD-card active-low power enable is GPIO5. The QEMU test selected a UC8279-68 panel variant. Retail X4 Pro batches may use other supported controllers, so controller identification and per-revision refresh/power behavior still need physical verification. Frontlight/warm-light capabilities are compiled out in this experiment.
- **X4 Classic:** touch disabled; button-only mapping is retained. Its active-low SD power enable is GPIO6, while display GPIO/panel command behavior is a separate Classic profile (the SDK reference omits the Pro-specific UC8279 PLL command). It has not been booted in QEMU or on hardware. Frontlight is absent/disabled in this profile.

The SDK docs contain reference pin findings; this validation did not independently identify a retail unit's board revision or probe its pins. Remaining gaps include actual flash/PSRAM module and training, panel controller/orientation/refresh waveform, touch/keys, GPIO rail polarity and sequencing, physical SDMMC read/write and DMA behavior, RTC/battery devices, deep-sleep current and button wake, and stability under repeated Reader/page/SD transitions. No physical compatibility claim is made.

Recommended checklist for a separately approved hardware bring-up:

1. Identify the exact Pro or Classic model/revision and panel-controller batch; keep the two profile pin maps separate.
2. Before any write, obtain read-only chip/flash/partition/eFuse/security inventory and complete verified backups; prepare and test a model-matched external recovery path. The QEMU 16 MiB image is never a device image.
3. After separate explicit authorization, use only a device-specific image/boot plan and a spare unit/card; keep serial logs and current draw visible during the first boot.
4. Verify PSRAM initialization and repeated allocations; panel ID/orientation/full refresh; Pro GT911 or Classic buttons; correct power-rail polarity; SDMMC mount plus read/write on a spare card; and RTC/battery reporting.
5. Exercise Home→Library→EPUB, next/previous, exit, saved-progress reopen, then actual deep sleep and button wake over repeated cycles while watching for brownout, reset, heap loss, or card corruption.
6. Treat OTA as unavailable until its device-specific image/manifest, rollback state, and external recovery method have been separately reviewed and tested.

No physical device was connected, read, or written for this validation. The preserved original and fresh firmware artifacts remain unchanged.

## 2026-11-13 closeout — PAUSED

**Status: PAUSED — awaiting physical hardware testing or a concrete Web Emulator integration requirement.** This is the authoritative closeout status and supersedes earlier same-day text that described Pro Reader interaction as unverified.

This closeout only reconciles stored evidence and documentation. No build or test was rerun; no firmware, source, or test evidence was changed. No physical device was accessed. No flash, commit, push, merge, release, publication, or deployment occurred.

### Evidence classification

| Evidence | Result | What it establishes | Still unconfirmed |
|---|---|---|---|
| X4 Classic SDL2 | **PASS; host simulator, exit 0** | Current isolated host-simulator profile rendered Home/Library and EPUB pages 0 and 1, exercised button-style navigation and Reader exit, and wrote progress, book state, and reading statistics to a folder-backed virtual SD. Screenshots and generated files are preserved. | Does not execute the Classic ESP32-S3 BIN. Physical panel, buttons, GPIO, SDMMC, PSRAM, sleep/wake, and progress restore after simulator restart are unconfirmed. |
| X4 Pro native QEMU | **PASS; actual fresh ESP32-S3 firmware in eink-qemu, 27/27 steps** | Exact Pro BIN/ELF booted on `x4pro,panel=uc8279-68`; startup, PSRAM allocator, X4 Pro profile, display/Home, virtual SDMMC, Reader rendering, next/previous key turns, exit, saved progress, and reopen at saved position were recorded. | A dedicated page-1 screenshot is absent; QEMU swipe did not yield a settled change; physical GT911/touch/swipe and panel batch are unconfirmed. The low-frequency log is not deep sleep. |
| Browser/Web Emulator | **UNCONFIRMED** | The compatibility note defines separate host-simulator and S3 guest backends. | No browser/WASM build or browser runtime result is in this evidence set. |
| Physical hardware | **NOT TESTED** | No device was flashed or probed. | All board-level electrical behavior, storage, display, PSRAM, touch/buttons, power, sleep/wake, and recovery remain open. |

The Classic replay evidence is `<prior local archive>`, SHA-256 `562ec89ace26042898ed691406e4870ced1a3cc40bfd5a2689bf535ca982d4d2`. Its screenshots and virtual SD result files remain in that same folder. The log records a missing optional cover-thumbnail file, while EPUB page rendering, exit persistence, and the scripted replay are recorded as passing. A restart/reopen check is not evidenced.

The Pro 27-step evidence is `diagnostics/s3-reader-validation-20261111/run04-reopen-progress-page-keys-exit/`: `run.jsonl` SHA-256 `072fc25e9f691724555b43cca8065fb7a842d5e68023f0b07791abe0bdc3f1e2`; `console.jsonl` SHA-256 `867a88b10065d31d9550121520c88851b4b1c4bb1ffb43af33df13cca56fab66`; `metrics.json` SHA-256 `dd849be107baf39421ba8c3e53dc53174b1a81c1c79f34095e4b240abfd67b65`. The prior `run03` Reader screenshot is page 3/10; the final `run04` reopening screenshot matches that saved position. The synthetic swipe timeout and the earlier run02 late-input timeout remain preserved as harness/model limitations, not confirmed firmware defects.

### Validated BIN/ELF pairs

The current PlatformIO build outputs and exported canonical files have matching hashes. Embedded-ELF identity and image metadata were validated in the recorded November 11 build; no rebuild was done to address older hash differences.

| Device | Canonical app-only BIN | BIN bytes / SHA-256 | Matching ELF | ELF bytes / SHA-256 | Build log / SHA-256 |
|---|---|---|---|---|---|
| X4 Pro | `artifacts/fresh-20261111/folio-nooir-v1.6.6-x4pro-EXPERIMENTAL.bin` | 5,671,104 / `0a0b5bb6eaa47ec4cdacc2a6af7f1d2a7166ff913658d86c555aac23aaa69ba9` | `artifacts/fresh-20261111/folio-nooir-v1.6.6-x4pro-EXPERIMENTAL.elf` | 86,746,476 / `bd768427c55b500a87b2ffe3a39542a7053e102139b884ac103a9224765017e2` | `<prior local archive>` / `ed32d1a71b09411251e8a192392025654c94948a40cb6f32834670a3369c4b5a` |
| X4 Classic | `artifacts/fresh-20261111/folio-nooir-v1.6.6-x4classic-EXPERIMENTAL.bin` | 5,676,288 / `a1ece7c1897ab39ac24c6e30d0e0331b29a62925d28fcf52657d39cb92dcabab` | `artifacts/fresh-20261111/folio-nooir-v1.6.6-x4classic-EXPERIMENTAL.elf` | 86,770,716 / `bc412ce4b3587fe6248b80aa5c51793704f7e2d8b228a68c3ed1ccd44549e44c` | `<prior local archive>` / `642efa96b0a295f7387c42da764766ac1bd67bc46e505fd6f9e447df52babe53` |

Both builds identify as ESP32-S3, use the separate Pro/Classic device macros, 16 MiB DIO flash at 80 MHz, configured 8 MiB OPI PSRAM, and the unchanged v1.6.6 partition table. The Classic touch capability is off; Pro touch is on. These app-only images remain experimental and are not approved for physical flashing.

### Preserved historical and emulator-only artifacts

All files below and their manifest sidecars remain preserved. They are distinct export generations; identical bytes are duplicates, and different hashes remain historical differences. No attempt was made to rebuild or reconcile them.

- Older Pro app-only image: `artifacts/Folio-Nooir-v1.6.6-X4PRO-EXPERIMENTAL-NOT-FOR-FLASHING.bin`, SHA-256 `7e4ac1c63a24005383a7ebf2a63fd988a96bbb1bd421c990c334e5466e800494`; its matching historical ELF was not found.
- Older Classic app-only image: `artifacts/Folio-Nooir-v1.6.6-X4CLASSIC-EXPERIMENTAL-NOT-FOR-FLASHING.bin`, SHA-256 `3309e364639d53ffe1602befb6b2c9fc62e66d088e0bc383833e2cf0c55f804a`; its matching historical ELF was not found.
- Preserved collision-suffixed exports: Pro `-2` and `-3` each hash `5c261706d52d35b73879ca65918fb012f36aa65dcdf44b24d8f51251d9b011dc`; Pro `-4` is byte-identical to the fresh Pro BIN; Classic `-2` hashes `a1d73922e1c0c1bf3764e37dc5e37464fb945a1e34050956ac35b47105b8b33c`; Classic `-3` is byte-identical to the fresh Classic BIN.
- Quarantined C3 `gh_release` intermediate (not the official v1.6.6 release and not an S3 image): `artifacts/QUARANTINED-Folio-Nooir-v1.6.6-C3-gh_release-intermediate-NOT-OFFICIAL-RELEASE-NOT-FOR-S3-NOT-FOR-FLASH.bin`, 6,082,400 bytes, SHA-256 `5e05dfc31001aa27cf635f795c77b3447f1bfab70713ad522c850b6a64d6147e`.
- Both composed 16 MiB Pro full-flash images remain QEMU-only and **NOT FOR PHYSICAL FLASHING**: earlier image SHA-256 `26ae6518b77cf8c268679f64fd40754212fb1cb6f84f3cc838223f5e18eb39cd`; fresh-build image SHA-256 `b8389fa4e55be012411a6e5bac9e6a10724e04903b9dbbb0e8764023a61c392d`.

### Remaining blockers and restart conditions

Keep these items explicitly open: physical Pro and Classic boot; physical panel/controller and refresh verification; Pro GT911 touch/Home and swipe behavior; Classic buttons on the actual unit; SDMMC/power sequencing and read/write; real PSRAM training and sustained memory behavior; deep-sleep current and wake; Classic firmware execution in a Classic-capable emulator or unit; browser/WASM integration; a dedicated Pro first-page screenshot; and safe external backup/recovery.

The experimental builds are **not physically flash-ready**. OTA operations and the normal SD update/recovery routes are compile-time disabled; OTA slots in the old partition table do not provide a usable recovery path. Any future hardware phase first needs a separately validated, board-matched read-only inventory, complete verified backup, external recovery procedure, and separate authorization before any device write. Never use either QEMU-only full-flash image on hardware.

Resume this workstream only when an X4 Pro/Classic unit is available for an explicitly scoped hardware validation, or when the Web Emulator workstream supplies a concrete integration requirement. At restart, choose host-simulator WASM versus real Pro S3 guest emulation explicitly; do not infer Classic compatibility from Pro results. The board interface/emulator summary is in `docs/WEB_EMULATOR_S3_COMPATIBILITY_HANDOFF_2026-11-11.md`.
## 2026-11-13 GitHub source backup — PAUSED

**Workstream status: PAUSED — awaiting physical hardware testing or a concrete Web Emulator integration requirement.** This section records the separate source-backup task after the earlier closeout; it does not supersede the technical validation limits below.

### Backup scope and review

The dedicated development branch is `codex/nooir-x4pro-x4classic-s3-port-20261113`, based on the official v1.6.6 source commit `b6d428a3187afc25d434fcb475e9ab436099c1ba`. The reviewed scope contains the X4 Pro and X4 Classic S3 profiles and guarded application/HAL changes, native simulator/QEMU compatibility work, artifact safety checks, port handoff, source-delta manifest, and the Web Emulator compatibility handoff. The original C3 profile and partition CSV are inherited unchanged. The branch contains no v1.6.7 development tree and no standalone Web Emulator implementation.

The `freeink-sdk-s3` dependency is represented by a gitlink to `Free-Ink/freeink-sdk` revision `5e94fe7480f019c89fbf691aef87523eb1b46704`. Its local snapshot matched the pinned upstream contents across all 1,034 files. The SDK's MIT license and notices are in that pinned repository.

The v1.6.6 base `freeink-sdk` gitlink points to `7bd6aebe9b40198d7dddf455400cee9225430726`, which the configured `toshio2011/freeink-sdk` remote and the current `Free-Ink/freeink-sdk` remote both reject as unavailable. That inherited gitlink is preserved without substitution. The exact legacy SDK snapshot remains local at `<prior local archive>`; a fresh checkout cannot initialize that legacy dependency until its exact source is recovered or the dependency is deliberately reconciled. This does not invalidate the already completed builds, but it limits a clean remote rebuild.

No experimental BIN/ELF, QEMU full-flash image, build directory, cache, temporary SD image, raw log, screenshot, backup archive, provenance ZIP, or private file is part of the branch. Their identities and validation evidence remain documented in `PORT_SOURCE_DELTA.json`; the actual artifacts and raw evidence remain preserved locally under `<prior local archive root>`. Local paths in these handoffs use `<prior local archive root>`, `${WINDOWS_TEMP}`, and `<prior user-home>` tokens to avoid publishing machine-specific user paths.

### Reconciled validation checkpoint

- **X4 Pro firmware-in-QEMU:** exact fresh Pro BIN/ELF on eink-qemu 0.9.2 `x4pro`, Reader run04 **27/27**. The record covers app startup, Nooir logs, PSRAM allocator, X4 Pro profile, Home/Library, EPUB Reader rendering, next/previous key turns, Reader exit, progress save, and reopen at saved progress. Run JSONL SHA-256: `072fc25e9f691724555b43cca8065fb7a842d5e68023f0b07791abe0bdc3f1e2`. The separately retained screenshot is not a dedicated first-page capture; synthetic swipe and deep sleep/wake remain unconfirmed. This is emulator evidence only.
- **X4 Classic SDL2:** host simulator replay passed Home/Library, EPUB render, page 0→1, exit, and progress/book-state/statistics writes. Log SHA-256: `562ec89ace26042898ed691406e4870ced1a3cc40bfd5a2689bf535ca982d4d2`. It does not execute the Classic S3 BIN; progress reopen after a simulator restart and all physical behavior remain unconfirmed.
- **Physical validation:** none. No Pro or Classic was flashed or probed. OTA and ordinary SD update/recovery routes are disabled in these experimental profiles, so they are not physically flash-ready without a separately validated external backup and recovery procedure.

### Remaining blockers and restart conditions

Keep physical Pro and Classic boot, board/panel identification, PSRAM training, physical SDMMC and GPIO, Pro touch/swipe, Classic buttons, display/power sequencing, deep-sleep/wake, Classic firmware execution, dedicated Pro page-1 capture, and safe external recovery open. Restart only when a correctly identified physical unit is available for a separately scoped validation, or when the Web Emulator thread provides a concrete integration requirement. Do not infer Classic firmware compatibility from Pro QEMU or SDL2 results. Any future device write still requires separate authorization and verified board-matched backup/recovery prerequisites.

Remote branch verification and commit identity will be recorded here after the push is confirmed.
## 2026-11-24 integrated v1.6.7 S3 upgrade checkpoint

### Scope, provenance, and preservation

This branch upgrades only the experimental X4 Pro / X4 Classic ESP32-S3 port. Its base is the integrated Nooir 1.6.7 candidate `5696a555f9f741e8b80c7360d26a74129750610d`, built on firmware source revision `ad0f269d13aed74d535c619588e1b3bde4f4ecbc`. Port commits through `a6de722635b0ade901b31a1457ef9ae7cc248509` add separate S3 profiles, target identity, S3 SDK compatibility, upload/firmware-update protection, and compatibility guards for BLE APIs unavailable in the S3 stub. The host-simulator compatibility edits are restricted to native simulator profile and shim files; they do not alter the firmware candidate bytes.

The branch is `codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124`, based on `codex/folio-nooir-1.6.7-integrated-20261120`. The original X4 C3 release source, the separate `_04` BLE milestone, MihonNooir, standalone Web Emulator source, the v1.6.6 isolated port, and its preserved firmware remain outside this worktree and were not intentionally edited. No board was flashed; nothing was merged, released, or deployed.

### Device profiles and build identities

Both builds used PlatformIO Core 6.1.19, PIO Arduino ESP32 platform 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, esptool 5.1.2, and Xtensa toolchain 14.2.0+20251107. The board definition is `esp32-s3-devkitc1-n16r8`, MCU ESP32-S3, 16 MiB DIO flash at 80 MHz, `dio_opi` memory mode with 8 MiB OPI PSRAM configured, and the unchanged `partitions.csv` SHA-256 `98e02c50532c388d85cc3b7c96d004142dc713b23368d293c881ecdcb419e44e`. The build app slot is 6,553,600 bytes; app0 is at `0x10000`, app1 at `0x650000`.

| Target | PlatformIO env / identity | Touch | Build result | App BIN (bytes; SHA-256) | Matching ELF (bytes; SHA-256) |
| --- | --- | --- | --- | --- | --- |
| X4 Pro | `nooir167_x4pro`; `Folio Nooir X4 Pro`; `1.6.7-x4p-exp-no-flash` | on | success, 230.68 s | `FolioNooir_1.6.7-X4Pro-Experimental.bin`; 5,694,720; `3e47ba8ce10901e5a037ecfcd75443615707882e7d2c32856949ba341868d7d5` | `FolioNooir_1.6.7-X4Pro-Experimental.elf`; 87,599,692; `8a123c4a2c636585214af964bcb03abc90f60db1db28e87b12a1e1475200adcb` |
| X4 Classic | `nooir167_x4classic`; `Folio Nooir X4 Classic`; `1.6.7-x4c-exp-no-flash` | off | success, 352.23 s | `FolioNooir_1.6.7-X4Classic-Experimental.bin`; 5,699,376; `c4bf429556c15d1eccc92343352395f3dc36e90634569a17258f48fa4fc9cb10` | `FolioNooir_1.6.7-X4Classic-Experimental.elf`; 87,623,700; `564b1e53a916f7d1aceba1faae6a0b1697f06b21b5b05eb2467b8541ad5480c7` |

The image metadata identifies ESP32-S3, 16 MiB, DIO/80 MHz and the per-device project/version strings. Image checksum and validation hash pass; the embedded ELF hash matches the separately preserved ELF. The application uses 86.9% (Pro) and 87.0% (Classic) of the configured build slot. Static RAM is 67,164 / 327,680 bytes (20.5%). These are application-only experimental candidates, not complete physical flash images and not validated for a retail board's bootloader or partition map.

Successful firmware build logs are `<prior local archive>` (SHA-256 `f528d95935ee3605b779d20411cb16f9c136ef4f2ce725c4806f6c2873718e0a`) and `<same local evidence folder>` (SHA-256 `36db066685717cfc48492bcd3620c016442ca7a949b2d16f2b29449fde5bfbcb`). Pro warnings: Windows long-path support disabled and an existing `Rect` explicit-constructor conversion warning. Classic also reported wolfSSL macro redefinitions and deprecated WebSockets `NetworkClient::flush()`; the serial retry succeeded. Earlier failed attempts are retained as separate logs and did not replace either successful artifact.

All build outputs and caches are under `<prior local archive>`. BIN/ELF pairs, successful logs, test logs, QEMU full-flash, virtual SD, and run evidence are preserved there. Build manifests are local-only and identify the images as experimental / not for flashing.

### Feature scope and firmware-update safety

The shared Nooir 1.6.7 application source comes from the integrated 1.6.7 base. It carries the integrated Reader/EPUB and styling changes, progress/cache behavior, recent/finished shelf work, Main/Folio Lite themes, settings/device information, achievements, XTC/XTCH/CBZ support, and existing Web UI code. See `docs/PORT_1.6.7_FEATURE_PARITY.md` for the included source lineage, device capability switches, and validation boundaries. A feature being present in common source is not evidence that the relevant physical S3 path was tested.

The profiles intentionally compile BLE HID host, USB MSC, frontlight and warm light out. `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1` causes OTA update check and install to return without selecting or writing a generic release image. Separately, `NOOIR_DISABLE_FIRMWARE_FLASHING=1` makes `FirmwareFlasher::validateImageFile()` and `flashFromSdPath()` return `FLASHING_DISABLED`; the SD update/recovery UI may still be present, but does not reach an image write through these APIs. This guard does not establish a working recovery path. Keep both restrictions until a separate backup/recovery procedure has been validated for the exact physical model and partition map.

### Pro exact-build QEMU validation

Native eink-qemu 0.9.2 ran the exact new Pro BIN/ELF on machine `x4pro`, panel `uc8279-68`, USB Serial/JTAG, with the virtual power-hold workaround set to 50,000 guest milliseconds. The virtual SD image is a synthetic 2050 MiB card containing a small multipage EPUB. The app starts with the expected Pro identity; serial evidence shows PSRAM allocation, SDMMC mount, display initialization, Home, Library, and Reader startup.

Run01 passed 27/27 scripted checks. Run02 timed out on a later input after the guest had entered the low-power timer path; no crash or panic was recorded. Run03 used the shorter post-boot wait and passed 30/30 checks: EPUB open/render, forward/back page keys, exit to Library, progress save, reopen at saved progress, then navigation/exit. The reopened-page screenshot hash matched the prior page screenshot. Heap snapshots showed no corrupt blocks; Pro QEMU reported about 8.24–8.29 MiB free PSRAM across Home/Reader/exit. The only logged errors were expected absent optional emulator IMU and default virtual NVS values. These are QEMU-only results. Deep sleep/wake, physical PSRAM training, physical SDMMC/GPIO/panel/touch/power behavior, and retail bootloader compatibility remain unverified.

The 16 MiB QEMU image `Folio-Nooir-v1.6.7-X4PRO-QEMU-ONLY-NOT-FOR-PHYSICAL-FLASH-16MiB.bin` has SHA-256 `08b2e69602d8790a13bcab1c39f39d481194298516bb3a2904c6804e09d78c77`. It was composed for emulator use from the matching Pro build's bootloader at `0x0`, partition table at `0x8000`, and application at `0x10000`, then supplied as a whole dump to QEMU (`flash.kind=dump`, partitions from that dump). Its label is literal: **QEMU ONLY — NEVER FOR PHYSICAL FLASHING**. To reproduce, use the matching build's own `bootloader.bin`, generated partition binary and Pro app BIN; place them at those build offsets into a newly zero-filled 16 MiB image with the eink-qemu 0.9.2 `flash` subcommand for machine `x4pro`; verify every input hash and the final image hash before running. Do not pass this combined image to a hardware flasher.

Retained evidence paths: `<prior local archive>`, `<same local evidence folder>`, `<same local evidence folder>`, and the matching `logs\qemu-pro-v1.6.7-run0*-cli.log`. Run03 `run.jsonl` SHA-256 is `0651acab8a6f2328f6ff9f9a4e80d70d7aa6ee6c88d97e17b3172f997bcd0bc8`; `console.jsonl` SHA-256 is `6c1582f073c3c4501de6d9820bec67ea60806ad5fa4b26999a7a2ded961cba0a`.

### Classic host simulation and other software tests

The 1.6.6 Classic SDL2 replay remains historical host-application evidence. The new 1.6.7 Classic result below is also host-only: it does not execute the Classic S3 BIN. The focused build used Ubuntu 24.04.4 WSL/WSLg, SDL2 2.30.0, and PlatformIO Core 6.1.19 with local source/cache/output paths. The separate `simulator_nooir167_x4classic` profile reports touch disabled; the scripted run used buttons only. Its 1 MiB synthetic heap is not physical PSRAM. There is no Classic eink-qemu machine. Host simulation cannot validate S3 boot, SDMMC, panel, PSRAM, GPIO, electrical behavior, sleep/wake or recovery.

`python -m unittest discover -s test\python -v` passed 5/5 (`logs\python-unit-tests-v1.6.7.log`, SHA-256 `6a1c297a15fae36809977c3afaaab01f93319531162f54a29385f72120f67ccd`). A full `pytest test -q` attempt did not run because pytest is absent from the isolated Windows environment (`No module named pytest`); it was not installed globally. No firmware rebuild followed the two successful firmware builds. The Classic host-simulator compile is separate from those firmware artifacts.

### 1.6.7 Classic SDL2 validation results

The `simulator_nooir167_x4classic` native host build completed successfully in Ubuntu 24.04.4 WSL/WSLg with SDL2 2.30.0 and PlatformIO Core 6.1.19. It took 878.87 seconds and produced `.pio/build/simulator_nooir167_x4classic/program` (15,335,496 bytes; SHA-256 `036bab3fff5d47f627b641358d372463b0486b908efb475e0b8bc1c358b86ec7`). Build log: `<prior local archive>` (5,868 bytes; SHA-256 `95d31df35b618664c71fd4dea8b7643c112b1c9994206e87eb98a4dbdfe456bb`). This host executable is not the Classic ESP32-S3 firmware BIN.

A fresh folder-backed virtual SD run used the synthetic EPUB `<prior local archive>` (1,243 bytes; SHA-256 `c8e8de68968636258d0417b2ca059ec993f88f4c1d6d82779f91dca2cfbb68bc`). It reached X4 Classic identity, Home/RecentBooks, Library, EPUB open, Reader page 0, next page 1, previous page 0, Reader exit and RecentBooks return. Logs show `progress.bin` saves on page renders plus `recent.json`, `book-states.json` and `reading-stats.json` writes on exit. The process exited 0. WSLg emitted non-fatal libEGL/ZINK device warnings; SDL rendering and BMP capture succeeded. A process-restart reopen at saved progress was not tested. One TOC warning belongs to the small synthetic EPUB; its pages rendered.

Input was buttons only: `2400:LEFT;10000:DOWN;11500:ENTER;15000:DOWN;17000:UP;19000:ESCAPE;23000:QUIT`. Run log: `<prior local archive>` (23,869 bytes; SHA-256 `ca7f741377928d0ada78b2e9ca8d297a63ef40a72d18bcb46064d6d28df207df`). BMP screenshots are 480×800 at `<prior local archive>`: `library.bmp` and `book-selected.bmp` share SHA-256 `bbc8faf62e8837bda92b30f6d3c5551670d4d1db1615e3afcaef1c8dae544c52`; `reader-page0.bmp` and `reader-previous.bmp` share `681e17e852ccfe02e7f68faa38f0c1e4504894c1c82d64dd94e8482d6e3701fd`; `reader-page1.bmp` is `3db4f98dfb1ed3c0b1158b99b30bed310bd7ef8e234f93b34192d9d0c2584eca`; `after-exit.bmp` is `e27b5b8e52bb4d2169547bf442577e9ba4f512a73b08e32e5331d89d6c10f5f4`.

Earlier 1.6.7 attempts are preserved but are not counted as Reader passes: the first used a premature key sequence and captured no screenshots; the next used an EPUB nested under a `books/` folder and selected that folder. Run04 corrected the fixture to place the EPUB at virtual-card root and is the passing evidence above. These outcomes are not firmware defects.
### Environment note and remaining checks

A prior attempted PIO command was issued from the C: conversation directory and failed before starting a project build because it could not find `platformio.ini`. During an earlier cache-copy step, existing `<prior user-home path>` and `<same local evidence folder>` directories were involved; they were left intact, and it is not possible to prove whether copy metadata/content changed. No firmware/source/build output was intentionally produced on C:. Subsequent work used the isolated local worktree, local caches, local build logs and local outputs. Do not recreate or depend on the deleted C: workspace.

Before any future physical bring-up, separately verify exact board/revision and bootloader/partition map; create and validate a full backup/restore and recovery method; use a current-limited supply and serial capture; confirm PSRAM training, profile, panel/rotation/refresh, SDMMC, Pro touch or Classic buttons, power rails, sleep/wake, and sustained EPUB/XTC/XTCH/CBZ/progress behavior. No physical flashing is authorized by this handoff.

## 2026-11-24 GitHub source backup — verified

The reviewed source and documentation are backed up on [`codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124`](https://github.com/toshio2011/folio-nooir/tree/codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124). The first pushed source checkpoint is commit `99e59f729bab898bacfef24457e15ce4dd9a1046` ([commit](https://github.com/toshio2011/folio-nooir/commit/99e59f729bab898bacfef24457e15ce4dd9a1046)). Fetch verification matched the remote ref to that commit and confirmed the port handoff, source-delta, Pro/Classic S3 profiles and compatibility files were present.

This is a development source backup only. No pull request was created, and nothing was merged, released, deployed or flashed. The experimental Pro/Classic BIN/ELF pairs, successful firmware build logs, QEMU-only full-flash image, QEMU and SDL2 logs/screenshots, virtual SD fixtures and build caches remain local under `<prior local archive>`; they were not added to Git. Two RTL test BMP fixtures inherited from the 1.6.7 base are unchanged; no simulator screenshots or generated port binaries were committed. The S3 FreeInk SDK remains a gitlink at `5e94fe7480f019c89fbf691aef87523eb1b46704`.

The backup does not change the remaining physical requirements. Do not consider either image flash-ready until a board-matched full backup and external recovery procedure have been validated. Resume hardware work only with an explicitly scoped test and separate approval for any device write; the Web Emulator source remains outside this branch.


## 2026-11-24 end-of-day checkpoint — PAUSED

**Workstream status: PAUSED — resume from this local checkout only.** Authoritative workspace: `<prior-local-archive>`. Branch: `codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124`. Protected source checkpoint before today’s source/doc commit: `be3f218988ca3e874d68f6d777165be3c521fac4`. S3 SDK checkout: `995d9bd523b9c45b18710bca17a3158ce724a7f4`.

### Reference revisions

- CrossPoint Reader: `92e8714a332c2c1903ea93290cf0b9b4f6f6697c`; FreeInk SDK pin `995d9bd523b9c45b18710bca17a3158ce724a7f4`.
- CrossInk: `9914146eeae7b46b300f475a16c32426fc02ec1f`; FreeInk SDK pin `699370183fa3a0e33c9cb83a36f701bbb6022095`.

### Implemented or investigated in this working tree

- **USB Drive / MSC (Pro and Classic):** new USB Drive activity and mode selection; syncs files, releases SD font handles, unmounts/detaches the filesystem before raw block-device ownership; handles host wait, eject, disconnect/suspend hint, I/O/startup error, and then reboots to remount/re-index. USB transfers are split into at most 16-sector batches with a cooperative yield and conditional current-task watchdog reset. USB OTG-to-Serial/JTAG restoration follows the pinned CrossPoint handoff helper. Existing Wi-Fi Web UI transfer routes remain. The host MSC callback/lifecycle harness passed against the pinned SDK source patched into a local temporary copy; it covers bounds, large reads/writes, partial sectors, watchdog subscription behavior, eject/disconnect, and startup/I/O failure. It does **not** test TinyUSB, SDMMC, or a real host/device. The firmware build did not reach C++ compilation; device runtime remains unverified.
- **Pro frontlight:** Pro-only persistent on/off, brightness and warmth settings; initializes/restores after accepted wake and parks LED pins before deep sleep. No physical LED/PWM, temperature or sleep/wake test. Warm/cool channels are from the Pro profile. Classic has these controls disabled.
- **Pro touch:** existing application input routes provide Home/Library/Settings/list touch and Reader tap/swipe page-turn paths for EPUB, XTC/XTCH and CBZ, behind the Pro touch capability. This checkpoint adds no new configurable gesture/tap-zone system, accidental-touch filter, or capacitive Home validation; coordinate transforms and all physical GT911 behavior remain open.
- **Classic controls:** Classic touch/light remain disabled; existing SDK/profile button mapping and shared remappable front-button controls are retained. Physical button timing, shortcuts and orientation behavior remain untested.
- **Shared S3:** ESP32-S3 profiles use the board-matched one-bit SDMMC profiles, PSRAM-backed framebuffer, OPI PSRAM settings, shared panel/display abstraction, battery/RTC/IMU and sleep plumbing. Previous Pro QEMU evidence showed the earlier certified build’s profile, PSRAM allocator, display/Home and virtual SD; it is not evidence for this unbuilt source state. Classic firmware execution has no Classic QEMU machine.
- **Fonts:** Nooir still provides built-in fonts and `.cpfont` SD fonts. Native TTF/OTF runtime rendering has **not** been ported. CrossPoint’s FreeInkFont/FreeType adapter is PSRAM-gated and substantially changes registry, renderer, cache and shaping ownership; treat scalable TTF/OTF as open implementation work, not parity.
- **BLE:** S3 BLE HID remains explicitly disabled in both profiles. No NimBLE central feasibility/build/runtime test was performed. Do not carry C3 BLE thresholds, SPI-array changes or SDK patches into the S3 port without a separate compatibility audit.
- **Updates/recovery:** `NOOIR_DISABLE_FIRMWARE_FLASHING` now defaults safely to off for legacy profiles and is wired into S3 OTA availability/install, update menu routes, boot recovery route, and the SD flasher’s validation/write APIs. The experimental-build guard remains too. These settings protect software entry points; they do not provide recovery. Experimental builds remain not flash-ready without an independently verified model-specific backup and recovery method.

The complete per-model comparison is in `docs/PORT_1.6.7_FEATURE_PARITY.md`. All source changes are experimental and unbuilt; review status is not device compatibility evidence.

### Today’s build/test outcome and preserved artifacts

- The USB MSC host test passed. Log: `<prior local archive>`; SHA-256: `433b2a68f1b1c94e39ab477bd04687a8366037cbac8739df694917778fbf0dc4`.
- Existing Pro firmware-in-QEMU evidence remains historical: exact earlier Pro pair, eink-qemu 0.9.2, run03 30/30 Reader checks; the earlier run01 27/27 is also preserved. Classic SDL2 run04 remains a host-only pass for Home/Library/EPUB page turns/exit and persistence writes. Neither simulator was rerun against today’s source.
- Pinned SDK host runner attempts did not reach test compilation: the checked-in `.sh` files use CRLF and the WSL launch/normalization attempt failed at the shell wrapper. Do not interpret as SDK test failures; use a correctly normalized temporary runner next time.
- The Pro build attempt did not reach application compilation. PlatformIO’s Windows Python output thread raised `UnicodeEncodeError` under CP1252 while emitting a Unicode progress line. It was interrupted safely; Classic build was not started. Failed log preserved at `<prior local archive>`; SHA-256: `89a02f9d033b3066974b2f8c2c992f1ed7ef281d875a09be562a055ce8fe6796`. No new BIN, ELF or manifest was exported. Do not rerun with the same console encoding. The temporary cache/build output directory is `<prior-local-archive>`; it contains only a PlatformIO config/checksum marker and is preserved.
- The temporary `platformio.local.ini` override was restored to the original local `build-cache` path; the generated patch was removed from the FreeInk SDK checkout, which is clean at the pin above. No preserved firmware artifact was overwritten.

Certified old pairs were re-hashed before the attempted build and remain unchanged:

| Device | BIN bytes / SHA-256 | ELF bytes / SHA-256 |
|---|---|---|
| Pro | 5,694,720 / `3e47ba8ce10901e5a037ecfcd75443615707882e7d2c32856949ba341868d7d5` | 87,599,692 / `8a123c4a2c636585214af964bcb03abc90f60db1db28e87b12a1e1475200adcb` |
| Classic | 5,699,376 / `c4bf429556c15d1eccc92343352395f3dc36e90634569a17258f48fa4fc9cb10` | 87,623,700 / `564b1e53a916f7d1aceba1faae6a0b1697f06b21b5b05eb2467b8541ad5480c7` |

They remain at `<prior local archive>` and are not part of Git.

### First steps on resumption

1. Confirm branch, local source/docs changes, protected artifacts and the restored local PIO config; do not touch the preserved `build-cache` or any protected build-cache folder.
2. Run PlatformIO only after setting process-local `PYTHONIOENCODING=utf-8` (or use the already configured local WSL environment), with a fresh local build/cache/output path. Build Pro and Classic separately; preserve logs and export new, distinctly named BIN/ELF pairs without modifying the certified pairs. Do not flash.
3. If builds succeed, inspect metadata/slot fit/hashes, then validate exact Pro firmware in QEMU and the Classic host simulator; clearly label host versus firmware execution. Keep physical, deep-sleep, touch/swipe, Classic firmware execution and recovery checks open.
4. Resume the native TTF/OTF integration investigation only after these builds and documentation are reviewed; it is a significant renderer/font-cache port, not a quick dependency toggle.


## 2026-11-25 end-of-day feature-parity checkpoint — PAUSED

Authoritative workspace: <prior-local-archive>
Branch: codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124
Source HEAD at start: dc123febde5ab7393d64a83aa3fdf500d5f89316. The reviewed source/checkpoint commit is 97b6b291685b692e23dd797f6cada5347e891045; the verified-backup note commit is c7551a8daf5bbe9957a2c53529c8bf8ae91bfab4.

### Safe stop and Git state

The only active firmware build was allowed to finish. It exited failed after 12 minutes 20 seconds and its wrapper completed cleanup. No build, test, simulator, QEMU run, flash, or source investigation is running now. The wrapper restored platformio.local.ini (SHA-256 DB9DA19691325ABE1DC3F06B05A29E738B7CF3360D00EDCF7F37ED345FD793BA), the patched SDK USB source (SHA-256 E7A167602BFD3DBE9FF5A7DF08A987671C47BEDC46AA44C6BD28FBDDF3720B6C), and generated root configuration files. The migration archive and shared/global PlatformIO installation were not changed.

At the start, tracked changes were limited to platformio.ini; Git also reported one pre-existing generated build-cache directory as untracked. That cache remains local and was not staged. The reviewed closing commit contains only platformio.ini, PORT_HANDOFF.md, PORT_SOURCE_DELTA.json, and docs/PORT_1.6.7_FEATURE_PARITY.md. It contains no BIN/ELF, cache, raw log, private file, temporary SD image, or screenshot. The source/checkpoint commit and the follow-up verified-backup note were both pushed without force and fetched back. At the second verification, local and remote heads both matched c7551a8daf5bbe9957a2c53529c8bf8ae91bfab4. The source checkpoint is [97b6b291](https://github.com/toshio2011/folio-nooir/commit/97b6b291685b692e23dd797f6cada5347e891045); the verified-backup note is [c7551a8d](https://github.com/toshio2011/folio-nooir/commit/c7551a8daf5bbe9957a2c53529c8bf8ae91bfab4). Both are on the [dedicated S3 development branch](https://github.com/toshio2011/folio-nooir/tree/codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124). Tracked files were clean at that verification; the generated build cache remains untracked and local.

### Feature parity state

| Area | Current implementation / evidence | Status and remaining work |
|---|---|---|
| USB Drive / MSC, both models | USB Drive UI and SD ownership handoff are present in source. The host lifecycle harness passed on 2026-11-24 (log SHA-256 433b2a68f1b1c94e39ab477bd04687a8366037cbac8739df694917778fbf0dc4). Today's clean Pro build compiled the MSC translation unit before failing in HalStorage.cpp. | Partially implemented; firmware unverified. Fix StorageLock class visibility/definition, then build both profiles. TinyUSB enumeration, real host transfers, SDMMC exclusivity and eject/remount require hardware validation. |
| X4 Pro touch and gestures | Pro identity enables touch and existing UI routes. Gesture zones/tuning and GT911 behavior are not proven by the preserved QEMU tests. | Partially implemented; physical touch/swipe untested. Check mapping, rotation, accidental touches and swipe/page-turn on the Pro. |
| X4 Pro frontlight and warmth | Pro-only persistent on/off, brightness and warmth settings plus wake initialization and sleep pin parking are present in source. | Source only; not built in this checkpoint and not hardware tested. Confirm pins, PWM/channel mapping, warmth range, persistence and sleep/wake behavior. |
| X4 Classic buttons and shortcuts | Separate touch-disabled Classic profile and existing button/shortcut mappings remain. Prior SDL2 replay passed keyboard-driven Library/EPUB/page/exit flow. | Host simulation only. Physical key GPIO, polarity, timing, long press, orientation and shortcuts remain open. |
| SDMMC and storage | Per-board SDK storage profiles remain separate; USB mode attempts exclusive raw SD ownership. Prior Pro QEMU used virtual SD; the Classic host simulator used a folder-backed virtual SD. | Emulated/host behavior only. No physical card, bus timing, card-detect or USB/filesystem ownership test. |
| Display and framebuffer | Board-specific display profiles and shared framebuffer path remain; the preserved Pro QEMU image rendered Reader pages. | Older Pro QEMU artifact only. Panel/controller revision, full refresh, rotation, ghosting, contrast and Classic S3 output remain open. |
| PSRAM | Both firmware profiles request 8 MiB OPI (dio_opi). Older Pro QEMU Reader runs reported roughly 8.24–8.29 MiB free PSRAM and zero corrupt blocks. | QEMU evidence only for the preserved older Pro BIN. Today's source produced no firmware image. Physical PSRAM training and allocation behavior remain open. |
| Power management | Existing sleep paths remain; new Pro light state is parked/restored around sleep/wake in source. QEMU run02 previously timed out after entering its low-power timer path; the recorded cold boot uses a 50,000 ms virtual Power-hold workaround. | Partially implemented; physical behavior open. Deep sleep, wake buttons, rails, current draw and repeated wake cycles are untested. Do not repeat the long QEMU wait pattern that timed out. |
| CrossPoint / CrossInk references | CrossPoint Reader 92e8714a332c2c1903ea93290cf0b9b4f6f6697c with FreeInk SDK 995d9bd523b9c45b18710bca17a3158ce724a7f4; CrossInk 9914146eeae7b46b300f475a16c32426fc02ec1f with SDK 699370183fa3a0e33c9cb83a36f701bbb6022095. | Reference-reviewed. These guide implementation; they do not certify Nooir or physical compatibility. |
| S3 BLE | BLE HID is disabled in both experimental S3 profiles. Existing C3-only compatibility stubs do not prove the BLE host stack works on S3. | Feasibility not tested; pending. Review upstream NimBLE/controller memory and coexistence needs before implementation. |
| Fonts and other device capabilities | Native TTF/OTF renderer/registry/cache integration remains unimplemented. Battery/RTC, orientation/IMU, panel detection/refresh, sleep, physical storage and recovery are device-specific gaps. | Pending or unverified. Keep Pro and Classic definitions isolated; shared UI source is not proof of hardware support. |

### Build and test record

The previous successful Pro and Classic app-only pairs remain the last certified firmware outputs, unchanged:

- Pro: <prior-local-archive> 5,694,720 bytes, SHA-256 3e47ba8ce10901e5a037ecfcd75443615707882e7d2c32856949ba341868d7d5; matching ELF SHA-256 8a123c4a2c636585214af964bcb03abc90f60db1db28e87b12a1e1475200adcb.
- Classic: <prior-local-archive> 5,699,376 bytes, SHA-256 c4bf429556c15d1eccc92343352395f3dc36e90634569a17258f48fa4fc9cb10; matching ELF SHA-256 564b1e53a916f7d1aceba1faae6a0b1697f06b21b5b05eb2467b8541ad5480c7.
- These images use separate ESP32-S3 profiles, 16 MiB DIO flash, 8 MiB OPI PSRAM configuration and unchanged 6,553,600-byte app slot. Their earlier successful logs and local manifests remain in the artifact folder. Neither pair contains today's later unbuilt feature-parity changes.

Last successful software evidence is historical to those prior source snapshots: Pro QEMU run01 27/27 and run03 30/30; Classic SDL2 Host Reader replay; USB MSC host lifecycle harness; Python artifact tests 5/5. QEMU and SDL2 were not rerun today and do not validate the current source or Classic S3 BIN. No firmware artifact was produced today.

Today's Pro build used a fresh PlatformIO Core at local\p\core, build root local\p\run, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, and Xtensa 14.2.0+20251107. Log: local\p\run\logs\build-x4pro-v1.6.7-clean-55.03.37-short-core-20261125.log. It failed after compiling the S3 TinyUSB/MSC path with five errors at lib/hal/HalStorage.cpp lines 120, 152, 161, 170, and 192: HalStorage::StorageLock is incomplete at the five lock instantiations. No artifact was exported to local\p\run\artifacts. Existing wolfSSL macro and FILE_READ/FILE_WRITE redefinition warnings were also emitted.

Earlier preserved attempts must not be repeated in the same form: stale .pio-link/dependency links resolved libraries from the migration archive and caused USBMSC/USB undeclared errors; fresh libdeps still reused an isolated PIO core missing generated sdkconfig.h; a clean core at a long path failed with Windows WinError 206. The successful mitigation was a fresh short-path core/build/libdeps under local\p\...; it exposed the separate source compile error above. Attempt logs and partial build outputs remain on local.

### Tomorrow's continuation, in priority order

1. Resume only in the authoritative local worktree and verify the dedicated branch push and working-tree state.
2. Inspect StorageLock declaration, definition and conditional compilation in lib/hal/HalStorage.h/.cpp; make the smallest correct source fix while preserving MSC lock semantics.
3. Build Pro and Classic separately with fresh local build/cache/libdeps directories and short Windows paths. Preserve prior certified pairs and use new output names/hashes.
4. Validate image metadata/slot fit, then run Pro QEMU against the exact new Pro BIN/ELF and rerun Classic SDL2 against current source. Keep the QEMU guest Power-hold workaround at 50,000 ms and use the known short timing.
5. Continue physical-only checks later: Pro touch/swipe/frontlight/warmth, Classic physical buttons, SDMMC/MSC ownership, panel, PSRAM training, deep sleep/wake, BLE feasibility and validated external backup/recovery.

No physical Pro or Classic was flashed. No bootloader/eFuse/security/partition data, original X4/C3 release, Web Emulator, Status Bar experiment, MihonNooir, migration archive, or shared PlatformIO environment was changed. OTA and ordinary SD recovery remain disabled in the experimental profiles; they are not flash-ready until a model-matched backup and external recovery process is independently validated.


## 2026-11-25 resumed validation note

The prior Pro compile showed five incomplete-type errors because the USB methods instantiated the nested HalStorage::StorageLock before its full class definition. The five USB method definitions were moved below the complete lock definition; method bodies and locking behavior were otherwise left unchanged. This is a source-level ordering correction, not yet a verified firmware fix. Next action is to rebuild Pro and Classic from the committed source on fresh local build/cache/libdeps paths, preserving the previous experimental pairs and using the existing PlatformIO 55.03.37 / Arduino 3.3.7 / ESP-IDF 5.5.2 toolchain. Do not flash either device.

## 2026-11-25 end-of-day closeout — PAUSED

Updated 2026-11-25. The X4 Pro / X4 Classic feature-parity workstream is paused at this checkpoint. No build, test, simulator, or emulator process remains running. Both requested firmware builds finished with compile errors; no build is still active. Nothing was flashed, merged, released, or deployed.

### Authoritative source and Git checkpoint

- Continue only in <prior-local-archive>
- Dedicated branch: codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124

- Source commit before this documentation closeout: 325f3ac8dc0bfcb1d5e81910052932a258567308. The remote branch matched this commit before the closeout edits.
- Before the closeout, the tracked tree had no modifications. One pre-existing generated build-cache directory was untracked at repository root; Git displays its Windows path with escaped characters. It was left untouched and is excluded from staging.
- This checkpoint changes only PORT_HANDOFF.md, PORT_SOURCE_DELTA.json, and docs/PORT_1.6.7_FEATURE_PARITY.md. Build caches, partial outputs, logs, prior binaries, and temporary root-state backups remain local and preserved.

### Latest build attempt — failed, no new artifacts

Both profiles used the pinned toolchain: PlatformIO Core 6.1.19 at local\p\core; Espressif32 55.03.37; Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2; Xtensa 14.2.0+20251107. Separate builds and dependencies were under local\p\run2.

- Pro: failed after 232.13 seconds. Log: local\p\run2\logs\build-nooir167_x4pro-v1.6.7-325f3ac8-20261125.log; 227,581 bytes; SHA-256 B1F72C8712D31015D83540D6A5BA07D8484C828834DD9EAFF7A9DBEE77C88234.
- Classic: failed after 240.66 seconds. Log: local\p\run2\logs\build-nooir167_x4classic-v1.6.7-325f3ac8-20261125.log; 237,509 bytes; SHA-256 2C9DA36698820EC7686723BC00059D5D3384BBD2BB540498E25B0242EF5CE1B0.
- Both stop compiling src/activities/network/UsbDriveActivity.cpp: line 27 calls missing SdCardFontSystem::releaseForStorage; line 110 calls missing MappedInputManager::consumePowerGesture. The committed StorageLock declaration-order correction allowed compilation to proceed farther, but did not fix these separate API mismatches. Do not add guessed no-op APIs; inspect the intended font release and input-edge handling before changing source.
- Non-fatal warnings include FILE_READ/FILE_WRITE redefinitions and wolfSSL macro redefinitions. Windows long-path support was also reported disabled.
- local\p\run2\artifacts contains no exported BIN/ELF. The partial build directories, dependencies, logs, and local\p\run2\generated-root-state are preserved. The temporary generated SDK/config changes were restored to their recorded originals.

### Preserved successful artifacts and evidence

The unchanged last successful v1.6.7 application pairs are in <prior-local-archive> Their hashes were recomputed at closeout:

| Device | BIN size / SHA-256 | Matching ELF size / SHA-256 |
|---|---|---|
| X4 Pro | 5,694,720 bytes / 3e47ba8ce10901e5a037ecfcd75443615707882e7d2c32856949ba341868d7d5 | 87,599,692 bytes / 8a123c4a2c636585214af964bcb03abc90f60db1db28e87b12a1e1475200adcb |
| X4 Classic | 5,699,376 bytes / c4bf429556c15d1eccc92343352395f3dc36e90634569a17258f48fa4fc9cb10 | 87,623,700 bytes / 564b1e53a916f7d1aceba1faae6a0b1697f06b21b5b05eb2467b8541ad5480c7 |

These pairs predate the latest feature-parity source. Preserve them unchanged; they do not certify the current source.

Last successful software evidence remains historical to its recorded source/artifact checkpoints:

- Exact preserved Pro BIN/ELF in native eink-qemu 0.9.2: Reader run01 passed 27/27; run03 passed 30/30, including EPUB open/render, forward/back navigation, exit, progress save, and reopening at saved progress. Run02 timed out after entering the emulator low-power timer path; no panic/crash was recorded. Retain the known virtual Power-hold workaround and the shorter run03 post-boot wait. QEMU does not prove physical behavior.
- Classic SDL2 host run04 passed Home, Library, EPUB open, next/previous page, Reader exit, and persistence writes. It used host key events and folder-backed storage; restart/reopen persistence and the Classic S3 BIN were not tested. There is no Classic QEMU machine.
- The USB MSC host lifecycle harness passed on 2026-11-24 (log SHA-256 433b2a68f1b1c94e39ab477bd04687a8366037cbac8739df694917778fbf0dc4). It does not validate TinyUSB firmware execution or physical SD ownership.
- The recorded Python artifact/unit checks passed 5/5 on their earlier source checkpoint. They were not rerun in this closeout.

### Feature parity and remaining gaps

The complete status table is in docs/PORT_1.6.7_FEATURE_PARITY.md. USB Drive/MSC is only partially implemented and current firmware compilation is blocked by the two missing APIs above. Pro touch/gesture routes and Pro-only frontlight/warmth persistence/sleep hooks are present in source but are not built at this checkpoint and have no physical evidence. Classic touch-disabled/button mappings and shortcuts remain in source; SDL2 key navigation is not physical button validation.

The profiles retain separate Pro and Classic device definitions. Both request 16 MiB DIO flash and 8 MiB OPI PSRAM. Earlier Pro QEMU evidence covers virtual SDMMC, display rendering, and emulator PSRAM allocation for the preserved BIN only. Physical SDMMC, panel revisions/refresh, PSRAM training, GPIO, buttons, Pro GT911 touch/swipes, frontlight channels, battery/RTC/orientation, rails, sleep/deep-sleep/wake, and USB host handoff remain unverified. S3 BLE is disabled and feasibility is untested. Native TTF/OTF integration is not implemented. OTA and ordinary SD firmware/recovery writes are guarded in these experimental profiles; neither is a validated recovery method.

Reference commits reviewed for implementation guidance: CrossPoint Reader 92e8714a332c2c1903ea93290cf0b9b4f6f6697c with FreeInk SDK 995d9bd523b9c45b18710bca17a3158ce724a7f; CrossInk 9914146eeae7b46b300f475a16c32426fc02ec1f with FreeInk SDK 699370183fa3a0e33c9cb83a36f701bbb6022095. These references do not certify Nooir firmware.

### Tomorrow's continuation, in priority order

1. Resume in the authoritative local worktree and confirm branch/remote state; keep the local generated cache excluded.
2. Inspect SdCardFontSystem cache/renderer cleanup and MappedInputManager/HalGPIO power-edge dispatch. Resolve the two UsbDriveActivity API mismatches with real semantics and minimal source changes.
3. Build Pro and Classic with the same pinned toolchain using new, short local paths and fresh per-profile build/cache/dependency directories. Use separately named outputs; never overwrite the preserved pairs.
4. Verify new image metadata, app-slot fit, BIN/ELF pairing and hashes. Run Pro QEMU only against the exact new Pro pair; use the established virtual Power-hold and short timing. Run the focused Classic SDL2 checks against current source, while labeling them host-only.
5. Continue hardware-only validation later with exact board revisions and an independently verified backup/recovery process. Keep touch/swipes, physical buttons, frontlight/warmth, SDMMC/MSC, panel, PSRAM, power/deep-sleep/wake, BLE, fonts, and recovery explicitly open.

No work was done on the original X4 release, Web Emulator, Status Bar experiment, MihonNooir, migration archive, or shared PlatformIO toolchain. No physical flashing is authorized by this checkpoint.

## 2026-11-25 final end-of-day checkpoint — PAUSED

Checkpoint recorded before 5:28 PM MYT. No build, test, simulator, QEMU, or emulator process was active when checked; nothing needed interruption. No new build or test was started for this closeout. No device was flashed; no release, merge, or deployment occurred.

### Authoritative source and working tree

- Continue only from <prior-local-archive> on branch codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124.
- Source baseline at checkpoint start: 82a669ba69475709dc21621c447620ca8e801055. The origin branch matched this revision before the documentation update.
- The only tracked local source edits at checkpoint start are src/SdCardFontSystem.cpp and src/SdCardFontSystem.h. They add an unbuilt releaseForStorage helper that releases interface and reader SD-backed fonts before raw storage handoff. The MappedInputManager::consumePowerGesture call remains unresolved. These source edits are deliberately excluded from the docs-only commit because they have not been compiled or fully validated.
- A standalone copy of the unfinished source diff is preserved at local\p\run2\handover\pending-usb-font-storage-fix-20261125.patch; SHA-256: 52305c0025bed8cd20d3a74c3b555ce1dbdf54e54f3a42389223cd9cba107030. The working-tree edits remain present. git diff --check reports trailing whitespace on two new comment lines; review and clean the patch before a source commit.
- A pre-existing generated build-cache directory remains untracked at repository root. It and all caches, partial outputs, logs, firmware, manifests, screenshots and local evidence are preserved and excluded from Git staging.
- This checkpoint commits only PORT_HANDOFF.md, PORT_SOURCE_DELTA.json and docs/PORT_1.6.7_FEATURE_PARITY.md.

### Feature-parity state

| Feature | Current status |
|---|---|
| USB Drive / MSC, both boards | Activity and handoff logic plus the 2026-11-24 host lifecycle harness exist. Current firmware is not build-certified. The last Pro and Classic builds failed on missing releaseForStorage and consumePowerGesture APIs; this local patch adds only the former and has not been rebuilt. TinyUSB enumeration, physical SDMMC ownership, host transfers, eject and remount remain unverified. |
| X4 Pro touch and gestures | Pro profile and existing touch routes are present. GT911 input, gesture tuning, rotation, accidental-touch filtering and physical swipes are untested. A prior QEMU swipe claim is unconfirmed. |
| X4 Pro frontlight and warmth | Pro-only persistent controls and sleep/wake hooks are in source. Current source is not build-certified; LED channels, warmth, power-cycle persistence and sleep/wake are untested on hardware. Classic light controls remain disabled. |
| X4 Classic physical buttons and shortcuts | Classic remains a separate touch-disabled profile with mapped controls and shortcuts. SDL2 used host keyboard events; physical button GPIO, polarity, timing, long press and orientation remain untested. |
| SDMMC, display, PSRAM and power | Per-board settings remain separate. Earlier Pro QEMU evidence covers virtual SD, rendered pages and emulator PSRAM for the preserved Pro pair only; Classic SDL2 used folder-backed storage. Physical SDMMC/MSC exclusivity, panel revisions/refresh, PSRAM training, framebuffer margins, rails, deep sleep, wake and current draw are open. |
| CrossPoint and CrossInk references | CrossPoint 92e8714a332c2c1903ea93290cf0b9b4f6f6697c with SDK 995d9bd523b9c45b18710bca17a3158ce724a7f4; CrossInk 9914146eeae7b46b300f475a16c32426fc02ec1f with SDK 699370183fa3a0e33c9cb83a36f701bbb6022095. These guide implementation; they do not validate Nooir or hardware. |
| S3 BLE | Disabled in both experimental profiles; feasibility and coexistence have not been tested. |
| Fonts and other device-specific features | Built-in and .cpfont paths remain; native TTF/OTF rendering is not implemented. Battery/RTC, Classic IMU/orientation, panel detection, power sequencing and model-specific recovery remain unverified. OTA and ordinary SD firmware/recovery writes are guarded; those guards are not a recovery plan. |

### Builds, tests and preservation

- Latest successful firmware outputs are the 2026-11-24 app-only pairs in <prior-local-archive> Pro BIN SHA-256 3e47ba8ce10901e5a037ecfcd75443615707882e7d2c32856949ba341868d7d5; ELF 8a123c4a2c636585214af964bcb03abc90f60db1db28e87b12a1e1475200adcb. Classic BIN c4bf429556c15d1eccc92343352395f3dc36e90634569a17258f48fa4fc9cb10; ELF 564b1e53a916f7d1aceba1faae6a0b1697f06b21b5b05eb2467b8541ad5480c7. Both use separate ESP32-S3 profiles, 16 MiB DIO flash, 8 MiB OPI PSRAM configuration and a 6,553,600-byte app slot. They predate current parity source; preserve unchanged.
- Latest Pro build failed at UsbDriveActivity calls to SdCardFontSystem::releaseForStorage and MappedInputManager::consumePowerGesture. Log: local\p\run2\logs\build-nooir167_x4pro-v1.6.7-325f3ac8-20261125.log; SHA-256 b1f72c8712d31015d83540d6a5ba07d8484c828834dd9eaff7a9dbee77c88234.
- Latest Classic build failed at the same calls. Log: local\p\run2\logs\build-nooir167_x4classic-v1.6.7-325f3ac8-20261125.log; SHA-256 2c9da36698820ec7686723bc00059d5d3384bbd2bb540498e25b0242ef5ce1b0.
- Those attempts used PlatformIO Core 6.1.19 at local\p\core, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, Xtensa 14.2.0+20251107. local\p\run2\artifacts has no exported BIN or ELF. The local helper has not been built; current-source compile status is unconfirmed.
- Last successful tests are historical: exact preserved Pro pair in eink-qemu 0.9.2 passed run01 27/27 and run03 30/30; Classic SDL2 run04 passed keyboard-driven Home/Library/EPUB next and previous page, exit and persistence writes; USB MSC host lifecycle harness passed on 2026-11-24; earlier artifact tests passed 5/5. None were repeated against current source. Run02 timed out in the emulator low-power timer path; no panic was recorded. Keep the known virtual Power-hold workaround and short run03 timing.
- Do not repeat stale dependency links to the migration archive, the reused PIO core missing sdkconfig.h, the long-path WinError 206 attempt, or the long QEMU low-power wait pattern.

### Continuation order

1. Resume only in the authoritative local worktree; preserve the local cache and standalone patch. Inspect power-edge handling before resolving consumePowerGesture; do not add a no-op shim.
2. Review and complete the font release helper and USB handoff with focused validation. Keep unverified source changes separate from the docs checkpoint.
3. Build Pro and Classic separately with the pinned toolchain in fresh short local paths and new artifact names; retain the 2026-11-24 binaries unchanged.
4. Inspect new BIN/ELF metadata and hashes, then test exact Pro firmware in QEMU and current-source Classic SDL2. Keep host, firmware-in-QEMU and physical evidence distinct.
5. Keep physical touch/swipe/buttons, frontlight/warmth, SDMMC/MSC, display, PSRAM, power/deep sleep/wake, S3 BLE and safe backup/recovery open until validated.

No work was done on the original X4/C3 release, Web Emulator, Status Bar experiment, MihonNooir, migration archive or shared PlatformIO installation. No physical flashing is permitted by this checkpoint.

## 2026-11-25 final source/build handover — PAUSED

Completed before 5:28 PM MYT. At the checkpoint, no matching PlatformIO, Python test, QEMU, or SDL2 process was active; there was nothing to interrupt. The two builds described below had already finished. No new build, test, simulator, or emulator run was started for closeout. No physical device was flashed, and no merge, release, or deployment occurred.

### Workspace and Git state

- Authoritative local workspace: <prior-local-archive>
- Dedicated branch: codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124
- Remote destination: https://github.com/toshio2011/folio-nooir/tree/codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124

- Source HEAD before checkpoint edits: 91e1fac80375bf568558b5684f8245e2ab46caa5; GitHub branch head matched it.
- Remote source checkpoint commit: 375173cfd4e6d721a8406562ae3bdcc0dc641b77; the source files in that commit match the local source blobs.
- The current firmware build source was base commit 91e1fac80375bf568558b5684f8245e2ab46caa5 plus the local source diff affecting three tracked files in src/SdCardFontSystem.cpp, src/SdCardFontSystem.h, and src/activities/network/UsbDriveActivity.cpp. The BIN manifests name the base commit; this handoff records the local diff that was present during the builds.
- The separate freeink-sdk and freeink-sdk-s3 submodules remain at 958720659ea289ae325e83db20049d0ea844800d and 995d9bd523b9c45b18710bca17a3158ce724a7f4; neither has tracked changes.
- The only pre-existing untracked repository item is the generated cache at <prior-local-archive> it is preserved and excluded from Git.
- The temporary PlatformIO config was restored to its original SHA-256 db9da19691325abe1dc3f06b05a29e738b7cf3360d00edcf7f37ed345fd793ba. All 21 files in the local root-state snapshot were hash-verified restored. Per-build cache, dependency, and output directories are separate under local\p\run3.
- Only the three source files above and the three handoff/parity documents are intended for the checkpoint commit. Do not stage the generated cache, run logs, manifests outside the source delta, BIN/ELF, temporary root-state files, or build directories.

### Source changes and build result

The previously failing USB Drive build paths are now compile-clean:

- SdCardFontSystem::releaseForStorage(GfxRenderer&) calls the existing interface-font cache release and unloads reader-managed SD fonts before exclusive raw-sector storage ownership. It does not erase the selected font/registry settings.
- The Power-edge path no longer calls nonexistent MappedInputManager::consumePowerGesture(). In the exclusive-storage loop, that event already triggers the activity's controlled USB teardown/restart and bypasses normal main-loop power handling.
- These changes passed compilation/linking in both S3 profiles. MSC lifecycle behavior and the Power exit path have not been rerun in a host harness, emulator, or on hardware, so record them as compile-validated only.

Pinned toolchain: PlatformIO Core 6.1.19 (local\p\core), Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, Xtensa 14.2.0+20251107. Both target esp32-s3-devkitc1-n16r8, ESP32-S3, 16 MiB DIO flash, 8 MiB OPI PSRAM, and the existing 6,553,600-byte application slot. Both outputs are application-only; no flash operation occurred. Export manifests mark them experimental and not for flashing, with physical validation pending.

| Target | Result and output | Size / SHA-256 | Matching ELF | Build log |
|---|---|---|---|---|
| X4 Pro | SUCCESS, local\p\run3\artifacts\FolioNooir_1.6.7-X4Pro-Experimental.bin | 5,765,536 bytes / 03dfc9e157df4d18adb864d87e2bc5a05df34c76e5e77a2304e166f156ba6002 | local\p\run3\artifacts\FolioNooir_1.6.7-X4Pro-Experimental.elf, 93,834,740 bytes / 3364471f3d65a2a745221a7a31dcae865f1751ed7f166c0c3af849434ce7bb8d | local\p\run3\logs\build-x4pro-v1.6.7-usb-fix-20261125.log, SHA-256 f5f77a212bea99c56cff4bc5181a46f44d6d622e0e0c0746af4e8f3afaf93cd0; success in 436.31 s |
| X4 Classic | SUCCESS, local\p\run3\artifacts\FolioNooir_1.6.7-X4Classic-Experimental.bin | 5,755,696 bytes / 9fdee5dbd9c5fe9d3bd355627cd74773e71f3ab564d56b2aa39894e7df86ff6b | local\p\run3\artifacts\FolioNooir_1.6.7-X4Classic-Experimental.elf, 93,490,396 bytes / 3bc85fdf23f04f9df6d047a42b1509b477f3ec5b4a46aea94b74ddcde12354a7 | local\p\run3\logs\build-x4classic-v1.6.7-usb-fix-20261125.log, SHA-256 662a2a39d6002a5c5fc69b7c73cc5e20ca021e15c116ebdb450e92adf285d6b6; success in 537.17 s |

Build warnings were non-fatal: repeated FILE_READ/FILE_WRITE macro redefinitions, wolfSSL macro redefinitions, deprecated NetworkClient::flush() call, Rect explicit-constructor conversions in CarouselTheme.cpp, and the Windows long-path-support warning. No compiler/linker error remained. The run2 failure logs remain preserved under local\p\run2\logs; they are superseded as current build status, not deleted.

The certified pre-existing 2026-11-24 pairs remain unchanged at <prior-local-archive> Pro BIN 3e47ba8ce10901e5a037ecfcd75443615707882e7d2c32856949ba341868d7d5, ELF 8a123c4a2c636585214af964bcb03abc90f60db1db28e87b12a1e1475200adcb; Classic BIN c4bf429556c15d1eccc92343352395f3dc36e90634569a17258f48fa4fc9cb10, ELF 564b1e53a916f7d1aceba1faae6a0b1697f06b21b5b05eb2467b8541ad5480c7. The new run3 outputs are separately named and do not overwrite them.

### Feature parity status and evidence limits

| Area | Current status |
|---|---|
| USB Drive / MSC, both models | Shared exclusive-storage activity and SD-backed font release compile in both builds. The 2026-11-24 host callback lifecycle harness passed on older source, but was not rerun after these source changes. TinyUSB enumeration, host file transfer, eject/remount, raw SD ownership, progress preservation, and recovery remain unverified. |
| X4 Pro touch and gestures | Pro profile and existing touch/tap/swipe routes are present. QEMU swipe evidence is unconfirmed. GT911, gesture zones, Home button, rotation, accidental-touch handling, and physical EPUB/XTC/XTCH/CBZ gestures remain hardware-pending. The run3 Pro firmware has not been booted in QEMU. |
| X4 Pro frontlight and warmth | Pro-only persistent brightness/warmth controls and sleep/wake hooks remain in source and compile. LED channel wiring, warmth calibration, persistence across real power loss, and restoration during sleep, USB, and Wi-Fi are not hardware-tested. Classic keeps lighting controls disabled. |
| X4 Classic buttons and shortcuts | Separate Classic profile remains touch-disabled and retains mapped buttons/shortcuts. Prior SDL2 runs used host keyboard events, not physical GPIO, so polarity, short/long press, orientation, and shortcut fidelity are unconfirmed. |
| SDMMC and USB storage | Per-model native SDMMC definitions remain separate. Older Pro QEMU mounted virtual SD; older Classic SDL2 used a host folder. No physical SDMMC or MSC handoff test has been run. |
| Display and framebuffer | Both builds compile with their separate profiles. Earlier Pro QEMU and Classic SDL2 rendered pages on their respective old firmware/host checkpoints. Current run3 binaries were not runtime-tested; panel revisions, refresh/grayscale, rotation, ghosting, and physical framebuffer stability remain open. |
| PSRAM | Both builds request 8 MiB OPI PSRAM and retain PSRAM-aware framebuffer configuration. Older Pro QEMU memory evidence applies only to its earlier BIN. Training margins and allocation under load on either physical board remain unverified. |
| Power, sleep, and wake | Existing board-specific sequencing remains; Pro light hooks park/restore around sleep in source. Pro QEMU run02 timed out in the virtual low-power timer path; the shorter run03 timing and virtual Power-hold workaround remain the known emulator procedure. No physical deep-sleep, wake, current draw, or repeated-cycle evidence exists. |
| CrossPoint / CrossInk | Reference revisions reviewed: CrossPoint Reader 92e8714a332c2c1903ea93290cf0b9b4f6f6697c / SDK 995d9bd523b9c45b18710bca17a3158ce724a7f4; CrossInk 9914146eeae7b46b300f475a16c32426fc02ec1f / SDK 699370183fa3a0e33c9cb83a36f701bbb6022095. They are reference implementations, not Nooir validation. |
| BLE HID | Disabled in both S3 profiles. S3 feasibility/coexistence has not been investigated to a tested conclusion. Do not infer support from the original C3 BLE project. |
| Other device-specific capabilities | Main/Folio Lite, EPUB styling, XTC/XTCH/CBZ, dictionaries, clippings, achievements, shelves, progress, and Wi-Fi Web UI remain in shared source and compile in these builds; no feature regression suite was run today. Native TTF/OTF rendering is not integrated. Battery/charging, RTC, Classic tilt/orientation, panel detection, and per-revision refresh remain unverified. |
| Update and recovery | Experimental OTA checks/install and ordinary SD firmware-write paths remain guarded. This is not a validated recovery method. Neither board is flash-ready without a board-matched backup and independently proven recovery route. |

### Test reconciliation and restart order

- New evidence today: successful Pro and Classic compilation/linking only. No tests, QEMU, or SDL2 sessions were started after the builds. The 5/5 Python artifact checks and 2026-11-24 USB host harness are historical evidence, not rerun.
- Pro QEMU: the preserved older Pro pair passed run01 27/27 and run03 30/30 in eink-qemu 0.9.2. These are actual firmware-in-QEMU results for the older BIN, not run3. Run02 timed out in the emulator's low-power timer path without a recorded panic. Keep the known Power-hold and shorter-timing workaround.
- Classic SDL2: prior host simulator passed Home/Library, EPUB open, next/previous page, Reader exit, and persistence writes. It does not execute the Classic S3 BIN. No Classic QEMU machine is available.
- Physical Pro and Classic behavior remains entirely unclaimed. Do not flash either model. Recovery is still an explicit prerequisite.

When the user resumes, continue in this order:

1. Confirm this branch/checkpoint and preserve the untracked cache; inspect staged scope before any commit.
2. Run the focused USB MSC host lifecycle harness against the current font-release and Power-edge behavior; keep host evidence distinct from firmware execution.
3. If runtime validation is required, test the exact run3 Pro BIN in native eink-qemu with the known short timing and virtual Power-hold procedure. Do not rerun the complete Classic SDL2 script without a specific need; its result is host-only.
4. Address any feature-specific gap only with board-separated changes and separately named outputs. Keep S3 BLE and native TTF/OTF as independent investigations.
5. Before any physical bring-up, identify exact board/panel revisions and validate a read-only backup plus independent recovery procedure. OTA/SD update guards stay in place until then.

This workstream is PAUSED at this checkpoint. No physical flash, push to any public release branch, merge, release, deployment, or work on the original X4 release, Web Emulator, Status Bar experiment, MihonNooir, migration archive, or shared PlatformIO environment occurred.

## 2026-11-25 end-of-day checkpoint — PAUSED

Checkpoint captured at 1:56 PM MYT. No build, test, simulator, or QEMU process was active. No new build or emulator session was started. The only fresh check in this closeout was the focused USB MSC host harness described below.

### Workspace and preservation

- Authoritative workspace: `<prior-local-archive>`
- Dedicated branch: `codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124`
- Branch HEAD before these documentation edits: `5ddd4794d519b61907dbd197abcd66af6a1209a1`, matching origin.
- The source fix is already committed in the dedicated branch at `375173cfd4e6d721a8406562ae3bdcc0dc641b77`; current HEAD adds documentation corrections. Tracked files were clean before this closeout. No unfinished tracked source diff was present.
- The sole untracked worktree item is the generated cache at `<prior-local-archive>`. It remains untouched and excluded from Git. The earlier patch remains as a local archive at `local\p\run2\handover\pending-usb-font-storage-fix-20261125.patch` (SHA-256 `52305c0025bed8cd20d3a74c3b555ce1dbdf54e54f3a42389223cd9cba107030`); it is superseded by source fix commit `375173cfd4e6d721a8406562ae3bdcc0dc641b77` and must not be reapplied. Prior outputs and logs remain preserved.
- The latest successful run3 Pro and Classic BIN/ELF pairs and the earlier 2026-11-24 pairs were re-hashed. All hashes match the identities recorded above. Run3 build logs and the older artifacts were left unchanged. No BIN, ELF, cache, or private log is included in this documentation checkpoint.
- Fresh run3 outputs remain application-only and experimental. They were successfully compiled and linked but were not run in QEMU or on hardware.

### Fresh USB host evidence

The focused SDK host harness passed from the current checkout on 2026-11-25. It reports: “USB MSC callback, sector bounds, eject/disconnect, startup-failure, and watchdog-yield tests passed.”

- Log: `local\p\run4\logs\usb-msc-host-checkpoint-20261125.log`
- Log SHA-256: `9fe4760bd3285417e8c388a0b0c81dc0d48f8bfb8abd233679646eafe89f36d6`
- Temporary harness outputs, preserved locally: `local\p\run4\tmp\nooir-usb-msc-host\test_usb_mass_storage` and `local\p\run4\tmp\nooir-usb-msc-host\UsbMassStorage.cpp`
- This is host-stub evidence for the SDK MSC callback implementation. It does not execute Nooir’s font-release helper or Power-edge activity path, the ESP32-S3 BIN, TinyUSB enumeration, a USB host transfer, or physical SDMMC ownership/eject/remount behavior.

### Feature status and evidence boundaries

- **USB Drive / MSC, Pro and Classic:** The shared Nooir activity and font-release code compile in both run3 profiles. The SDK callback harness now passes the bounds, eject/disconnect, startup-failure and watchdog-yield cases above. No Nooir app-level handoff test, TinyUSB device test, or physical card/host transfer test is verified.
- **X4 Pro touch and gestures:** The touch-enabled profile and existing input routes are present. The run3 Pro BIN has not been run in QEMU. GT911/Home input, gesture tuning, rotation and physical swipes remain untested; any earlier QEMU swipe claim remains unconfirmed.
- **X4 Pro frontlight and warmth:** Pro-only controls and sleep/wake hooks compile. LEDs, warmth calibration, persistence over power loss, and behavior around USB, Wi-Fi and sleep are untested on the device.
- **X4 Classic buttons and shortcuts:** The separate touch-disabled profile and mappings compile. Prior SDL2 tests used host keyboard events, not physical GPIO buttons; polarity, short/long press, orientation and shortcuts remain unverified.
- **SDMMC, display and PSRAM:** Per-model profiles compile. The earlier Pro QEMU virtual-SD/display/PSRAM evidence belongs to its earlier BIN; Classic SDL2 uses host-folder storage and does not execute the S3 BIN. Physical SDMMC, panel revision/refresh, PSRAM training and sustained framebuffer allocation remain open.
- **Power:** Preserve the known Pro QEMU short-timing and virtual Power-hold workaround. The older run02 low-power timer path timed out. Deep sleep, wake buttons, rail sequencing, current draw and repeated cycles require hardware.
- **CrossPoint/CrossInk:** The revisions and SDK commits in this handoff/source delta remain reference material only; they do not certify Nooir behavior.
- **S3 BLE:** Disabled and not tested for feasibility/coexistence. Native TTF/OTF integration remains unimplemented. Battery/charging, RTC, Classic tilt/orientation calibration, panel auto-detection, and per-revision refresh remain open.
- **Update/recovery:** Experimental OTA and normal SD firmware-write paths remain guarded. No independent recovery method has been validated. Neither device is ready for physical flashing.

### Reconciled validation record

- Latest run3 firmware builds: Pro and Classic both succeeded using the pinned toolchain; exact BIN/ELF identities, build-log hashes, sizes, flash/PSRAM settings and warnings are listed in the build table above. Their hashes were rechecked during this checkpoint.
- Preserved 2026-11-24 Pro and Classic BIN/ELF pairs: hashes rechecked and unchanged.
- Pro firmware-in-QEMU: historical 27/27 run01 and 30/30 run03 on the earlier preserved Pro pair. These are actual firmware-in-QEMU results for that older pair, not the run3 BIN. The 27/27 checkpoint remains valid historical evidence.
- Classic SDL2: historical host run passed Home/Library/EPUB open, page forward/back, Reader exit and progress writes; it does not run the Classic BIN. No Classic QEMU machine is available.
- Fresh USB MSC host harness: passed as stated above, with the SDK-only scope.
- Physical Pro and Classic validation: none is claimed.

### Ordered continuation

1. Boot the exact run3 Pro BIN in eink-qemu 0.9.2 using the known X4 Pro machine, short timing and virtual Power-hold workaround. Record the first/last successful milestone from application startup through Home and Reader.
2. Add a focused validation seam for Nooir’s font-release and Power-edge USB handoff. Do not repeat the SDK callback harness alone as if it tested those application paths.
3. Keep Classic SDL2 evidence classified as host-only; rerun only if a source change affects its tested behavior. Do not claim Classic S3 execution without a compatible firmware-execution target or hardware.
4. Defer physical touch/buttons, frontlight, SDMMC/MSC, display, PSRAM, power, BLE and recovery checks until the exact boards are available. Before any later flash, require a board-matched backup and independently validated external recovery path.

This port workstream is **PAUSED** at this checkpoint. No physical flashing, merge, public release, deployment, or work on the original X4/C3 release, Web Emulator, Status Bar experiment, MihonNooir, migration archive, or shared PlatformIO environment occurred.

## 2026-11-26 feature-parity continuation - PAUSED

This checkpoint supersedes earlier statements in this handoff that the run3 Pro BIN had not been exercised in QEMU. Historical entries remain as history.

### Workspace, source and preserved firmware

- Authoritative local workspace: <prior-local-archive>
- Branch: codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124
- Parent HEAD before this checkpoint: ee6e120ca89944a553bb5aae349f36f8c36beffb, matching origin before closeout edits. The existing USB font-release/Power-edge source fix is in the branch at 375173cfd4e6d721a8406562ae3bdcc0dc641b77.
- Before these docs, the only new worktree item was the completed host harness under test/host/usb_drive_activity/. The build cache at <prior-local-archive> is preserved and excluded. No production source change or firmware rebuild occurred in this checkpoint.
- Binaries and full test evidence remain local-only under local\p\run3, local\p\run4 and local\p\run5. None are staged for Git.

Run3 build pairs are unchanged:

| Target | BIN | Matching ELF | Build |
|---|---|---|---|
| X4 Pro | local\p\run3\artifacts\FolioNooir_1.6.7-X4Pro-Experimental.bin, 5,765,536 bytes, SHA-256 03dfc9e157df4d18adb864d87e2bc5a05df34c76e5e77a2304e166f156ba6002 | local\p\run3\artifacts\FolioNooir_1.6.7-X4Pro-Experimental.elf, 93,834,740 bytes, SHA-256 3364471f3d65a2a745221a7a31dcae865f1751ed7f166c0c3af849434ce7bb8d | Successful compile/link with PlatformIO Core 6.1.19, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2 and Xtensa 14.2.0+20251107. |
| X4 Classic | local\p\run3\artifacts\FolioNooir_1.6.7-X4Classic-Experimental.bin, 5,755,696 bytes, SHA-256 9fdee5dbd9c5fe9d3bd355627cd74773e71f3ab564d56b2aa39894e7df86ff6b | local\p\run3\artifacts\FolioNooir_1.6.7-X4Classic-Experimental.elf, 93,490,396 bytes, SHA-256 3bc85fdf23f04f9df6d047a42b1509b477f3ec5b4a46aea94b74ddcde12354a7 | Successful compile/link with same pinned toolchain. |

Neither pair was rebuilt today. The earlier 2026-11-24 pairs also remain preserved and unchanged. These artifacts are experimental and not physically validated or cleared for hardware flashing.

### X4 Pro native QEMU - exact run3 firmware

Native eink-qemu 0.9.2 ran the exact run3 Pro application on machine x4pro with panel uc8279-68. The known virtual Power-hold workaround was retained at 50,000 ms with accelerated timing and a copied virtual SD card. This is firmware-in-QEMU evidence, not physical-device evidence.

The emulator-only 16 MiB image was composed from the matching run3 build directory:
- Image: local\p\run4\qemu\FolioNooir_1.6.7-X4Pro-QEMU-ONLY-NOT-FOR-PHYSICAL-FLASH-16MiB.bin
- Size 16,777,216 bytes; SHA-256 57d6a8e3f0eb40da0a85c2dd6d08e060c0028aab58185f8bd9c8b761ccbbdd68.
- Source build directory: local\p\run3\pio-build-pro\nooir167_x4pro. The matching bootloader, partition table and application were verified at offsets 0x0, 0x8000 and 0x10000. The application bytes match the Pro BIN SHA above.
- Composition command: eink-qemu.exe flash local\p\run3\pio-build-pro\nooir167_x4pro local\p\run4\qemu\FolioNooir_1.6.7-X4Pro-QEMU-ONLY-NOT-FOR-PHYSICAL-FLASH-16MiB.bin --machine x4pro.
- This full image is strictly emulator-only and must never be used for physical flashing.

Run 1 at local\p\run4\qemu\pro-run3-reader-reopen-fast passed 30/30 scripted steps and exited 0. Its script is local\p\run4\qemu\pro-run3-reader-reopen-fast.steps (SHA-256 2dc47b119589d9414f6b27a120ad134cfeb5a9808b45a2084b98dcbafabda27f). Serial evidence includes ESP-ROM:esp32s3-20210327, entry 0x403c8898, Hardware detect: X4 Pro, Display initialized, SDMMC card mounted, and Home, FolioLibrary and Reader transitions. It opened an EPUB, rendered a page, moved forward and back, exited to Library and saved progress.

- Main log local\p\run4\qemu\pro-run3-reader-reopen-fast\log.txt, SHA-256 c95e4f0b8bb0fc4f86b4148f9f49e0d515d7e291501e134d3dd21c77e63db74d.
- Run JSONL SHA-256 b2ba2cd57858bbbdad0d8817140a13b58598c16f3aa550c6befa96cc67c7e92d.
- Metrics SHA-256 0b152dd04d7b612527d9a80a50f23ddcb4328f8b3d5b190371846b043624752c.
- Reader screenshot SHA-256 9f883579173fea4997300571e132de42d58cdc53008a9e4b065686c911c0a644. Fixture title “X4 Classic Simulator Sample” is sample EPUB content, not a Classic-device run.
- QEMU heap snapshots showed an allocatable SPIRAM region with about 7.69 MiB free and zero corrupt blocks. This is emulator allocator evidence, not physical OPI PSRAM training. There was no separate physical-style PSRAM initialization confirmation in serial.
- Page render samples were 2,132, 1,310 and 1,323 ms (median 1,323 ms); BW render median was 44 ms.
- Two non-fatal application errors appeared: SDK IMU not found and first-boot settings_source=defaults. No panic, assertion or heap corruption was recorded. The missing virtual IMU is not classified as a firmware failure.

Run 2 used a separate cold QEMU process and a writable copy of run 1's virtual SD. It passed 14/14 steps, mounted the card, reopened the same EPUB at saved progress and exited successfully. The reader-after-reboot screenshot is byte-identical to the first run's reader screenshot (SHA-256 9f883579173fea4997300571e132de42d58cdc53008a9e4b065686c911c0a644). Evidence directory: local\p\run4\qemu\pro-run3-progress-reopen-after-cold-boot. Log SHA-256 33676b59250fb286a91766d71509f96560958ae13d72aed898f41a63d8acf71d; run JSONL SHA-256 234f6b29ce6b1882d4eaf205e03c7c2b494fa763943511df418f5a1a62f07cfb; metrics SHA-256 b8d4356e4836c52829f972f184815516cbdbd34337103e2e275c4d2216cc3ed9.

Completed Pro QEMU milestones: app entry/serial, Pro profile, display, virtual SD mount, Home/Library, EPUB open/page navigation, Reader exit/progress save, and progress reopen after a separate cold process. No failure occurred within those tested milestones. Deep sleep, real power cycle, touch hardware, frontlight, USB enumeration and physical buses were not exercised.

### Nooir USB Drive activity host harness

A focused WSL host harness compiled and passed against production src/activities/network/UsbDriveActivity.cpp. It exercises font-release request -> preparation-render wait -> Storage.begin ordering; Power/Back/Home exits while waiting; Connected-state handling; wait/start/suspend/I/O timeouts; eject/disconnect states; idempotent teardown and no duplicate Storage.endUsbDrive.

- Test files are under test/host/usb_drive_activity/ (run.sh, test_usb_drive_activity.cpp and hardware/UI stubs).
- Final log: local\p\run5\logs\usb-drive-activity-host-20261126-final.log, SHA-256 4e065e8ea0eb08c44c8b9e571a2e8ca201a51bde095cfc93881fbbb8e41effd0.
- The harness uses stubs. It does not execute real font-cache release, the S3 BIN, TinyUSB enumeration, host reads/writes, physical SDMMC ownership or recovery.
- Initial harness attempts failed because the first RenderLock stub was trivial under -Werror and because run.sh had CRLF under WSL. Both harness setup issues were corrected before the final passing run; they are not firmware failures.

### Feature status at pause

| Area | Status and evidence |
|---|---|
| USB Drive / MSC, both models | Shared activity/font-release paths compile in both builds. App-level host control-flow harness passed. Real cache release, TinyUSB enumeration, host transfers, eject/remount, physical SD ownership and recovery remain unverified. |
| Pro touch / gestures | Pro profile and touch routes are present. QEMU used scripted coordinates and keys, not GT911 hardware. Physical touch/swipe, gesture zones, Home input and rotation remain unverified. |
| Pro frontlight / warmth | Pro-specific settings and sleep/wake hooks compile. LED channels, warmth calibration, persistence, sleep/USB/Wi-Fi transitions and battery impact need hardware. |
| Classic buttons / shortcuts | Separate touch-disabled profile/mappings compile. Earlier SDL2 used host keyboard events and host rendering, not the S3 BIN, GPIO or physical panel. |
| SDMMC / display / PSRAM | Pro QEMU mounted virtual SD and rendered Home/EPUB with exact run3 BIN. Classic SDL2 is host-only. Physical SDMMC, panels/revisions, framebuffer stability, refresh/grayscale and PSRAM training remain open. |
| Power | Virtual Pro boot-hold workaround worked. QEMU Reader run did not validate sleep/wake; physical sequencing/current draw/cycles remain open. |
| CrossPoint / CrossInk | CrossPoint Reader 92e8714a332c2c1903ea93290cf0b9b4f6f6697c, SDK 995d9bd523b9c45b18710bca17a3158ce724a7f4; CrossInk 9914146eeae7b46b300f475a16c32426fc02ec1f, SDK 699370183fa3a0e33c9cb83a36f701bbb6022095. References only. |
| S3 BLE | Disabled in both profiles; feasibility/coexistence is untested. Do not infer S3 support from C3. |
| Other features and recovery | Shared reader/library features compile; no broad regression suite was run. Native TTF/OTF is not integrated. OTA/normal SD firmware-write guards remain; independent safe backup/recovery is required before physical bring-up. |

Classic SDL2 checkpoint remains the earlier host-only Home/Library/EPUB navigation, page-turn, Reader-exit and persistence result. It was not rerun and does not certify the Classic BIN. No Classic QEMU machine is available. No physical Pro or Classic result is claimed.

### Closeout and next steps

No build, emulator or test process is running. No physical device was flashed. Original X4 release, Web Emulator, Status Bar experiment and MihonNooir were untouched. Migration archive and shared PlatformIO toolchain were not modified.

When work resumes:
1. Confirm exact Pro/Classic board and panel revisions. Prepare and independently validate a board-matched backup and recovery route before any physical write.
2. With recovery proven, bring up each target separately with serial capture and current-limited power. Never use the 16 MiB QEMU image.
3. Validate each board's panel, PSRAM, SDMMC, input, Pro touch/frontlight, Classic buttons, sleep/wake, USB MSC/eject/remount and recovery. Keep model evidence separate.
4. Investigate S3 BLE and native TTF/OTF as separately scoped work.
5. Rebuild only for an approved source change or an explicit validation requirement; preserve current run3 pairs.

Workstream status: PAUSED at the user's requested checkpoint. No further development is authorized in this checkpoint.
## 2026-11-27 hardware readiness and remaining feature-parity checkpoint

This new dated section supersedes prior continuation instructions that run3 Pro QEMU validation was still pending. It reconciles the actual current evidence and is the latest status for this branch. The task stayed scoped to experimental v1.6.7 S3 Pro/Classic only.

### Workspace, change scope, and preservation

- Authoritative workspace: `<prior-local-archive>`; branch `codex/nooir-x4pro-x4classic-s3-port-v1.6.7-20261124`.
- Base commit before this documentation continuation: `315840fdb4b22ef3709a317f75f98703f2ae407d`, matching the remote checkpoint at start.
- Only the run3 artifact hashes and stored evidence were inspected. All four BIN/ELF hashes match the checkpoint. No build, QEMU, SDL2, physical test, source-code edit, or firmware update was performed. Preserve the untracked generated build cache and exclude it from Git.
- New documents: `docs/hardware/X4_CLASSIC_BACKUP_RECOVERY.md`, `docs/hardware/X4_PRO_BACKUP_RECOVERY.md`, `docs/hardware/X4_CLASSIC_ACCEPTANCE.md`, `docs/hardware/X4_PRO_ACCEPTANCE.md`, and `docs/PORT_1.6.7_CONTINUATION.md`. The parity matrix is extended below this handoff in its dated 2026-11-27 entry.

### Preserved firmware and test results

| Device | Preserved run3 application BIN | SHA-256 | Matching ELF | SHA-256 |
|---|---|---|---|---|
| X4 Pro | `local\p\run3\artifacts\FolioNooir_1.6.7-X4Pro-Experimental.bin` (5,765,536 bytes) | `03dfc9e157df4d18adb864d87e2bc5a05df34c76e5e77a2304e166f156ba6002` | `local\p\run3\artifacts\FolioNooir_1.6.7-X4Pro-Experimental.elf` (93,834,740 bytes) | `3364471f3d65a2a745221a7a31dcae865f1751ed7f166c0c3af849434ce7bb8d` |
| X4 Classic | `local\p\run3\artifacts\FolioNooir_1.6.7-X4Classic-Experimental.bin` (5,755,696 bytes) | `9fdee5dbd9c5fe9d3bd355627cd74773e71f3ab564d56b2aa39894e7df86ff6b` | `local\p\run3\artifacts\FolioNooir_1.6.7-X4Classic-Experimental.elf` (93,490,396 bytes) | `3bc85fdf23f04f9df6d047a42b1509b477f3ec5b4a46aea94b74ddcde12354a7` |

Successful run3 builds used PlatformIO Core 6.1.19, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, Xtensa 14.2.0+20251107, 16 MiB DIO flash, 8 MiB OPI PSRAM and the v1.6.6 partition CSV. The BINs are app-only and experimental. They are preserved at `local\p\run3`; logs remain under the run directories and were not modified.

- **Pro firmware-in-QEMU:** exact run3 BIN on eink-qemu 0.9.2 `x4pro`, panel `uc8279-68`, with the known 50,000 ms virtual Power-hold workaround passed 30/30 Reader checks. A separate cold QEMU process passed 14/14 while reopening at saved progress. Exact evidence and hashes are recorded in the prior 2026-11-26 section and source delta. The historical 27/27 run is for an older Pro BIN.
- **Classic SDL2:** previous Home/Library/EPUB/page turn/exit/progress-write replay remains host-only. No Classic QEMU exists, and this continuation did not repeat it.
- **USB host harness:** run3 activity flow host harness passed 2026-11-26 with stubs. It is not a firmware, TinyUSB, host-transfer, or physical SDMMC test.
- **No physical X4 Pro or Classic validation is claimed.**

### Hardware and safety findings

The latest reviewed FreeInk source reference describes Classic as touchless/button-only, no frontlight, with eight active-low keys and a QMI8658 reference. Pro has GT911 touch, a capacitive Home key, and separate cool/warm frontlight. Both profiles use 1-bit SDMMC, panel variants vary by unit, and SDK-referenced pin/power details are captured in the model-specific guides. These are upstream source-level details; confirm actual retail board/panel/connector revisions before any hardware action.

S3 BLE remains disabled. Runtime TTF/OTF is not present; existing `.cpfont` is generated by the host font pipeline. Battery/charge gauge, RTC, orientation/tilt, panel detect, deep sleep, USB MSC electrical ownership, physical framebuffer/PSRAM, and Pro touch/light behavior remain partially implemented or source/SDK-supported but physically untested. No evidence justified a source change in this checkpoint, so no build was warranted.

The experimental images suppress OTA check/install and normal update routes. `NOOIR_DISABLE_FIRMWARE_FLASHING=1` blocks SD FirmwareFlasher validation/write APIs. This is not a backup or recovery mechanism. Exact public OEM stock images and independently verified ROM/restore paths for these retail revisions remain unconfirmed. No physical firmware writing is authorized. Do not use the emulator-only 16 MiB flash image on hardware.

### Current upstream comparison

References reviewed 2026-11-27: CrossPoint Reader `fb72db9614fd474153edb0a58ec78ed0f6b7e8c2` (SDK `de19f154ef0963879592f3baf6da68606122797c`); CrossInk `d53849e1c620b7d600d9fe02b544fdf1534d4f51` (SDK `f7fa9b6871192ea27d8aa37a03beaa749462c3ab`); Inx Pro `c5a6c7b75e9c6fbd8ce9741e6accd519ab6032e0` (SDK `c996d1b90d5725519f3e479eed99c592c5b081b7`); FreeInk SDK main `57cd928e7e2e59c109b4389d708e24633be8c7e5`. These projects/SDKs are MIT; retain included copyright and license notices if code is reused. The branch’s SDK submodule remains pinned to `995d9bd523b9c45b18710bca17a3158ce724a7f4`. No upstream code was imported in this docs-only update.

### Performance baseline and restart gate

Run3 Pro QEMU recorded page render samples of 2,132/1,310/1,323 ms (median 1,323 ms), BW median 44 ms, 23 refreshes over 12,257 ms, and about 7.69 MiB allocatable SPIRAM with zero corrupt blocks. The missing virtual IMU and first-boot defaults messages were non-fatal. These figures are specific to QEMU machine/panel/timing and do not validate physical performance. Internal heap minima and stack watermarks are not available as comparable baselines; Classic has no comparable timing baseline. Future comparisons must reuse the same fixture/machine/timing and record worst-case and median navigation/render times plus heap/stack metrics.

Next work begins with read-only identification and model-matched backup; validate an independent recovery route before any separate approval for device writes. Then follow each model’s physical acceptance checklist, using dedicated SD test media and serial evidence. Keep BLE and runtime fonts as isolated opt-in investigations. Preserve all old outputs; any justified future build must use a new artifact directory and names.

The four hardware documents and the continuation note are templates/plans; their contents do not represent hardware tests performed. No merge, public release, deployment, or unrelated project changes are part of this checkpoint.

## 2026-11-27 hardware-foundation trial and visual/performance evidence

This is the newest evidence checkpoint for the isolated branch and supersedes any prior statement that the candidate SDK pin or candidate Pro QEMU Reader run is pending. The full screenshot review, build provenance, raw timing sample lists, limits and exact evidence paths are in [docs/HARDWARE_FOUNDATION_FEASIBILITY_2026-11-27.md](docs/HARDWARE_FOUNDATION_FEASIBILITY_2026-11-27.md).

- Worktree: `<prior-local-archive>`, branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, base HEAD `02d8080d7e6c66dc687071438df5994df9c8f8dc`. No application source changed. The candidate submodule pointer is `freeink-sdk-s3` commit `de19f154ef0963879592f3baf6da68606122797c` (old pin `995d9bd523b9c45b18710bca17a3158ce724a7f4`); only the temporary watchdog build patch was applied and the tracked SDK source was restored after the successful builds.
- Approach B (keep Nooir application and trial the newer hardware SDK) is the best-supported provisional choice. Pro and Classic builds succeeded, and the exact Pro application ran in QEMU through profile detection, display, PSRAM activity, SDMMC, Home/Library, EPUB page turns, exit and saved-progress reopen. The candidate has not been run on Classic firmware; the existing SDL2 work remains host-only.
- The four existing run3 and candidate BIN/ELF pairs were SHA-256 checked and remain unchanged. Candidate identities are X4 Pro `1.6.7-x4p-exp-no-flash` and X4 Classic `1.6.7-x4c-exp-no-flash`; both retain ESP32-S3, 16 MiB DIO/80 MHz, 8 MiB OPI, native 1-bit SDMMC and separate Pro/Classic profile flags. No physical flash occurred.
- The QEMU-only full Pro image is `a3ee6293c3cbd524fd0f462aa71413628c59aaec687e5b0cca25bc9e48239725` and must never be used on hardware. OTA and SD firmware writes remain disabled; this is not an independent recovery route.
- Same-surface before/after screenshots are available for Nooir Pro Recent Home and EPUB Reader page 3/10 under `<prior-local-archive>`. They show no meaningful visual change from the SDK trial. The synthetic no-cover fixture exposes title truncation and no-synopsis text; the Reader screenshot shows widely spaced justified text. Requested Folio Lite, Featured, Spine, XTC/XTCH/CBZ, Nooir Settings/USB, and Pro touch/light views are not present in evidence and remain unconfirmed.
- Existing Nooir Pro 1,323 ms page-render median is confirmed (n=3; p95/worst 2,132 ms). Candidate Pro steady page-turn render is 1,312 ms median, p95/worst 1,323 ms (n=8). Stable CrossPoint 2.0.0 settled page-turn median is 1,276.5 ms, p95/worst 1,349 ms (n=8). Candidate Nooir input-to-settled median is 1,405 ms versus CrossPoint 1,276.5 ms in this small, not perfectly identical workload. No material performance win is established.
- The measured Nooir BW text/layout phase is 39–45 ms; the visible delay is mainly panel refresh/waveform waits. SD read, EPUB/decode, glyph, emulator host overhead, large-library, pagination, stack high-water and USB timing are not separated/measured. Candidate Reader exit is about 168 ms; open/boot values are single-sample or masked by the 50-second virtual power-hold workaround.
- The visual and run4/run5 evidence review found screenshot/serial/JSONL/metrics artifacts but no video recording. Prior Classic SDL2 remains a host application result only. Ubuntu WSL has SDL2 2.30.0 and g++ 13.3.0; no Classic BIN execution was attempted.
- Build warnings and temporary watchdog patch provenance are recorded in the evidence report and per-build manifests. No rebuild is needed for this checkpoint.

**Open before any claim of feature parity:** obtain genuine covers and representative libraries; capture missing Nooir modes and formats; instrument SD/decode/font/display phases and selection/pagination/thumb timings; collect 400+ book, stack and USB measurements; validate physical Pro and Classic interfaces separately; validate a safe model-matched recovery path before separately authorized hardware writes. Do not infer Classic S3 or physical performance from Pro QEMU or SDL2.

## 2026-11-27 full UX and performance validation checkpoint

This is the latest status for the S3 hardware-foundation workstream and supersedes the earlier visual/performance evidence review where it left XTC/XTCH/CBZ and 400-entry-list checks open. Full procedure, serial and JSONL evidence, checksums, screenshots and limitations are in `docs/HARDWARE_FOUNDATION_FEASIBILITY_2026-11-27.md`; the output manifest is at `<prior-local-archive>`.

- Worktree: `<prior-local-archive>`, branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, starting HEAD `02d8080d7e6c66dc687071438df5994df9c8f8dc`. No Nooir application source was changed. The candidate SDK submodule pin remains `de19f154ef0963879592f3baf6da68606122797c`.
- Remote backup: [dedicated feasibility branch](https://github.com/toshio2011/folio-nooir/tree/codex/nooir-crosspoint-hardware-foundation-feasibility-20261127). The first normal push was verified at commit `7c91d26e7c8d5fbedab1eef3373c97f5785b17e8`. The branch contains the documented S3 port ancestry, current handoffs and SDK pin; BIN/ELF, fixtures, screenshots, serial logs and caches remain local-only under local.
- Both preserved candidate BIN/ELF pairs remain hash-verified: Pro BIN `2e5d13ee5347db71325ace83c8171047af54b02095344a65056a04e3266b2d43`, ELF `683a6e62105158b60ae8011d04c1ea11329845a24ae8cd655d5e9d40080bfddc`; Classic BIN `479816c14b1a1d8654972e1b0c809011e2d6dd69fd134e8a03739367a9d55d33`, ELF `890e7f32ae8378db538122e3e7cb8c22b8333a7966aeb8047ad73ca76ca2ebae`. Original run3 pairs and the QEMU images are preserved. No firmware rebuild occurred in this continuation.
- Candidate Pro firmware ran in eink-qemu 0.9.2 through X4 Pro identity, PSRAM use, display, SDMMC mount, Home/Library, a 400-EPUB folder list, EPUB cover/body, page turns, exit and progress persistence. XTC 1-bit, XTCH 2-bit and CBZ each opened, rendered two pages and exited. The emulator’s IMU/first-boot settings errors and new-card cache misses were nonfatal; all corrected runs ended `ok=true` without a panic or corrupt heap. Use only the candidate’s separately labeled QEMU-only full flash for emulator execution; it is never for physical flashing.
- Matched 20-turn results: original Nooir median render 1,276 ms (p95 1,285, worst 2,103); candidate Nooir the same within 1 ms. Press-to-settled medians were 1,420 ms original, 1,415 ms candidate, and 1,403 ms stable CrossPoint 2.0.0. The candidate has no demonstrated visual or speed improvement. QEMU guest time is not device latency.
- The synthetic CBZ page-1 capture shows a `Next ready / cached` strip while the reader prefetches; page 2 is cache-backed. Evaluate this presentation for polish. Test covers/art are self-authored placeholders and do not certify real-book fidelity. Matched Reader page renders for the original and candidate Pro images are pixel-identical. The Recent shelf side-by-side shows no meaningful UI change, but it is not a pixel-perfect claim; the title-only fixture limits visual-quality conclusions.
- The existing Classic SDL2 button-navigation EPUB replay remains a host-only pass; its screenshots show the button bar and two reader pages. A current-source native simulator compile attempt took 18m42s and failed because `FREEINK_CAP_USB_MSC` is undefined for the host simulator target. The log is preserved on local at `<same local evidence folder>`. No application fix was applied, no fresh Classic host executable was produced, and the Classic S3 BIN was not executed.
- Still unverified: Folio Lite, Featured Book, Spine layouts, populated Finished shelf, Settings, Nooir USB screen, Pro lighting/warmth settings, swipe/GT911 hardware, Classic GPIO/button hardware, 400-book scrolling/pagination and thumbnail latency, cold/warm physical boot, deep sleep/wake, physical SDMMC/display/PSRAM, USB MSC transfer/eject, BLE, recovery and safe physical restore.
- All persistent new work and caches/logs are on local. One early QEMU attempt inherited a C: temp folder for an ephemeral flash copy; later runs explicitly used local. Do not restore or depend on the removed C: workspace. No physical device was flashed, no release was made and no 16 MiB QEMU image may be used on a device.

**Next:** fix the missing capability only in a host-simulator configuration if a current-source SDL2 replay is required; capture missing Nooir screen modes; measure book-selection, 400-entry scrolling, thumbnail and per-phase CBZ/EPUB timing; then wait for hardware plus a validated independent backup/recovery route before considering physical bring-up.

## 2026-11-30 local simulator launcher checkpoint

This checkpoint adds reusable desktop launchers to the isolated local worktree. It supersedes the 2026-11-27 note that the Classic host build was blocked by the missing USB MSC capability definition. The dedicated simulator environments now build successfully.

- Worktree: <prior-local-archive>
- Branch: codex/nooir-crosspoint-hardware-foundation-feasibility-20261127
- Base commit: c9a925defeee0a840c9e4517da5ec87d7d821442
- Git state at this checkpoint: local changes are uncommitted; no commit or push was made.
- No Nooir application source or S3 firmware profile was changed. platformio.ini only adds FREEINK_CAP_USB_MSC=1 to the two host SDL2 simulator environments, so each simulator can display the USB Drive UI. No USB MSC transport is emulated and the physical firmware capability remains disabled.

### Launchers and personal test data

Start-FolioNooir-Simulator.bat opens the device/backend menu. Individual launchers are Start-X4Pro-QEMU.bat, Start-X4Pro-SDL2.bat, and Start-X4Classic-SDL2.bat. Their full instructions and controls are in tools/simulator-launchers/README.md. Each launcher identifies Nooir 1.6.7 and its device/backend. Normal starts run existing executables and do not rebuild.

Persistent local cards and book locations:

- X4 Pro SDL2 card folder: <prior-local-archive>
- X4 Classic SDL2 card folder: <prior-local-archive>
- X4 Pro QEMU FAT32 card: <prior-local-archive>
- Personal books for QEMU, copied onto its virtual card at startup: <prior-local-archive>
- Manual captures: tools\simulator-launchers\captures
- Build and SDL session logs: <prior-local-archive>
- QEMU sessions, frames, serial logs and reports: <prior-local-archive>
- Reset moves prior virtual cards to timestamped backups under local-simulator\backups; the separate personal-book inbox is retained.
- Optional 400-book EPUB set is installed once from evidence\full-ux-validation-20261127\fixtures\Library400 into each card's Library folder.

The seven starter fixtures are locally generated EPUB, XTC, XTCH and CBZ files with embedded covers/metadata or page art. The optional 400-book set is also the existing local test fixture. No third-party or personal books were copied. All runtime HOME, XDG cache/config/data/state, temporary files, PlatformIO Core/package caches and logs are routed to local.

### Host simulator build identities

Both one-time PlatformIO builds succeeded using the existing Ubuntu 24.04.4 WSL environment, PlatformIO Core 6.1.19 and the pinned CrossPoint Simulator library. The resulting files are Linux x86-64 ELF host executables, not ESP32-S3 firmware:

- X4 Pro profile simulator_nooir167_x4pro: .pio\build\simulator_nooir167_x4pro\program; 15,375,936 bytes; SHA-256 06f8136e264a6a3bfb97fbcb9b90f78076dfdb67b2eff0abd02c56c475513139. Build log: local-simulator\logs\simulator_nooir167_x4pro-build.log. Build duration 22m29s.
- X4 Classic profile simulator_nooir167_x4classic: .pio\build\simulator_nooir167_x4classic\program; 15,375,936 bytes; SHA-256 ada23e8deff9c97f690b8349303183828c73da01e1776e03389df990955829a7. Build log: local-simulator\logs\simulator_nooir167_x4classic-build.log. Build duration 22m53s.

The initial build emitted non-fatal existing warnings: unknown PlatformIO option nooir_version in an unrelated release environment, date/text snprintf truncation, a possibly null AP_PASSWORD passed to strlen, the BLE-button mapping format truncation, explicit Rect constructor initialization, and MINIZ_NO_ZLIB_COMPATIBLE_NAMES redefinition. No application source was changed to silence them. Build outputs and all caches remain on local.

Both profiles were opened once in the WSLg SDL2 simulator and identified their X4 Pro or X4 Classic device profile. This was a launch smoke check only; it was not a repeat of the prior EPUB regression. SDL2 compiles and runs application source natively. It does not execute either S3 BIN or validate physical SDMMC, GPIO, panel, PSRAM, USB, power or touch behavior.

### X4 Pro native QEMU launch

The local QEMU window is a small PowerShell control/display front end for the existing eink-qemu 0.9.2 CLI and X4 Pro machine; it adds no emulator core. The final launcher uses machine x4pro, panel uc8279-68, the matching preserved ELF, the exact existing QEMU-only 16 MiB full flash, and the established 50,000 ms virtual Power hold. The prior successful run evidence showed that startup also needs wait:51 and QEMU's icount sleep=off override; without those, the guest stayed at Boot or the ready step timed out. The launcher waits for the serial RecentBooks activity and the subsequent panel refresh-complete log before capturing its first frame.

Final launch evidence is under <prior-local-archive>

- The saved session.json state is ready (PID 13824, port 63213). A live socket status check could not confirm whether that process is still responsive because this environment blocks access to the session socket. A second launcher attempt at 12:45 was refused because the persistent QEMU SD image was already marked open in eink-qemu. The possible owning session was left untouched. If its window is available, continue there; otherwise stop the owning session gracefully before relaunching. Do not clear its lock or reset the card to bypass this condition.
- run.jsonl reports wait:51 successful at guest_ms 51092, then screen0001 shot successful at guest_ms 53145. The image is 480x800 and SHA-256 ED22E869007EA9531C5ABD9840E2DC8E906E697CF4B7B553CF4F620085571F9B
- log.txt records ESP-ROM startup, Hardware detect: X4 Pro, SDMMC card mounted, display initialized, RecentBooks/Home render, and the UC8279 refresh completion. The firmware then entered its simulated low-power path; Power wakes it.
- The image used has SHA-256 a3ee6293c3cbd524fd0f462aa71413628c59aaec687e5b0cca25bc9e48239725. It is explicitly QEMU ONLY and NOT FOR PHYSICAL FLASHING.
- eink-qemu start keeps the session process open by design. The control window watches the serial log rather than waiting for that process to exit. The Stop emulator button and window-close path call the installed CLI stop command. The CLI stop path was exercised during launcher diagnostics; mouse/touch control mapping was not separately revalidated in this checkpoint.

The in-session screenshot is a launch smoke image, not a visual regression suite. No EPUB navigation, performance, or screenshot suite was repeated. The run uses QEMU guest timing that is faster than wall time so the virtual boot hold completes; it does not represent device latency, power, or e-ink refresh timing.

### Remaining boundaries

- X4 Pro QEMU currently reaches its RecentBooks/Home screen with the preserved QEMU-only image. It is not a physical S3 boot certificate. Pro touch/swipe, frontlight/warmth, USB, production panel waveforms, power/deep sleep and wake remain hardware gaps.
- X4 Classic SDL2 is host simulation only. The Classic S3 BIN has not run in a Classic QEMU machine; physical buttons, storage, display, PSRAM and power remain unverified.
- The SDL USB Drive screen is UI only. USB MSC transfer/eject is not simulated.
- The Pro QEMU frame was captured from a guest display, not a physical panel. Emulator speed is not hardware performance.
- Do not flash either device. OTA and normal SD recovery remain disabled in the experimental firmware; no independent physical backup/recovery procedure was validated.
- No published firmware, standalone Web Emulator website, original X4 1.6.8 project, or physical device was modified. No release, commit, push, merge, or deployment occurred.

The next step is personal exploration through the menu or individual launchers. Stop automated screenshot runs here. Resume engineering only for a specific device issue or integration need; keep physical validation gated on a model-matched backup and independently verified recovery path.

## 2026-11-30 S3 hardware parity improvement checkpoint — bounded thumbnail PSRAM fallback

This checkpoint records one focused application improvement after comparing the current Nooir candidate with CrossPoint, CrossInk, FreeInk SDK, and INX Pro. The full source-level feature matrix, classifications, and upstream commit links are in [X4_S3_UPSTREAM_IMPLEMENTATION_COMPARISON_2026-11-30.md](docs/X4_S3_UPSTREAM_IMPLEMENTATION_COMPARISON_2026-11-30.md).

- Workspace: `<prior-local-archive>`
- Branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`
- Application change: commit `b318ec39346aa68ad373e6de879c2cc1e7609b5c` adds an S3-only, reserve-bounded PSRAM fallback for temporary XTC/XTCH thumbnail conversion workspace in `lib/Xtc/Xtc.cpp`. Existing internal allocation remains first choice; C3 and SDL2 remain on internal `malloc`. No framebuffer, reader, storage, cache format, page redraw, refresh, or device capability policy changed.
- Focused unit suite passed 12/12 in 8 ms. The 480×800 to 132×220 test workspace is 26,694 bytes, with an 18,150-byte largest allocation. Log: `<prior-local-archive>`. This is allocation-policy evidence, not an S3 runtime or speed measurement.
- The refreshed source comparison records CrossPoint `4ad46a1875eb082edada02615940b9f195944537`, CrossInk `d53849e1c620b7d600d9fe02b544fdf1534d4f51`, FreeInk SDK main `57cd928e7e2e59c109b4389d708e24633be8c7e5`, and INX Pro `a867164cd13c29efadd424587cbd350d907286e9`. No SDK submodule pointer change was justified: Nooir and current CrossPoint use FreeInk SDK `de19f154ef0963879592f3baf6da68606122797c`, whose board/display/SDMMC/input/power implementations are already inherited.

### Build and preserved artifact state

- A new Pro build was started in PlatformIO environment `nooir167_x4pro`, using the local-backed WSL cache and pinned packages shown in the preserved log: platform `55.3.37`, Arduino-ESP32 `3.3.7`, ESP-IDF libraries `5.5.0+sha.87912cd291`, esptool `5.1.2`, Xtensa `14.2.0+20251107`. SCons remained in dependency scanning for 25 minutes 13 seconds, blocked on WSL's `p9_client_rpc` while reading the local mount. It was interrupted cleanly before source compilation. No `.pio/build/nooir167_x4pro` outputs or fresh BIN/ELF were created.
- Attempt log: `<prior-local-archive>`; reserved output folder: `<prior-local-archive>` (empty). Classic firmware rebuild was not started. The dependency-scan failure is an environment/filesystem blocker, not a source compile failure.
- The existing certified Pro and Classic app-only candidates remain unchanged and hash-verified: Pro BIN `2e5d13ee5347db71325ace83c8171047af54b02095344a65056a04e3266b2d43`, ELF `683a6e62105158b60ae8011d04c1ea11329845a24ae8cd655d5e9d40080bfddc`; Classic BIN `479816c14b1a1d8654972e1b0c809011e2d6dd69fd134e8a03739367a9d55d33`, ELF `890e7f32ae8378db538122e3e7cb8c22b8333a7966aeb8047ad73ca76ca2ebae`. Their files and logs are preserved under `<prior-local-archive>` and `logs`.
- Launcher scripts, persistent virtual SD cards, fixtures, and prior test evidence were left intact; no repeat screenshot or SDL2/QEMU suite was run. At this check the two documented SDL2 executable targets under `.pio/build/simulator_nooir167_{x4pro,x4classic}/program` were absent from this worktree. The build script and prior build logs remain preserved. An older Classic executable from the separate November 24 worktree had a different hash and was not substituted. No simulator rebuild was attempted. The new PSRAM path has no runtime `pool=psram` observation yet, and no performance gain is claimed.
- `freeink-sdk-s3` has a separate existing uncommitted edit at `libs/hardware/UsbMassStorage/src/UsbMassStorage.cpp` (watchdog-yielded MSC transfers and sync behavior). It was not changed or staged in this checkpoint. The stopped build did not reach source compilation, so it produced no artifact from that dirty SDK state.

### Next engineering steps and safety

1. Investigate the local-mount `p9_client_rpc` dependency-scan stall without changing the global PlatformIO or WSL toolchains; then build Pro and Classic with pinned packages into new attempt folders and hash each BIN/ELF/log.
2. If builds succeed, collect a targeted Pro runtime trace for XTC/XTCH workspace pool selection and latency. Do not repeat the completed Reader/QEMU or Classic SDL2 suites without a new reason.
3. Keep S3 BLE HID and native TTF/OTF isolated behind explicit device/configuration gates with memory, stability, and performance evidence before enabling them.
4. Preserve the exact-model stock image, complete flash backup, and independent recovery procedure as prerequisites. OTA and normal SD firmware writing remain disabled; neither board is physically flash-ready.

No physical flash, release, deployment, merge, or change to official 1.6.7, original-X4 1.6.8, the standalone Web Emulator, or MihonNooir occurred.

### Verified development-branch backup

The reviewed source and checkpoint documentation are backed up on GitHub in [`codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`](https://github.com/toshio2011/folio-nooir/tree/codex/nooir-crosspoint-hardware-foundation-feasibility-20261127). Initial verified checkpoint commit: [`a459b8b7f9dbf0226ebf364523efcfe71b8a3183`](https://github.com/toshio2011/folio-nooir/commit/a459b8b7f9dbf0226ebf364523efcfe71b8a3183), parent `b318ec39346aa68ad373e6de879c2cc1e7609b5c`. `git ls-remote` and the GitHub commit view confirmed the branch SHA and the three documentation files in that commit; its parent contains the PSRAM application change, source comparison, and focused test. The QEMU full-flash image, candidate BIN/ELF files, simulator executables, virtual SD cards, caches, and logs remain local-only and are not included in Git.

## 2026-12-01 S3 transport and native-build continuation

### Current source and task state

- Active local worktree: `<prior-local-archive>`.
- Branch and source base: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, HEAD `04bda759eb0fa67fd05e41bd59752c9c4c87aafc`.
- FreeInk SDK base: `freeink-sdk-s3` commit `de19f154ef0963879592f3baf6da68606122797c`; the existing uncommitted `UsbMassStorage.cpp` watchdog/sync change remains intact. New uncommitted Nearby transport policy/test changes are also in this submodule. Main worktree changes and simulator launchers are preserved. No commit, push, merge, or cleanup was done.
- No build, QEMU, or simulator process remained active when checked. No existing session was stopped or restarted. The new host checks below are complete.
- `docs/S3_1.6.8_INTEGRATION_BOUNDARIES.md` records ownership boundaries: shared sync, nearby UX/protocol, plugin catalog, file-transfer menus, and Dark Mode stay in the original-X4 1.6.8 workstream. S3 supplies hardware capability and transport/storage/input adapters only.

### Fresh native Windows baseline pairs

The build logs use the pinned local PlatformIO cache and toolchain: Core `6.2.0.post1`, Espressif32 `55.03.37`, Arduino-ESP32 `3.3.7`, ESP-IDF libraries `5.5.0+sha.87912cd291`, Xtensa `14.2.0+20251107`, and esptool `5.1.2`. The local Windows package cache needed an isolated GCC `-iprefix`/C++ include-path workaround after pioarduino path shortening; the original script was backed up beside the log. The WSL SCons dependency scan on the local mount remains a separate `p9_client_rpc` bottleneck. These successful builds used native Windows and did not change shared toolchains.

Both pairs are app-only ESP32-S3 images for the DevKitC-1 N16R8 profile, 16 MiB DIO flash, 8 MiB OPI PSRAM, unchanged 6,553,600-byte app slot. Both were built with BLE disabled, before the new Nearby transport change, and remain `EXPERIMENTAL-NOT-FOR-FLASHING`:

| Device | BIN size / SHA-256 | ELF size / SHA-256 | Build log | Memory summary |
|---|---|---|---|---|
| X4 Pro | 5,785,824 bytes / `ada6c520cc5e5e2ed0bd58b8b6284e7d386e1a94ddf93af37b73685d1b76fe01` | 94,349,544 bytes / `551eb9fbb1b8b80107f48de18c5ed13c68235831aa0ed7922386b5db54d3ca54` | `<prior-local-archive>` | RAM 90,896 / 327,680; app 5,785,286 / 6,553,600 (88.3%). |
| X4 Classic | 5,776,448 bytes / `3e6f981ff3d2b48e40bee6fc1ec39baaf38abe92a902297a37c7f7bda59c6859` | 94,006,000 bytes / `f85abec9b124fb2b04a58efbf0ac8053ee6a08dff3696ee869be0657d5bfd7d1` | `<prior-local-archive>` | RAM 90,736 / 327,680; app 5,775,911 / 6,553,600 (88.1%). |

Artifacts and pair manifests are under `<prior-local-archive>` and `<same local evidence folder>`. The baseline logs include existing wolfSSL/FILE macro redefinitions, deprecated WebSockets `flush`, and explicit `Rect` conversion warnings. No fresh BIN was produced from the later Nearby SDK diff. No physical compatibility is implied.

### S3 transport changes and validation

- `freeink-sdk-s3/libs/network/NearbyTransfer/src/NearbyTransfer.cpp` now starts ESP-NOW without disconnecting an existing Wi-Fi owner. It permits a connected station only on the current channel, fails closed for other active modes/channel mismatches, and powers Wi-Fi off at end only when Nearby started it. An unused transport destructor also no longer tears down Wi-Fi.
- New policy helper: `freeink-sdk-s3/libs/network/NearbyTransfer/src/WifiRadioPolicy.h`. Host coverage compiles the production transport against radio stubs and exercises radio-owned startup/cleanup, same-channel STA sharing, mismatch/AP rejection, unused destruction, and partial startup failures.
- Nearby policy + production lifecycle suite passed. Final log: `<prior-local-archive>` (SHA-256 `218ad9da0b6b19a8b7c18dbe1064434865813a0a5bca9700b864cf42431972dd`). Earlier harness output and the missing-stub attempt are preserved in the same folder. This is host lifecycle validation, not a real radio test.
- BLE HID SDK host suite passed **739 checks, 0 failed**. Final log: `<prior-local-archive>` (SHA-256 `0a10720209786704401b9b5a15552e17647bcd93a73c40379a5de2db94ea708d`). The first invocation failed because the existing shell script has CRLF line endings; its log is preserved, and the unchanged script was rerun through a temporary line-ending filter.
- The Nearby SDK library is not currently mapped by the Nooir PlatformIO environments. Application-level Wi-Fi activities still own radio mode changes directly, so a common session coordinator is still needed before concurrent sync/nearby calls are safe. Same-channel policy tests do not validate Wi-Fi/BLE radio arbitration, transfer throughput, or memory pressure.
- USB Drive already enters `requiresExclusiveStorageLoop()`, releases SD-backed fonts before MSC, and restarts through the storage handoff. Shared sync and plugin writes must pause while this exclusive SD-card session is active; post-eject cache flush/remount remains hardware validation work.
- `NOOIR_DISABLE_FIRMWARE_FLASHING=1` and `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1` remain enabled for both S3 targets. OTA and SD firmware-write paths remain blocked. No OTA, SD write, physical flash, release, or deployment occurred.

### Shared 1.6.8 integration and next engineering order

1. Keep existing BLE mapping/autoreconnect, USB MSC watchdog/sync patch, virtual SD cards, launcher executables, and earlier firmware artifacts unchanged.
2. Build the existing Pro and Classic BLE experimental profiles into new, separately named local artifact directories using the pinned native Windows toolchain. Measure app-slot margin and preserve the no-flash guards; do not overwrite baseline pairs.
3. Integrate `NearbyTransfer` only behind a future shared session coordinator that owns radio mode/channel and yields safely to Wi-Fi sync, BLE HID, and USB MSC. Do not duplicate the 1.6.8 server, sync protocol, nearby UX, Plugin Hub, Dark Mode, or File Transfer model.
4. Continue native font investigation against the available `FreeInkFont` implementation; the S3 app still uses cpfont and the `HalScalableFont` wrapper is absent from the pinned SDK. Keep TTF/OTF isolated and measure the app-slot and heap cost before enabling it.
5. Continue the Pro touch drawer/preview component as an input/rendering adapter that consumes the shared 1.6.8 menu model later; Classic stays button-only. Keep settings persistence and conflict behavior upstream-owned.
6. Test dark rendering across native-font anti-aliasing, grayscale images, and Pro cool/warm light independently once the shared theme model is available.
7. Maintain physical recovery prerequisites and all update-write safeguards; no hardware flashing until an exact-model backup and independent recovery route are verified and separately authorized.

The personal SDL2 launchers, Pro QEMU session, virtual SD cards, and prior validation evidence were not modified. No firmware rebuild followed the Nearby change.


## 2026-12-01 BLE and USB coexistence checkpoint

### Source change and coordination result

A targeted S3 hardware-activity change is present in src/activities/network/UsbDriveActivity.h: UsbDriveActivity now reports bluetoothResourceSensitive() as true. ActivityManager treats the pending USB transition as a BLE shutdown boundary, then suppresses BLE re-admission while USB owns the exclusive storage loop. The CrossPointWebServer exit path stops its server and Wi-Fi before this handoff. This closes the current BLE/USB lifecycle gap at the application level.

Wi-Fi and BLE remain mutually exclusive under the current admission policy: BLE refuses a start while Wi-Fi mode is active. NearbyTransfer has a host-tested SDK policy for safe same-channel STA sharing, but the library is not linked into Nooir’s PlatformIO profiles. No shared radio/session coordinator exists yet, so Wi-Fi sync, Nearby, BLE, and future synchronization are not certified to run concurrently.

The original-X4 1.6.8 workstream remains the owner of the Sync Server and sync protocol, progress/statistics/clipping sync, Sync Book/Folder/Books, Nearby Device actions, plugins/Plugin Hub, common File Transfer menus, Dark Mode, and conflict policy. S3 contribution is limited to hardware and transport adapters. USB MSC exposes the SD card as a raw whole-disk transfer; it is not an app-level sync protocol. Normal SD users, plugin writes, and library sync must wait while MSC owns the card. Large-library sync should stream in bounded batches and use PSRAM only for non-DMA staging, not a full in-memory library copy.

Pro touch and lighting capabilities remain separate from Classic: Pro uses touch interaction, capacitive Home, and cool/warm frontlight controls; Classic remains touchless and button-driven. A future shared 1.6.8 action/menu model must feed separate Pro touch and Classic button adapters. No duplicate sync, plugin, file-transfer menu, conflict, or Dark Mode application system was added.

Detailed shared-ownership and coexistence matrix: docs/S3_1.6.8_INTEGRATION_BOUNDARIES.md (SHA-256: 4c5b9d8d7ba78f0ee3b5cd1ac8b9e7bb48bc70f09114aaac72470cbe901616c7).

### Fresh BLE-enabled app-only candidates

Both builds used the pinned native Windows PlatformIO environment on local (Core 6.2.0.post1, Espressif32 55.3.37, Arduino-ESP32 3.3.7, ESP-IDF libraries 5.5.0+sha.87912cd291, Xtensa 14.2.0+20251107, esptool 5.1.2). The new outputs are separate from all prior BLE-off and BLE-on checkpoints.

| Device | BIN size and SHA-256 | Matching ELF size and SHA-256 | BLE / touch | App slot margin | Build log |
|---|---|---|---|---:|---|
| X4 Pro | 6,063,296 bytes; 83150d07b2d8f78362959564ecfbfcd1bbafb2c0dea1b8342499ddae56397205 | 99,935,852 bytes; 9289cf5916a1e837d5805a30708965acdd5e365832f283c9a5528d0d3096e8ec | enabled / enabled | 490,304 bytes | <prior-local-archive> |
| X4 Classic | 6,053,936 bytes; 10719a315a977788b8a6cd23bf593d4dff8011757ad7d6123bf1e3e1e5247b7c | 99,547,652 bytes; 97a207a535b0f17345f253470c29361bd6280ea01c41875d4d4a630aa5ad629d | enabled / disabled | 499,664 bytes | <prior-local-archive> |

Artifact folders, matching ELF files, exporter manifests, build-pair.json records, build logs, and esptool 5.1.2 image-info logs are under <prior-local-archive> The BINs identify ESP32-S3, 16 MiB DIO 80 MHz flash, 8 MiB OPI PSRAM, and the existing 6,553,600-byte app partition. Partition-table SHA-256 is 98e02c50532c388d85cc3b7c96d004142dc713b23368d293c881ecdcb419e44e. esptool reported valid image checksums and validation hashes. Both are marked EXPERIMENTAL-NOT-FOR-FLASHING, app-only, and physical validation pending.

PlatformIO reports Pro RAM 99,084/327,680 bytes (30.2%) and flash 6,062,750/6,553,600 bytes (92.5%); Classic RAM 98,940/327,680 bytes (30.2%) and flash 6,053,395/6,553,600 bytes (92.4%). The dedicated IRAM row is full at 16,384/16,384 bytes, but the linker map shows iram0_0_seg spans 0x57700 bytes and places 85,263/84,787 bytes of code in dual-use DIRAM, which still has 157,414/158,033 bytes free. This is not total instruction-memory exhaustion; review shared DIRAM use before adding more IRAM-attributed code. Existing warnings include Arduino FS/SdFat FILE_READ and FILE_WRITE redefinitions, Windows long-path support disabled, and Classic wolfSSL macro redefinitions. No build errors occurred.

The BLE SDK host suite passed 765 checks with 0 failures. Log: <prior-local-archive> SHA-256 d62d45f41e78bcd6bc2f2dae2fb3402026b05f548ea296770bf6c94693fca37c. This covers the SDK BLE host API/decoder and does not exercise the target radio. No QEMU run was repeated: QEMU does not emulate BLE or USB MSC, and prior Pro QEMU / Classic SDL2 evidence belongs to earlier BLE-disabled candidates. The new BINs have not run on either physical device.

The earlier BLE-on candidates remain preserved under milestone s3-ble-profiles-20261201, along with the original BLE-disabled baselines. No prior BIN/ELF, launcher, virtual SD card, or evidence was overwritten. Builds were compile-only; no physical flash, OTA, SD firmware write, commit, push, release, merge, or deployment occurred. The existing write-safety guards remain enabled.

### Next work

1. Track dedicated IRAM and remaining DIRAM placement in future linker maps, and quantify BLE internal-heap/largest-block cost before adding more BLE, touch, font, or synchronization work.
2. Continue the S3-only native-font and bounded PSRAM work, preserving internal reserves and avoiding DMA-critical buffers.
3. Continue reusable Pro touch drawer/preview components as adapters for the shared 1.6.8 menu model; keep Classic button-only and shared conflict behavior upstream-owned.
4. Add a single app-level radio/session coordinator before linking Nearby or any shared sync caller. Keep USB MSC as exclusive SD ownership and require sync/plugin writers to yield.
5. Keep OTA and in-device firmware writes disabled. Physical testing requires an exact-model backup, independent recovery procedure, and separate explicit authorization.
6. Preserve all previous firmware pairs, logs, test evidence, launchers, and virtual SD cards. No stable merge or changes to original-X4 1.6.8, official 1.6.7, Web Emulator, or MihonNooir.
## 2026-12-01 S3 memory, USB/BLE, typography, and Pro interaction continuation

### Preserved BLE firmware checkpoint

The latest firmware pair remains the BLE-enabled app-only checkpoint listed above; these files were re-hashed before this update and were not overwritten:

| Device | BIN | BIN SHA-256 | Matching ELF | ELF SHA-256 |
|---|---|---|---|---|
| Pro | `<prior-local-archive>` (6,063,296 bytes) | `83150d07b2d8f78362959564ecfbfcd1bbafb2c0dea1b8342499ddae56397205` | Same folder, `FolioNooir_1.6.7-X4Pro-BLE-Experimental.elf` (99,935,852 bytes) | `9289cf5916a1e837d5805a30708965acdd5e365832f283c9a5528d0d3096e8ec` |
| Classic | `<prior-local-archive>` (6,053,936 bytes) | `10719a315a977788b8a6cd23bf593d4dff8011757ad7d6123bf1e3e1e5247b7c` | Same folder, `FolioNooir_1.6.7-X4Classic-BLE-Experimental.elf` (99,547,652 bytes) | `97a207a535b0f17345f253470c29361bd6280ea01c41875d4d4a630aa5ad629d` |

Both images use ESP32-S3, board `esp32-s3-devkitc1-n16r8`, 16 MiB DIO flash, 8 MiB OPI PSRAM configuration, the unchanged `partitions.csv` hash `98e02c50532c388d85cc3b7c96d004142dc713b23368d293c881ecdcb419e44e`, and separate Pro touch versus Classic touchless capabilities. Their OTA and SD firmware writes remain disabled. The old BLE-enabled pairs predate the new transient PSRAM reserve policy below and must not be described as containing it.

### Bounded S3 transient memory

- Added `src/util/S3MemoryPolicy.h` for ordinary, short-lived 8-bit transient buffers only. Its default PSRAM policy preserves 64 KiB free and 16 KiB in the largest block after an allocation. It does not select DMA memory, framebuffers, stacks, or shared allocator behavior.
- `PixelCache` keeps its decode band bounded at the existing 24 KiB ceiling, prefers PSRAM only when both reserves remain, and falls back to internal RAM only when the existing 12 KiB reserve remains. Each allocation records separate internal free/largest and PSRAM free/largest values before/after allocation. This path is not firmware-build-certified yet.
- XTC/XTCH retains its existing internal-first policy and 40 KiB post-workspace internal reserve, 8 KiB internal largest-block margin, and 512-byte stream reserve. Its PSRAM fallback now additionally preserves 64 KiB total PSRAM and 16 KiB in the largest block. The 64 KiB workspace ceiling remains unchanged.
- Focused host tests passed 2/2 for PSRAM headroom and XTC workspace thresholds. Log: `<prior-local-archive>` (SHA-256 `35de5c6324f09e191e4154c914b0d3db7abf96f13a32051403e65c949d7c1a7c`). These are deterministic host policy checks; they do not measure actual PSRAM selection, internal reserve, allocation lifetime, IRAM, or DIRAM on hardware.
- Static instruction-memory figures remain those from the previous BLE build maps: dedicated IRAM row 16 KiB fully occupied, with 157,414 Pro and 158,033 Classic bytes of dual-use DIRAM remaining. This is linker-map evidence, not runtime free memory. Runtime instrumentation must keep internal heap, largest internal block, PSRAM heap, largest PSRAM block, IRAM, and DIRAM as distinct measurements.

### BLE, Wi-Fi, USB, storage, and sleep

- `UsbDriveActivity` remains an exclusive SD owner and now reports BLE-resource sensitivity. A focused source-contract suite passed 3/3, confirming the pending-transition gate waits for BLE shutdown before activity execution, the BLE lifecycle does not restart in the transition window, and the main loop yields local SD users while MSC is active. Log: `<prior-local-archive>` (SHA-256 `edb4e2159c923ea45a32656078835cdf531c3d7b414c670dd786978875cb0678`).
- The focused USB activity host test passed, including handoff ordering, exit/eject/disconnect, and timeout behavior; the test now also asserts BLE sensitivity. Log: `<prior-local-archive>` (SHA-256 `4e065e8ea0eb08c44c8b9e571a2e8ca201a51bde095cfc93881fbbb8e41effd0`). It uses host stubs and does not execute NimBLE, TinyUSB, SDMMC, or hardware sleep/wake.
- Current Nooir policy serializes BLE HID against Wi-Fi and waits for BLE teardown before USB MSC. FreeInk NearbyTransfer remains unlinked from Nooir targets; its same-channel STA policy is an SDK-level host result. There is still no common app-level owner for BLE, Wi-Fi sync, Nearby, USB, storage, and sleep. Introduce one at the shared service boundary when the 1.6.8 transport model is available, with explicit ownership and release rather than parallel app-local flags.
- No USB sync protocol or Nearby UX was added. MSC still exposes a raw SD session, so sync, plugins, scans, and writes must yield while the PC owns the card. Radio/SD ownership, BLE reconnection, heap pressure, and sleep interactions require exact-model hardware evidence.

### Typography and touch feature integration

The exact CrossInk v2.0.0 app release revision is `2cdd6117568c8877c3180d5fac8d5b20e55d1ac7`; the S3 font and touch features in that release include static TTF/OTF, publisher-embedded and UI fallback fonts, scalable sizes, single-pass AA, Text Darkness, Pro drawers, sliders, edge gestures, selection handles, and Look Up/Clip actions. The CrossInk SDK gitlink at that tag was not independently resolved during this continuation; the previously reviewed CrossInk main snapshot `d53849e1c620b7d600d9fe02b544fdf1534d4f51` used SDK `f7fa9b6871192ea27d8aa37a03beaa749462c3ab`. CrossPoint comparison remains pinned to `4ad46a1875eb082edada02615940b9f195944537`; this Nooir worktree's FreeInk SDK base is `de19f154ef0963879592f3baf6da68606122797c`.

Nooir still uses its existing generated `.cpfont`/`EpdFont` path. `FreeInkFont` (`TtfFont`/`FtFont`) is present in the pinned SDK tree but is not linked in the Pro/Classic PlatformIO profiles. The renderer, font registry, EPUB font resolution, alpha-to-e-ink mapping, invalidation, and bounded glyph-cache lifetime need a deliberate adapter. The preserved BLE images have only about 490 KiB of app-slot headroom, so enabling the full FreeType/CFF path before measuring link size and task stack is not justified. Preserve `.cpfont` as fallback and keep variable fonts/collections outside the initial static TTF/OTF scope.

The Pro profile already has touch and swipe routes; Classic remains touchless and button-driven. There is no reusable in-reader drawer component or actual-page live preview adapter yet. Implement a thin Pro input/render adapter against the shared 1.6.8 Reader action/settings model when that interface is available; keep font settings, persistence, actions, and conflict policy owned by the shared model. Do not fork shared settings architecture. The requested touch sliders, edge gesture zones, text-selection handles, floating dictionary/clipping actions, and lighting gestures remain unimplemented or unvalidated on current hardware.

### Build and restart status

The new memory changes were not included in the preserved BIN/ELF files. No new firmware build was attempted because the available local native PlatformIO virtual environments currently fail a standard launch with `ModuleNotFoundError: semantic_version`; adding the already cached uv archive paths process-locally allows the command to start but reports Core `6.1.19`, while the previous build identity was recorded as `6.2.0.post1`. No package was installed, no global or shared environment was changed, and no alternate Core was used. Reconcile the exact pinned local PlatformIO environment before the next Pro/Classic build; then build both into fresh named artifact folders and update BIN/ELF hashes and map usage.

No firmware was flashed. No release, stable merge, or changes to the original-X4 1.6.8, official 1.6.7, standalone Web Emulator, Status Bar, or MihonNooir workstreams occurred. Preserve the known original recovery gate: exact-model backup and an independent validated recovery route are required before any separately approved physical write.

## 2026-12-01 capability checkpoint addendum

The BLE-enabled Pro and Classic BIN/ELF pairs above remain unchanged and hash-verified. Their build-pair records identify root commit 04bda759eb0fa67fd05e41bd59752c9c4c87aafc and the build-time source-delta SHA-256 1b8adae97f0b8650baa94cd1eee2a7f722640871810202681849553d26d012bb. The root and SDK trees were dirty at that build; the sidecars record the dirty state. These images do not contain the later S3 transient-memory policy.

The pinned local PlatformIO launch still fails to import semantic_version. Supplying existing uv cache folders through process-local PYTHONPATH starts PlatformIO Core 6.1.19, which differs from the certified BLE pair's recorded Core 6.2.0.post1. Full output is at <prior-local-archive> (SHA-256 A2DE3EB645D1BCB52A1592B7A3A8054DECFC40232710B17DA4FE92459ADD53EC). No substitute Core or new firmware build was used.

Final focused results:
- S3 PSRAM policy/XTC host tests: 2/2 passed. Log SHA-256 35de5c6324f09e191e4154c914b0d3db7abf96f13a32051403e65c949d7c1a7c.
- BLE/USB entry, exclusive SD ownership, stop acknowledgement and post-USB readmission source contracts: 4/4 passed. Log SHA-256 ef7222b223847648a4d744b5871ef01d6740e7e4d6ad450e401eac7d0de92c5b.
- USB Drive host activity lifecycle/eject/exit suite passed. Log SHA-256 4e065e8ea0eb08c44c8b9e571a2e8ca201a51bde095cfc93881fbbb8e41effd0.
- FreeInk USB MSC host suite passed, including checked sync, error latching, eject ownership and I/O drain. The new 40-sector case passed: aligned reads and writes used three 16-sector-bounded device operations and invoked watchdog service and task yield for every chunk. Logs: usb-storage-host-functional-final.log SHA-256 29bcf64a6336392bdafa566f67490644d8d62646deff452b1dd159fd375f539d; usb-storage-watchdog-chunking-final.log SHA-256 aeeabf943b7610ee9bcB75b555d83355c9ca01fc416f4f168ec4f95d455598bf.
- Existing BLE SDK API/decoder suite: 765 checks, 0 failures; log SHA-256 d62d45f41e78bcd6bc2f2dae2fb3402026b05f548ea296770bf6c94693fca37c. BLE keyboard host suite: 739 checks, 0 failures; log SHA-256 0a10720209786704401b9b5a15552e17647bcd93a73c40379a5de2db94ea708d. Nearby Wi-Fi ownership and ESP-NOW lifecycle host checks passed; lifecycle log SHA-256 218ad9da0b6b19a8b7c18dbe1064434865813a0a5bca9700b864cf42431972dd.

FreeInk SDK source work is committed locally as 2418201 on codex/nooir-s3-capability-20261201, based on SDK de19f154ef0963879592f3baf6da68606122797c. It includes BLE reconnect admission, fail-closed same-channel Nearby Wi-Fi ownership, and watchdog-aware USB MSC I/O with host tests. It has not been backed up remotely. The upstream Free-Ink repository rejected writes and the connected GitHub integration has no write access there. Automatic approval review then rejected uploading these SDK files to the separate toshio2011/freeink-sdk fork because that destination was not explicitly authorized. No SDK branch was pushed and no workaround was attempted. The local SDK commit and worktree are preserved; remote backup requires explicit approval for that repository destination.

Native typography remains unintegrated: pinned SDK FreeInkFont provides TtfFont with borrowed font bytes and a caller-sized glyph arena, but Nooir still uses cpfont/EpdFont and has no renderer/font-registry/EPUB-font adapter. Pro drawer/live-page preview and touch action adapters remain unimplemented; common settings/actions stay owned by original-X4 1.6.8. Classic remains button-only. The 1.6.7 sync, Nearby workflows, plugins, resource packs, common status bars, shared Dark Mode, and conflict model remain outside S3 ownership.

The new firmware code was not built. QEMU/SDL2 were not rerun. No physical hardware, BLE radio, USB host, SDMMC, PSRAM training, panel, sleep/wake, touch, battery or recovery behavior is certified. Existing OTA and SD firmware-write safeguards remain enabled; no physical flash, stable merge, release or deployment occurred.

## 2026-12-01 follow-up — SDK backup, font-cache PSRAM, and CrossInk v2.0.0

### Exact SDK backup

The user explicitly authorized the two named repositories and development branches. The SDK changes are now backed up at [FreeInk SDK development commit `4d01f71`](https://github.com/toshio2011/freeink-sdk/commit/4d01f71ec5f322987cad4a309684ae2f6f6dc047), branch [`codex/nooir-s3-capability-20261201`](https://github.com/toshio2011/freeink-sdk/tree/codex/nooir-s3-capability-20261201). This GitHub-generated commit is based on SDK `de19f154ef0963879592f3baf6da68606122797c`; all 20 uploaded blob SHAs match the reviewed local tree exactly. Its tree SHA is `f9c3b30b320dbe7658c9d9e447d2cd881539806d`. The earlier local commit `241820166e4cfd120e969ead80e31d70e284c946` remains preserved on `codex/nooir-s3-capability-20261201`; its tree is identical to the published commit, although its commit SHA differs because the GitHub API created the remote commit. The Nooir parent changes the `freeink-sdk-s3` submodule URL to the user fork and pins the exact published SDK commit. No upstream Free-Ink branch was written.

### Bounded cpfont bitmap cache in PSRAM

`lib/EpdFont/SdCardFont.cpp` now places only the disposable `.cpfont` mini bitmap byte arena in external PSRAM when the request is at least 8 KiB and allocation preserves at least 64 KiB total PSRAM and 16 KiB in the largest block. Glyph metrics, intervals, advances, kerning, and lookup tables remain in internal memory. This buffer is CPU-read during drawing, is not DMA/framebuffer memory, and does not move task stacks. If PSRAM admission or allocation fails, the existing internal prewarm admission/reserve path remains the fallback. The `SDMEM`/`S3MEM` accounting distinguishes cached bitmap bytes in internal RAM and PSRAM.

The changed code and policy test are in the S3 root source tree. A focused build of the existing `XtcThumbnailStreamTest` target succeeded; its two `S3MemoryPolicy` tests passed, covering the 8 KiB threshold and both reserve boundaries. The test log is `<prior-local-archive>`; the earlier malformed filter invocation is preserved as `s3-font-psram-focused-test-run-01.log`. This did not compile the ESP-IDF allocator branch or prove PSRAM use, glyph render performance, or memory-watermark improvement. No firmware BIN/ELF was rebuilt.

### CrossInk v2.0.0 source review

The signed [CrossInk v2.0.0 release](https://github.com/uxjulia/CrossInk/releases/tag/v2.0.0) resolves to app commit `2cdd6117568c8877c3180d5fac8d5b20e55d1ac7` and SDK gitlink `f7fa9b6871192ea27d8aa37a03beaa749462c3ab`. The pinned Nooir SDK `de19f154ef0963879592f3baf6da68606122797c` descends from that SDK revision and is seven commits ahead of it.

CrossInk's v2.0.0 notes and source include S3 native TTF and static OTF, publisher-embedded EPUB fonts, UI fallback fonts, scalable sizes, single-pass anti-aliasing on Pro/Classic, touch drawers, reader touch controls, adjustable text-selection handles, floating Look Up/Clip actions, and configurable edge actions. Variable fonts and font collections remain unsupported. Its `lib/ScalableFont/HalScalableFont.*` adapter uses the SDK `FtFont`, streams files through bounded windows, and owns bounded PSRAM arenas/caches. This is the implementation reference; those capabilities are not yet integrated into Nooir.

Nooir still renders `.cpfont` through `EpdFont`, and its PlatformIO app profiles do not link `FreeInkFont`. `GfxRenderer`/`EpdFontData` do not yet expose the scalable-font bitmap callback and ownership adapter used upstream. Continue by adapting that renderer boundary while retaining cpfont, then resolve embedded-font lookup, UI fallback, point-size mapping, cache invalidation, grayscale/AA behavior, and bounded stack/PSRAM costs. Keep common font settings, Text Darkness, and Reader menu/action ownership with original-X4 1.6.8.

Pro already has touch/swipe menu input and frontlight controls, but its current Reader menu is an activity rather than a compact drawer with the live page behind it. Do not add a second settings model. The S3 contribution should be Pro touch input/render adapters for the shared 1.6.8 action/settings model. Classic remains touch-disabled and uses physical buttons.

### Remaining immediate work and limitations

1. Restore the exact local PlatformIO Core launch without modifying shared/global environments; build new Pro and Classic pairs only after source changes compile with the certified toolchain.
2. Add target logging and measurements that distinguish byte-addressable internal DRAM/DIRAM capability, executable IRAM capability, PSRAM, largest blocks, low-water marks, and task stack watermarks. Capability totals may overlap on ESP32-S3 and must not be summed as disjoint pools.
3. Exercise `.cpfont` and image decode caches on both target builds, measuring cold/warm Reader time and memory before extending PSRAM placement to more caches.
4. Adapt native-font rendering behind a Pro/Classic S3 opt-in, retain cpfont fallback, and measure flash/IRAM/stack/PSRAM before enabling more FreeType options.
5. Add the app-level radio/storage session coordinator before linking Nearby or shared sync. Preserve BLE suspend/resume around USB MSC and yield all SD users while MSC owns the card.
6. Build Pro drawer adapters only against the shared 1.6.8 menu/settings actions; leave Classic button navigation separate.

The preserved BLE BIN/ELF hashes remain those in the previous artifact tables. They predate the cpfont bitmap allocator. OTA and SD firmware writes remain disabled. Physical flash readiness is still blocked on an exact-model full backup and independent tested recovery route; no physical flashing, stable merge, release, or deployment occurred.

### Evidence digest and current integration boundary

The focused policy test log `s3-font-psram-policy-test-run-02.log` has SHA-256 `5c6c9e08a1e037b27518a16f7e980a6791542eb47195813c9a5641d7aa1c202e` (2/2 passed). The preserved malformed-filter attempt `s3-font-psram-focused-test-run-01.log` has SHA-256 `04f02c0a59242627a3d4a2877654408852e0c0f74b50aae63862454d78ffa722`; it failed because of command quoting, not a product test failure. The SDK remote tree, parent submodule URL, and gitlink are verified as described above. Native font rendering and the Pro Reader drawer are the next implementation stages; the current top-edge swipe still opens the full menu activity.

### Pro drawer input groundwork

A pure, allocation-free classifier in `src/activities/reader/ReaderDrawerGesture.h` recognizes left/right edge-swipe open and dismiss transitions. It requires both touch capability and the touch-controls setting; Classic is rejected by policy. The existing local-hosted CMake build passed four focused tests. Log `<prior-local-archive>` SHA-256: `a813f95b1f6877efc2d7d1435523b8a2888ca6df1bd4716cb3597ef57602a56b`. The classifier is not connected to the current menu or renderer. It is an input adapter for eventual use with the shared 1.6.8 action model; no live-page drawer, animation, or Classic touch support is claimed.

### Latest focused S3 policy and gesture run

The final focused host run for this checkpoint passed **7/7** tests: three `S3MemoryPolicy` boundaries (including the 24 KiB internal reserve) and four Pro drawer gesture cases. Log: `<prior-local-archive>`; SHA-256 `3e416b9c2a0c60131f5c193c0eac48fa543a0a4c65bfdab63e2d146a76588316`. The font allocator firmware branch remains uncompiled; exact local PlatformIO Core is 6.1.19 and lacks `semantic_version`, and no substitution was made.

### Drawer adapter portability re-run

After switching the new header to standard fixed-width integer names and adding final newlines, the focused `ReaderDrawerGesture` target rebuilt and passed 4/4 again. Log: `<prior-local-archive>`; SHA-256 `b9495f7902d63f4fa2c37246c9ecc82673234c79209b3f618703af5764b1429d`. No gesture behavior changed in this cleanup.

### Native font raster bridge groundwork

`src/util/S3RasterGlyphAdapter.h` adds an allocation-free conversion from FreeInkFont-style 8-bit glyph coverage to the existing packed 2-bit `EpdFont` bitmap order. It bounds dimensions to `EpdGlyph` limits, validates caller-owned capacity before writing, and leaves the current `.cpfont` renderer untouched. Combined focused tests passed **10/10** (three memory-policy, four drawer-policy, three raster packing tests). Log: `<prior-local-archive>`; SHA-256 `f7087444caebf788c12aa60c983637654fccaab559b4493137558d286fecd7cd`. This helper is not yet called by `GfxRenderer` and does not implement TTF/OTF discovery, embedded-font decoding, layout metrics, fallback, or a glyph cache. No firmware build or font timing measurement was made.
## 2026-12-02 — Candidate-03 native font loader and S3 allocator checkpoint

**Workstream status: ACTIVE.** The authoritative checkout remains `<prior-local-archive>`, branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, base commit `a813188726288d2efb28e78e099cd5c49eae55aa`. PlatformIO ran through `<prior-local-archive>`; `--version` verified Core `6.2.0.post1` (verification log SHA-256 `334619178c993fcdfa5aed6cfab2ff25170bb945655fd293055938fcf7d9db3b`). It uses the pinned local package home; `<separate-legacy-platformio-installation>` Core 6.1.19 and the shared toolchains were not changed.

### Implementation completed in source

- FreeInk `FtFont` is now connected to the existing SD font registry, family selection, `SdCardFontManager` owner lifecycle, runtime `EpdFontFamily`, and Reader font path behind `FREEINK_CAP_NATIVE_FONTS`. It discovers `.ttf` and static `.otf` files in an existing font-family directory. A `.cpfont` family takes precedence when both formats are present. Native faces are streamed from the SD card through one retained `HalFile`, limited to 24 MiB, inspected before initialization, and released when the Reader font owner is released.
- Existing Reader size choices map to scalable 12/14/16/18 pt faces at the current 150-DPI convention. Four regular/bold/italic/bold-italic style adapters share one bounded 16 KiB glyph workspace. GSUB and GPOS budgets are capped at 64 KiB and 128 KiB. Font discovery and native face initialization remain lazy until Reader entry; Home does not retain an open native font file.
- The FreeInk allocator preserves 64 KiB PSRAM free space, a 16 KiB largest-block margin, and a 24 KiB internal-heap reserve. If a PSRAM workspace allocation loses a race after the policy snapshot, it now rechecks and may fall back to internal RAM only when the same reserve and contiguous-block bounds still pass. It does not redirect DMA, framebuffer, stack, or SDK hardware allocations.
- The native-font manager field and call sites are now compile-time gated, so C3 builds do not carry the S3 native-family pointer in `LoadedFont`. This small C3-layout isolation was added after candidate-03 was built; the S3 capability macro is enabled in both candidate profiles, so this guard does not change their effective compiled code. No C3 firmware build was performed.
- Existing `.cpfont` behavior and built-in fallback remain. No proprietary or third-party font assets were added.

Focused host validation passed **9/9** for S3 memory policy and FreeInk raster adapter behavior. This validates policy boundaries and the rendering adapter, not SD streaming or runtime `FtFont` initialization. Build log: `<prior-local-archive>`, SHA-256 `7dd9ecdb48a291c6b3fd7ad05dd8bb10c075a2aad1ed77379fc9fa84d8ff85d5`; target build log SHA-256 `48296025871afa997b367e10a8343d018a7417617e5dccc73f1e3683be0f259c`.

### Fresh candidate-03 firmware

Both BLE-enabled device profiles compiled successfully with the same pinned toolchain: Espressif32 `55.3.37`, Arduino-ESP32 `3.3.7` / ESP-IDF libraries `5.5.0+sha.87912cd291`, esptool `5.1.2`, Xtensa `14.2.0+20251107`. Profiles remain separate: `nooir167_x4pro_ble_exp` enables Pro touch/frontlight/warmth; `nooir167_x4classic_ble_exp` remains touchless and without lighting. Both target ESP32-S3 DevKitC-1 N16R8, 16 MiB DIO flash at 80 MHz, 8 MiB OPI PSRAM, and the unchanged `0x640000` app slot / partition SHA-256 `98e02c50532c388d85cc3b7c96d004142dc713b23368d293c881ecdcb419e44e`.

| Device / environment | BIN size and SHA-256 | Matching ELF size and SHA-256 | Static build use |
|---|---|---|---|
| Pro / `nooir167_x4pro_ble_exp` | 6,144,256 bytes; `28c9a400f40b038be4e7907a4492254ec7c5d0970caece176832c541799aa028` | 102,894,100 bytes; `48ab8495545c6ecf1ba80393dc33c17046f3f16ad1fca6c14ade5fabb84f83a0` | SUCCESS 125.14 s; RAM 99,148/327,680 (30.3%); flash 6,143,722/6,553,600 (93.7%); DIRAM 184,410/341,760 (53.96%); IRAM 16,384/16,384 (100%). |
| Classic / `nooir167_x4classic_ble_exp` | 6,135,008 bytes; `475381fcee8446574c6ed44cdf6eb16806b618e081c500de0ef2b63c5168b08c` | 102,550,832 bytes; `99008c9fafb032513f73832782d671b4ad7dc5f91b86719420907c73f46182d7` | SUCCESS 139.00 s; RAM 99,004/327,680 (30.2%); flash 6,134,475/6,553,600 (93.6%); DIRAM 183,791/341,760 (53.78%); IRAM 16,384/16,384 (100%). |

The matching app-only BIN/ELF pairs and exporter manifests are preserved under `<prior-local-archive>`. The BIN manifests hash to Pro `a4d6dd6ad702decb349fe02b15a88a7e8cedc44c64a79e65450a2f22319d6bbe` and Classic `5471c01d4e067a313cc2c9ebc4ecde2e1460520bfe640647ee52a086f1de87f0`. Pro build log `<same local evidence folder>` SHA-256 `e8159b7f454b7f4a34cb5c1f680372c0489a85895240b50d112b4cdf4614291d`; Classic build log `<same local evidence folder>` SHA-256 `8ee7379ee1d67bdb36538ecf4fd1cfd646e17106d58ab83c12ba2237377b8277`.

The exporter sidecars report source commit `a813188726288d2efb28e78e099cd5c49eae55aa`, a dirty source tree, and the then-current source-delta SHA-256 `3c30f98f02a6bb30d2cd38fb66705b0190a1d01a27062d7a39a73a1c675407b5`. This manifest is historical build-input evidence; the new source-delta entry below reconciles the native loader, allocator fallback, source hashes, and candidate-03 outputs. Sidecars classify both files as ESP32-S3 application-only, experimental, `flash_performed=false`, `is_for_flashing=false`, with physical validation pending. They are not physical-flash images.

Existing candidate-01 and candidate-02 BIN/ELF pairs were independently re-hashed and match their prior handoff values; they remain unchanged. Candidate-03 has **not** been run in QEMU or SDL2. Prior Pro QEMU Reader checkpoints and Classic SDL2 results remain tied to their recorded older firmware/source revisions. No physical device was tested or flashed.

Warnings retained in the build logs: existing SdFat/Arduino `FILE_READ` and `FILE_WRITE` macro redefinitions, the unrelated `nooir_version` option warning, and the Windows long-path-support notice. Neither build reported a compile/link error. IRAM is fully occupied in both profiles and remains a hardware-safety/performance concern; static RAM figures do not report runtime PSRAM, largest free block, minimum heap, or stack high-water.

### Remaining work and restart order

1. Run a controlled TTF/static OTF runtime test against a known redistributable fixture on a disposable virtual SD, checking discovery, invalid-file rejection, Reader layout, missing glyph fallback, close/reopen, and font-owner release. Record actual internal/PSRAM free and largest blocks before/after; candidate-03 has not exercised an `FtFont` instance.
2. Add embedded EPUB font handling, a general UI fallback chain, glyph caching, single-pass alpha/text-darkness integration, and a user-facing native-family workflow only after bounded runtime and licensing checks. Preserve `.cpfont` and the existing shared settings model.
3. Keep the Pro drawer adapter input-only until the shared 1.6.8 `ReaderSettingsDrawerModel` stabilizes. It currently exists as uncommitted work in a separate 1.6.8 worktree and is not in this branch. Do not copy that model or its settings UI here. Classic remains touchless.
4. Review map attribution for the 100% IRAM use before adding BLE, font, touch, or synchronization code. Then perform focused BLE suspend/resume + USB MSC ownership and radio/SDMMC/render/sleep lifecycle checks. Do not repeat completed QEMU/SDL2 tests without a concrete change that they exercise.

No physical firmware write, public release, stable merge, or deployment occurred. OTA and SD firmware-write safeguards remain enabled. Safe stock backup and an independently validated recovery route are still prerequisites to any separately approved physical write.

---

## 2026-12-02 Cloud S3 baseline and QEMU handoff

**Verified source:** `toshio2011/folio-nooir`, branch `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`, commit `2756113f2ebd9e8c05cf33e817655f1883fa338f`. SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`. Toolchain: Python `3.12.14`, pioarduino Core `6.2.0.post1`, semantic-version `2.10.0`, pioarduino/espressif32 `55.03.37`, Arduino ESP32 `3.3.7`, Xtensa `14.2.0+20251107`, esptool `5.1.2`. System CA `/etc/ssl/certs/ca-certificates.crt`; strict TLS verification remained enabled.

The latest runtime observation was policy revision 2, current/enforced/unrestricted. `api.registry.platformio.org` and `api.registry.nm1.platformio.org` each returned HTTP 200 with TLS verify result 0. Network narrowing has not yet been proven safe: a fresh restricted-policy dependency/build plus QEMU/SDL2 setup is required before changing the reusable policy. Candidate domains to validate include the PlatformIO registries, PyPI package hosts, and GitHub clone/release/CDN hosts; do not treat this preliminary list as a tested complete allowlist.

## 2026-12-04 — C3 publisher-font provider S3 bridge

C3 provider checkpoint `408572556d5828678e6df1275b5fdf5ab07176d1` passed its owner-reported host regression, production firmware build and QEMU boot in Actions `47306568342`. S3 Actions `47309543254` passed host CTest, Classic static OTF/CFF rendering and native UI fallback coverage. From S3 source parent `a66084d72bbe0905a8fbf2faa783911c5143905e`, this continuation imports the C3 catalog, CSS `@font-face` discovery, ZIP CRC/resource adapter and exact provider tests. The new bridge stages a validated face under a private SD directory with an 8 MiB resource bound, 4 KiB chunks, readback CRC/signature verification and atomic promotion. `S3NativeFontSource` owns the open staged resource through FreeType rendering and removes it on release; startup removes only bounded private orphan files.

The Reader now has an S3 publisher-font session that registers a selected family at the current scalable size, uses the existing selected Nooir/SD family as a missing-CJK fallback, and releases the runtime mapping and staged SD file on Reader exit. The shared family-ID field round-trips in S3 profile settings; this branch still needs the C3 per-book `ReaderPersonalizationStore` and shared selection UI. No competing parser, settings store or menu was added. Picco has not yet received this bridge; its owner should consume the same interface after coordination.

Focused publisher provider/staging tests pass 31/31, including a real SDK TTF through the S3 random-access renderer; the settings serialization source contract passes 4/4. Firmware/QEMU acceptance and current-source BIN/ELF artifacts are pending the pinned Pro/Classic builds. Full results and limits: [`docs/validation/S3_PUBLISHER_FONT_STAGING_BRIDGE_2026-12-04.md`](docs/validation/S3_PUBLISHER_FONT_STAGING_BRIDGE_2026-12-04.md).

C3's external language/CPHY resource work measured 322,838 bytes net saved and approximately 88% app flash on C3. S3 still embeds its current translations and serialized Hypher tries. Measure Pro and Classic separately after integrating the shared asset catalog, CPHY format, language cache and SD/PSRAM cache backend; preserve offline fallback and do not alter partitions. C3 results are not S3 size evidence.

### Preserved exact-checkpoint app-only pairs

| Target | BIN bytes / SHA-256 | Matching ELF bytes / SHA-256 | Static memory |
|---|---|---|---|
| `nooir167_x4pro_ble_exp` | 6,143,488 / `9f61f58e5f5e3db6ce02d259ff4f80758a4ae8d2446497bf58b87b7556709475` | 102,610,512 / `eaf1f32d7063e4852d4682b74f75b0d721635ed031ceffc7567b613f4499e966` | RAM 99,164/327,680 (30.3%); app flash 6,142,954/6,553,600 (93.7%); DIRAM 184,426/341,760 (53.96%); IRAM 16,384/16,384 (100%). |
| `nooir167_x4classic_ble_exp` | 6,134,304 / `5227ce398cc50fac1284e3b0bcce4efbf039fe27b13a40a8f8264b98a5261ec4` | 102,267,412 / `20b55b855407c624c38523f5ffcad64e8eb414c95379fa3528bc265b2fa3cc6a` | RAM 99,004/327,680 (30.2%); app flash 6,133,763/6,553,600 (93.6%); DIRAM 184,426/341,760 (53.96%); IRAM 16,384/16,384 (100%). |

These preserved packages are in `.cloud/firmware/deliverable-2756113/`; the complete archive is `.cloud/firmware/FolioNooir_S3_checkpoint-2756113.zip`. Manifests mark the app images `EXPERIMENTAL-NOT-FOR-FLASHING`, `is_for_flashing=false`, and `flash_performed=false`. Firmware safeguards remain `NOOIR_DISABLE_FIRMWARE_FLASHING=1` and `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1`.

### Regressions and Pro QEMU

Exact checkpoint regressions: Python firmware-artifact tests 5/5; firmware-write-safeguard contract 1/1; `S3RasterGlyphAdapterTest` 3/3. Pinned SDK host font tests with CFF enabled: FtFont 42/42, then two option suites 7/7 each; OpenDyslexic OTF was accepted by this host parser.

Using eink-qemu `0.9.2` on the Pro machine, exact checkpoint TTF run passed 24 steps, three page renders, Reader exit/reopen. Median total render 2,285 ms; median BW render 182 ms. DejaVuSans TTF loaded, glyph cache activity and heap snapshots were recorded. Malformed-font fallback passed 14 steps: malformed font rejected, built-in fallback rendered, Reader exited. The `settings.json` fixtures failed the loader's format-migration temp validation/save phase; settings persistence and process-restart survival are therefore not claimed. The CFF-disabled exact checkpoint rejected OpenDyslexic static OTF as unsupported.

A separate Pro BLE/CFF roadmap probe, built from the same source commit with `-DFREEINK_FONT_ENABLE_CFF=1`, passed the 24-step OTF load/render/exit/reopen run. Its BIN SHA-256 is `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08`, ELF SHA-256 `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445`. RAM 99,164/327,680 (30.3%); flash 6,207,474/6,553,600 (94.7%); DIRAM 184,426/341,760 (53.96%); IRAM 100%. It is separately stored under `.cloud/roadmap-cff-candidate-01/`; it does not replace the checkpoint pair.

### 1.6.8 application boundary

The published C3/1.6.8 development source was inspected read-only at `45a9f2cb44059e44e075a058a75ed2241d22b3bc`. The user's clean regression/compile result is recorded as user-reported 859/859 plus successful firmware compilation. Its handoff shows shared Reader drawers/presets, Text Darkness, local resource packs, Bookish, status controls, annotations, journal/statistics and auto-turn progress. Reconcile individual feature integration against `docs/S3_C3_FEATURE_PARITY.md`; do not describe all those systems as unavailable, but do not imply they are integrated or S3-tested. C3/1.6.8 retains shared application ownership; S3 owns hardware-specific adapters.

No flashing, stable merge or public release occurred. Pro physical behavior, Classic SDL2 cloud coverage, restart persistence, BLE/USB/Wi-Fi/SDMMC coexistence, and all physical recovery/validation remain open.

### 2026-12-02 follow-up — integrated CFF profile build

`experimental_x4_s3` now defines `FREEINK_FONT_ENABLE_CFF=1`; both X4 Pro and X4 Classic BLE experimental environments inherit it. C3 profiles do not inherit this S3 setting. The preserved exact-checkpoint artifacts above remain unchanged.

- Pro CFF-enabled probe from source checkpoint `2756113f2ebd9e8c05cf33e817655f1883fa338f`: BIN `6,208,016` B, SHA-256 `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08`; ELF `103,290,192` B, SHA-256 `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445`. Memory: app flash `6,207,474/6,553,600` (94.7%), RAM `99,164/327,680` (30.3%), DIRAM `184,426/341,760` (53.96%), IRAM `16,384/16,384` (100%). Pro QEMU loaded OpenDyslexic static OTF, rendered three pages, exercised glyph cache, Reader exit/reopen, 24/24 script steps.
- Classic integrated profile build succeeded after setting the S3 profile flag: BIN `6,198,656` B, SHA-256 `875091e16ec795afc813a410b8f45d02c1eaff1d8340c21e428ff742d78ebddd`; ELF `102,913,436` B, SHA-256 `aac7a3de2c8d9b99b99989dd2b94db8832eebe6c06d6720080ebbd1583e88eab`. Memory: app flash `6,198,115/6,553,600` (94.6%), RAM `99,004/327,680` (30.2%), DIRAM `183,791/341,760` (53.78%), IRAM `16,384/16,384` (100%). Classic BIN/ELF/log/report are separately preserved in `.cloud/firmware/candidate-cff-integrated/`.

CFF adds approximately 64.5 KB of reported app flash to Pro (from its prior CFF-disabled profile) and 64.4 KB to Classic; static RAM/DIRAM and IRAM figures are unchanged. Runtime PSRAM effect is not yet measured on Classic, and physical device validation is not claimed. The existing Pro CFF candidate and QEMU run use the same source commit and define; the new profile integration still needs a committed source hash and clean paired rebuild before final promotion.

Settings migration remains open and fixture-specificity is unproven; see `docs/investigations/S3_QEMU_SETTINGS_MIGRATION.md`. The user-reported C3 859/859 regression/compile checkpoint remains separate and C3 was read-only throughout.
# 2026-12-03 — Classic SDL2 native CFF host validation

Source checkpoint `55a80a3b3e4e22e7d5f2382441fcd8cef0ff0ef6` is published on `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`. GitHub Actions run `47157678226` passed: CTest 732/732; standard Classic SDL2 button smoke, five-format Reader lifecycle, and button-driven Reader settings/restart; plus an isolated CFF-enabled Classic SDL2 build and rendering run.

The simulator loaded `OpenDyslexic-Regular.otf` on both Reader entries. Built-in and CFF cover hashes matched (cover contains no body text); the text-page hashes differed (`091ab09e…e98fe0` built-in, `dfb6151e…a33bd` CFF). Page turn changed pixels and the same page was restored after Reader exit/reopen. Full source/environment provenance and hashes: `docs/validation/S3_CLASSIC_SDL2_CFF_2026-12-03.md`.

This is Classic SDL2 host simulation, not firmware QEMU or physical validation. The default Classic simulator profile and firmware functionality are unchanged; CFF was enabled only for the isolated host profile. Embedded EPUB fonts, UI fallback, malformed font recovery, long-session glyph-cache/PSRAM behavior, sleep/USB ownership and physical rendering remain open. Evidence is durably stored in the private archive as `folio-nooir/s3/validation/2026-12-03-classic-sdl2-cff/evidence.zip` (535,802 bytes; SHA-256/LFS OID `504978214a266f598615e6ce200a5e472c8163b1762a8ec65d51a5e65478ff56`). Payload commit `a6fd439aec8e5ac5c79386898c56abbba3ffce70`; recovery/index commit `84af31acf42edb60543b32351b8210781b980ace`. Mandatory LFS pointer verification passed; a fresh shallow clone retrieved the object, verified the outer checksum, passed ZIP integrity, and checked all 52 embedded hashes.
# 2026-12-04 — C3 shared Reader touch policy consumed by S3

S3 source checkpoint `4f40fb0193ed28bf2a5072ae0431168207ad90ad` consumes the authoritative C3 policy at `32e04ef75ecd7f4a1b01de27ba06718f58af4ff2`, with simulator follow-up `d8eb63a94901744beed724528a03a4614c73de34` and roadmap update `55dc458ce1605556217b88ee350be0760906f23d`. The shared policy header is byte-identical (SHA-256 `220cb9953a065087b7953586cfb0115cf748abf2cfc42bc47e6f245ff298f0b1`). S3 owns hardware/input adapters and the lock-transition neutral-frame gate; C3 remains owner of shared actions, settings and menus.

Exact-source evidence: CTest 752/752; Pro firmware QEMU passed EPUB, TXT, XTC, XTCH and CBZ with whole-Reader touch lock inertness, physical page navigation and cold-restart reading-position restoration. Classic SDL2 passed five-format Reader lifecycle and button-driven 14→16 pt reflow/persistence/restart. Pro app BIN/ELF/map SHA-256: `d88b94ee3f06a1a36f949cfaf92a9f17258f4394e53a81ec1d1609c2e97498cd` / `1e1271729ec1c2a5c7ded12e35da4cf5e09855eafb47522ad922a204fd0ea536` / `34a66a7f866981532efebe5cd71b4c65d04b3b9300a38ed66561e5e3b022aacb`. Classic app BIN/ELF/map SHA-256: `6db71dd08970b7090502f6054f44f7d7e56479623d3c196b9013edf32132e427` / `b32e5a1028f2465bdbb76fbddd96bf0a30b62d5f5adbb324535fa944d74a5f2a` / `d03a6b52352937f68edd907f26ad48c0b2abe4180fde1080bed9585ba25d1255`. Both builds are experimental app-only outputs; flash and recovery were not performed. See [`docs/validation/S3_SHARED_TOUCH_POLICY_2026-12-04.md`](docs/validation/S3_SHARED_TOUCH_POLICY_2026-12-04.md) for SDK/toolchain pins, resource reports, Picco evidence and test limits.

Picco forward-port consumes the same touch gate and frontlight action, preserves GPIO6 function-switch assignment and tilt adapter. Firmware source ancestry `6b759caa` compiled with safeguards enabled. The published runner at `06554112` passed all five SDL2 formats for lock inertness, switch unlock, frontlight panel shortcut, Reader lifecycle and page turns. The panel dispatches `FAST_REFRESH`; this is host simulator evidence, not physical partial-region waveform or ghosting validation. The simulator lacks a dedicated Back key and did not close the Reader for synthetic Back/Home input; the tested runner uses existing touch gestures. Picco host mock suites and simulator build passed. Durable evidence is archived at `folio-nooir/s3/checkpoints/2026-12-04-touch-policy-4f40fb01/bundle.zip` (149,587,299 bytes, SHA-256/LFS OID `486a6ae9f68c2736b868ab27dd5f59a61f4209633de838c69ab6c072bf8e50de`). Staged-pointer verification passed; a fresh depth-one clone verified the outer checksum, ZIP integrity and all 323 embedded hashes. No physical flashing, stable merge or public release occurred.


### 2026-12-04 — C3 publisher-font SD bridge checkpoint

The S3 development branch contains reviewed source checkpoint `f8678f7d11a3262c12d4c1759a11f1328cf3fd19`, pushed normally to the existing branch. It imports C3 catalog/CSS/ZIP provider contract `408572556d5828678e6df1275b5fdf5ab07176d1` and stages verified publisher font bodies into a bounded private SD directory before native random-access rendering. Host CTest passed 783/783, including staging commit/abort, CRC/signature integrity, source lifetime, generation identity, orphan cleanup, and rendering a real SDK TTF through the adapter. Settings schema checks passed 4/4.

Exact-source firmware builds passed with flashing disabled. Pro app usage is 6,231,726/6,553,600 B (95.1%); Classic 6,228,467/6,553,600 B (95.0%). Dedicated IRAM is full on both; DIRAM is Pro 184,466/341,760 B and Classic 183,831/341,760 B. Both images contain 319,000 B generated translations and 350,397 B of ten hyphenation tries. These are before external-resource baselines; S3 has not yet integrated the C3 language/CPHY cache and no reduction is claimed. Pro QEMU external TTF/CFF switching and cold restart passed, but it had no heap samples and does not exercise embedded EPUB faces. No reader publisher-face UI or per-book store is claimed; those remain C3-owned integration points. The current QEMU publisher-face probe found its preloaded SD settings seed was not read; see `docs/investigations/S3_PUBLISHER_FONT_QEMU_SETTINGS_SEED_2026-12-04.md` and the build/evidence summary in `docs/validation/S3_PUBLISHER_FONT_STAGING_BRIDGE_2026-12-04.md`.
