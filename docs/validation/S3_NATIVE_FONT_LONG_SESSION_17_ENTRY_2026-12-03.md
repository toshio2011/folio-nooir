# Pro native CFF 17-entry firmware-QEMU session — 2026-12-03

## Provenance

- S3 source/documentation checkout: `f6526398ded1a61504f444e6be38075dd563e331` on `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Firmware source: exact CFF candidate from `2756113f2ebd9e8c05cf33e817655f1883fa338f`.
- Pro BIN SHA-256: `7ddc45a963e09f5c663fe0f262fb418ada0ddfeee927abee9cd4d670b9bffa08`.
- Pro ELF SHA-256: `7a0dcbd97c3c8a61d04f70c10218b5b65917aad348c0a3e715d2179d7a2b7445`.
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Emulator: eink-qemu 0.9.2, `x4pro` / UC8279-68. The runner verified the preserved BIN before start and used a disposable virtual SD image; no firmware was written to a device.

## Result

`scripts/run_s3_pro_qemu_native_font_long_session.py --cycles 8` passed in one long-lived guest. It completed 17 Reader entries/destructions across two persisted EPUBs, 18 page turns, an on-screen 16→18 pt change with page reflow, repeated book switching, Reader exit/reopen, and crash/abort checks.

The 64-slot, 65,536-byte CFF glyph cache was recreated and released at Reader lifecycle boundaries. Across 18 teardown reports it contained 22–53 slots, with no evictions. This run therefore confirms bounded cache allocation and cleanup across repeated sessions but does **not** exercise saturation, LRU eviction, or recovery after eviction. A separate Pro firmware-QEMU run later filled all 64 slots and recorded 2,326 evictions while rendering a supported Latin-1 fixture; see [`S3_PRO_QEMU_NATIVE_FONT_CACHE_STRESS_2026-12-03.md`](S3_PRO_QEMU_NATIVE_FONT_CACHE_STRESS_2026-12-03.md). The host LRU primitive test alone does not establish firmware rendering behavior after eviction.

| Measurement | Result |
| --- | ---: |
| Reader entries / activity teardowns | 17 / 17 |
| Persisted distinct books | 2 EPUBs |
| Page turns | 18 |
| Page render totals | 36 samples; 1,247–5,185 ms; median 2,164 ms |
| Internal free heap after Reader teardown | 197,752–198,320 B |
| Largest internal free block after Reader teardown | 147,444 B for every sample |
| Session minimum internal free heap | 168,492 B |
| PSRAM free across snapshots | 7,253,804–7,670,028 B |
| Largest PSRAM block across snapshots | 7,242,360–7,434,304 B |
| Minimum PSRAM free | 7,189,724 B |
| CFF cache resident slots | 22–53 of 64; zero evictions |

Internal heap returned to a stable teardown plateau after the initial Reader cleanup, and the largest internal block remained constant at teardown. The emulator's PSRAM free-block counts and largest-block samples varied while books and page buffers were active, then recovered after Reader exit. No progressive loss was observed in this workload. This is evidence against a leak in this specific fixture/session; it is not a fragmentation or allocator guarantee for real hardware.

## Classic QEMU feasibility probe

The available eink-qemu 0.9.2 machines are `x3`, `x4`, `x4pro`, and `picco`; there is no X4 Classic machine. A preserved Classic CFF firmware image was booted under the generic `x4pro` model as a compatibility probe. Firmware logs identified `X4 Classic` and entered Boot and RecentBooks, but the captured 480×800 frame contained one grayscale value, the emulator reported zero panel refreshes, and it exposes no Classic button model. Thus this proves only MCU/application boot compatibility under the generic S3 model. It does not validate Classic UI, Reader input, CFF rendering, panel behavior, or hardware.

No production gesture, board configuration, or emulator behavior was changed to make the probe pass. Classic SDL2 CFF rendering remains host-simulator evidence only. Firmware-QEMU Classic coverage requires a real Classic machine model or another validated Classic display/input emulation path.

## TTF family selection and persistence diagnostic

A separate run against the same preserved `2756113f` CFF image staged both OpenDyslexic OTF/CFF and DejaVuSans TTF. The Pro Text Settings family UI selected DejaVuSans while Reader was active; firmware logged the native TTF load and rendered another EPUB page. This confirms one Pro firmware-QEMU family switch/render, but the scripted continuation did not finish and is not counted as a full family-switch suite.

When Text Settings exited, that older image failed semantic validation of its temporary settings file and retained the original OpenDyslexic primary. The quarantined temp had the selected DejaVuSans preference but lacked the required `fadingFix` semantic identity. The image predates the integrated shared settings correction, so this remains an unresolved candidate/fixture result rather than evidence of a current-source regression. A fresh build from `f6526398` was blocked by the pinned Espressif32 Python dependency bootstrap; see [`S3_PRO_NATIVE_FONT_FAMILY_SWITCH_2026-12-03.md`](../investigations/S3_PRO_NATIVE_FONT_FAMILY_SWITCH_2026-12-03.md).

## Remaining typography and performance work

This two-book workload uses OpenDyslexic OTF/CFF and built-in UI fallback. It does not validate publisher-embedded EPUB fonts, native-font UI fallback chains, family switching, broad glyph ranges, large books, malformed/missing glyph fallback, Dark Mode/Text Darkness interactions, sleep, USB/SD transitions, or saturation/eviction in the firmware guest. Those remain open. The rendering times include emulated display refresh and are not a physical performance benchmark.


The cache-saturation report and its distinct archive payload are indexed in [`S3_ARTIFACT_ARCHIVE.md`](../S3_ARTIFACT_ARCHIVE.md). Neither bundle duplicates the preserved firmware BIN/ELF pairs.
