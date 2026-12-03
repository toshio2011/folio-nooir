# Pro Reader settings UI and touch validation — 2026-12-03

## Result

On firmware from `30fd6f7b34f2aa8b58824ede5247d751c3b668dc`, the scripted top-edge swipe problem is an input-delivery limitation in the QEMU CLI `swipe:` path, not a reproduced firmware gesture defect. Timed GT911 contact frames injected through QEMU's device interface cause the Pro guest to enter and render `EpubReaderMenu`.

The UI settings flow also passed in the Pro firmware guest. With portrait orientation and `touchReaderControls=1`, tapping Reader Options opens Text Settings. Choosing 16 pt changed the EPUB page rendering and reflowed the current reading position. The updated page and 16 pt selection both survived a guest cold restart on the same disposable virtual SD card. The settings file contains `fontSize: 2`, `orientation: 0`, and `touchReaderControls: 1`; firmware logs confirm temporary-file validation and primary promotion.

## Input path findings

- The QEMU X4 Pro GT911 model accepts portrait screenshot-space coordinates on a 480×800 surface.
- Pro board configuration swaps XY and flips Y on the raw GT911 sample. `GfxRenderer::tapToLogical` applies the portrait transform. In this profile the combined transform resolves a screenshot coordinate back to its matching logical coordinate; no orientation correction was required.
- `ReaderUtils::isTouchMenuGesture` requires touch-reader controls, touch-capable input, and a classified menu swipe. The mapped recognizer requires a start in the top 14% of the logical screen, downward vertical movement, and at least 60 px of displacement; the firmware event path also rejects long holds and suppressed contacts.
- QEMU CLI `swipe:240,20,240,180:400` did not produce the menu event. The same path delivered as GT911 contact frames—`touch 240,20`, `touch 240,180`, `touch up`, each separated by 150 ms—opened the menu. A subsequent screenshot taken too early reused a stale captured frame; after allowing the panel frame to settle, the menu screenshot showed the expected list.
- This distinguishes the tested QEMU pointer-swipe delivery and screenshot timing behavior from firmware gesture handling. It does not substitute for a physical Pro touchscreen test.

## UI settings and reflow evidence

Reusable runner: [`scripts/run_s3_pro_qemu_reader_settings.py`](../../scripts/run_s3_pro_qemu_reader_settings.py). It configures disposable `XDG_DATA_HOME`, `XDG_CONFIG_HOME`, and `XDG_CACHE_HOME`, creates a new virtual FAT32 card, exercises the screen through the GT911 device model, and emits JSON evidence and screenshots.

Validated QEMU output is under `.cloud/qemu/runs/pro-reader-settings-20261203T072534Z/reusable-settings-run/` in the current Cloud workspace. The test used `001-archive.epub` and Pro `uc8279-68` firmware guest:

| Check | Evidence |
|---|---|
| Top-edge swipe opens `EpubReaderMenu` | Firmware activity log plus rendered menu frame; GT911 contact frames were used |
| Reader Options opens Text Settings | Firmware activity log and UI frame |
| Font setting changes from 14 pt to 16 pt | Text Settings screenshot SHA-256 changed from `9012695801d1c71e387621751cc941e8e9a88abc67f4235d5806f93085f8d634` to `9e4bd6870caf5cfd58685e18a915cdb9eb3a85f13049e3bf045f521296c15609` |
| EPUB reflow changes the rendered page | Screenshot SHA-256 changed from `f420648987d89a6085853778dd3c6ae33f3fff29e831dd5e140bff3dd18bd65c` to `f3e88195d085d08c19be13f9c847f56fe42386da50877015c657e806be9edcb5` |
| Cold restart restores the reflowed reading position | The post-restart EPUB screenshot SHA-256 equals the post-reflow value above |
| Cold restart restores the font preference | Text Settings screenshot SHA-256 equals the post-change value above; extracted `/.crosspoint/settings.json` reports `fontSize: 2` |
| Settings save validates the temp and promotes the primary | Guest log: `settings_save_phase=temp_validation read=1 parse=1 validation=1`, then `primary_promoted_from_validated_temp`, `save_result=written` |

Firmware BIN SHA-256: `19372ec04c272b4ccfebcb3c8326c454147bb57a48d247e5772ae9586d7cb5ea`. Matching ELF SHA-256: `93ff1ef883431aaef05189528c40637596277f32faea40ae7517a71cf1d60c32`. The source checkout at `ee628d4a81d916453cbe3c8b65c5d2244b8ea0f4` has the same `EpubReaderActivity.cpp` as the firmware build source. The QEMU runner records both source and firmware provenance with its results.

## Memory observations and limits

The initial accepted guest log sampled Pro EPUB behavior once. It was extended in three independent runs on separate disposable FAT32 cards; all three matched page/font hashes through reflow and cold restart. First-page totals were 5,150–5,172 ms, cached page turns 2,112–2,113 ms, and reflow 2,106–2,107 ms. Minimum internal free heap was 166,512–166,532 B; largest block was 139,252 B after stable render and 131,060 B during a page-build transient. Each run recovered to 198,476 B free after Reader activity destruction. The emulator reported a single 2,204-byte PSRAM pixel-cache allocation and no reduction in the 7,602,164-byte largest block. These are repeated firmware-emulator samples for this image/fixture, not physical memory or coexistence results. Independent cold boots do not measure same-process repeated Reader lifecycle leaks; BLE/USB/SDMMC contention and native font glyph-cache growth remain untested. Full samples are in [`docs/validation/S3_MEMORY_ATTRIBUTION_2026-12-03.md`](../validation/S3_MEMORY_ATTRIBUTION_2026-12-03.md).

The exact paired firmware is 6,207,872 B Pro (6,207,338/6,553,600 B app slot; 346,262 B headroom) and 6,197,680 B Classic (6,197,135/6,553,600 B; 356,465 B headroom). Static reports show Pro RAM 99,164/327,680 B, DIRAM 184,426/341,760 B and dedicated IRAM 16,384/16,384 B; Classic is RAM 99,004/327,680 B, DIRAM 183,791/341,760 B and dedicated IRAM 16,384/16,384 B. No partition was enlarged.

The paired current link maps are `.pio/build/nooir167_x4pro_ble_exp/firmware.map` (SHA-256 `0d92ed4da14d90f6af8f82203e13869870005484d7465eb6d182bb881de5fb06`) and `.pio/build/nooir167_x4classic_ble_exp/firmware.map` (SHA-256 `be571370c135ada39f8ab885ec7943c3d3d443f79985a3ca45a0655bb65e3e04`). In the Pro map, `.iram0.vectors` is 1,028 B, `.iram0.text` 100,619 B, `.dram0.data` 28,283 B, `.dram0.bss` 70,880 B, and `.flash.text` 2,797,096 B. Classic is 1,028 B vectors, 100,143 B `.iram0.text`, 28,180 B `.dram0.data`, 70,824 B `.dram0.bss`, and 2,787,632 B `.flash.text`. The 100% IRAM report is the dedicated 16 KiB instruction-only region, not the whole IRAM/DIRAM linker region. Prior per-symbol attribution found the largest occupants to be ESP-IDF flash, heap, sleep, backtrace, GPIO, IPC and clock routines; no functions were moved. The separate CFF profile adds about 64 KiB flash and keeps the same static IRAM/RAM accounting.

The QEMU settings run exposes no PSRAM free/largest-block measurement, so PSRAM use, fragmentation, BLE/USB/SDMMC coexistence, and physical-device allocation remain unmeasured here. The existing CFF map/IRAM analysis and archived 30fd pair remain the durable static attribution source; full generated maps remain workspace outputs unless present in the corresponding BIN/ELF archive bundle.

## Reproduction and continuation

```sh
python3 scripts/run_s3_pro_qemu_reader_settings.py
```

The runner isolates XDG state under `.cloud/qemu`, keeps the SD card and outputs under `.cloud`, and never invokes firmware-write commands. Use the resulting QEMU event log and screenshot hashes rather than a CLI pointer `swipe:` step for this Pro top-edge gesture path. Continue physical touch validation only on authorized hardware; no device was flashed or tested here.

Outstanding typography/hardware work remains: embedded publisher fonts, native UI fallbacks, scalable/native TTF and static OTF/CFF families, missing glyph/malformed-font behavior across both devices, per-book preferences, bounded PSRAM glyph cache, sleep/USB font lifecycle, Classic SDL2 CFF coverage, power/refresh behavior, and BLE/USB/Wi-Fi/Nearby/SDMMC coexistence.
