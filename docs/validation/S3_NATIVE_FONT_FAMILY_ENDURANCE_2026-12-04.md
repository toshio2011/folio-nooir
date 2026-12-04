# Pro native-font family endurance — 2026-12-04

## Exact source and validation

- Firmware source: `bf3f8f6d38c9118e0240c57d8668693606cbda15`; runner/source checkout: `8122491cb3fdb3da278659b6a903c2e57cc6fb1d`.
- Target: `nooir167_x4pro_ble_exp`; QEMU 0.9.2, X4 Pro / UC8279-68. No firmware rebuild or device write was performed for this test-only runner update.
- Firmware BIN SHA-256: `0f4b1d170f0bfda6467e0468b9e4cccfe6f567948a590dfd77c7ebb0f08906ec`; ELF SHA-256: `9acd1c3cc3822a889b894c4003ab2a3946a0da11b1d7b9482b7be3e70348fea0`.
- The test exercised the UI to switch OpenDyslexic static OTF/CFF and DejaVuSans TTF. It performed the initial CFF→TTF→CFF path, then two more same-session TTF→CFF cycles. Six selected-family writes passed temporary-file read/parse/validation and durable promotion checks. Seven section-cache invalidations were observed and the section cache rebuilt. TTF and CFF page-body pixels differed.
- After switching back to OpenDyslexic 16 pt, a cold guest restart loaded the selected face and restored the reading position. The pre-close and post-restart page-body hashes matched (`7d601cc6d561e21ea3d997f752ec3efe5e322fd6c012423e2c6485ab3cd2e787`). No crash or missing-glyph diagnostic appeared for this Latin fixture.
- The 64 KiB / 64-slot cache reached 55 occupied slots, recorded 26,429 hits and 382 misses in its teardown reports, and did not evict entries in this family-cycle run. Cache eviction remains covered separately by the accepted saturation run; this result does not claim an eviction occurred here.
- Ten page renders took 1,253–5,172 ms (median 2,652.5 ms). This includes firmware QEMU display/panel timing and is not a physical rendering benchmark. One reader-exit sample reported 198,152 B internal free, 139,252 B largest block, and 168,088 B minimum internal free. PSRAM was not reported by this runner, so no PSRAM-use claim is made.
- Host CTest was freshly configured and built from this checkout with CMake/GNU Make, then passed **752/752** tests. The suite includes injected `S3NativeFontSource` provider lifecycle, malformed/short-read rejection and cleanup, resource fingerprint invalidation, repeated family-switch/cache-bound tests, and oversize-resource rejection. This is deterministic host evidence, not firmware-QEMU or physical-provider evidence.

## Flash and instruction-memory review

The matching Pro and Classic firmware artifacts and linker maps are from the same source checkpoint and pinned SDKs recorded in [`S3_CURRENT_SOURCE_RESUME_2026-12-04.md`](S3_CURRENT_SOURCE_RESUME_2026-12-04.md). The fixed application slot remains 6,553,600 B: Pro uses 6,213,918 B (94.8%, 339,682 B reported headroom); Classic uses 6,210,639 B (94.8%, 342,961 B headroom). Static RAM is 99,196 B Pro / 99,028 B Classic. DIRAM use is 184,458 / 341,760 B Pro and 183,815 / 341,760 B Classic. The dedicated IRAM metric is 16,384 / 16,384 B on each target; map attribution continues to distinguish this dedicated region from shared DIRAM.

ELF section sizing reports `.flash.text` 2,805,884 B, `.flash.rodata` 3,278,104 B, `.iram0.text` 100,619 B in the linker map's combined region accounting, `.dram0.data` 28,283 B and `.dram0.bss` 70,912 B for Pro. Largest static assets include the compiled German hyphenation trie (`de_trie_data`, 206,259 B), generated Files UI HTML (53,721 B), and retained Noto Serif / Arabic glyph tables and bitmaps. The dedicated-IRAM attribution remains ESP-IDF flash, heap, sleep, backtrace, GPIO, IPC and clock code; no safe move or feature-preserving deletion was established. The present result supports continued measurement, not a partition change or removal of offline features.

## Scope and next gates

This validates external SD native TTF/CFF selection, cache behavior, persistence and page-position restoration under Pro firmware QEMU. It does not cover embedded EPUB faces, per-book publisher-font selection, broad script/coverage fallback, physical PSRAM fragmentation, Classic firmware emulation, sleep/USB/SD ownership, or BLE/Wi-Fi/RTC coexistence. C3 remains the owner of EPUB CSS face discovery, shared publisher catalog/preferences and language/hyphenation package formats; S3 will consume its validated provider rather than add a competing parser. Physical-only acceptance stays deferred.

Reproduction runner: [`scripts/run_s3_pro_qemu_native_font_family_switch.py`](../../scripts/run_s3_pro_qemu_native_font_family_switch.py), with `--repeat-cycles 2`. Complete sanitized evidence, logs, screenshots, section/symbol summaries, host test logs and checksums are retained in the private LFS archive as a supplementary validation payload. Existing firmware BIN/ELF and full maps remain in the prior exact-source checkpoint bundle.

Firmware writes remain disabled. No partition layout, shared Cloud environment, stable branch or public release was changed.
