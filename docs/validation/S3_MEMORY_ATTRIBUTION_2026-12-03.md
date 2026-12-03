# S3 flash and IRAM attribution — 2026-12-03

This is a static-linker analysis of the successful `2756113f` exact checkpoint and its S3-only CFF candidates. It does not measure runtime heap headroom or physical PSRAM behavior.

## CFF flash and static memory cost

| Device | Exact checkpoint flash | CFF flash | CFF delta | Exact/CFF static RAM | Exact/CFF DIRAM | Exact/CFF dedicated IRAM |
|---|---:|---:|---:|---:|---:|---:|
| X4 Pro | 6,142,954 / 6,553,600 (93.7%) | 6,207,474 / 6,553,600 (94.7%) | +64,520 B (+0.98 percentage points) | 99,164 B / 327,680 (30.3%) | 184,426 / 341,760 (53.96%) | 16,384 / 16,384 (100%) |
| X4 Classic | 6,133,763 / 6,553,600 (93.6%) | 6,198,115 / 6,553,600 (94.6%) | +64,352 B (+0.98 percentage points) | 99,004 B / 327,680 (30.2%) | 183,791 / 341,760 (53.78%) | 16,384 / 16,384 (100%) |

The static RAM, DIRAM and dedicated IRAM values are unchanged by the CFF profile define in these pairs. The CFF flag consumes about 64 KiB of application flash on each target; Classic retains 355,485 bytes of app-slot headroom. Existing partition layouts are unchanged. This leaves limited flash headroom for future additions and supports optimizing/attributing before integrating more common features.

## What the 100% IRAM report means

The Classic CFF linker map reports `iram0_0_seg` at `0x40374000`, length `0x57700` (358,144 bytes). `esp_idf_size` divides that internal memory into a 16,384-byte instruction-only **IRAM** region and a 341,760-byte **DIRAM** region. The map's `.iram0.vectors` is 1,028 bytes; its `.iram0.text` is 100,143 bytes. The memory summary attributes 15,356 bytes of `.text` plus 1,028 bytes of vectors to dedicated IRAM, while 84,787 bytes of `.text` and the static data/BSS are charged to DIRAM. Thus the 16 KiB IRAM metric is fully occupied, but it is not evidence that all 358,144 bytes of the combined IRAM/DIRAM linker region are used.

The largest dedicated-IRAM symbols in the Classic map are platform/system routines, not reader/font code: `bootloader_flash_execute_command_common` (614 B), `esp_sleep_isolate_digital_gpio` (424 B), `heap_caps_aligned_alloc_base` (324 B), `heap_caps_realloc_base` (299 B), `esp_backtrace_print_from_frame` (262 B), `ipc_task` (219 B), CPU clock/sleep routines, GPIO ISR handling, and SPI-flash cache/interrupt control. This identifies the current main occupants but does not establish which routines can safely move; flash/cache-off, ISR, sleep and allocator call constraints must be preserved. No code was moved as part of this analysis.

## Runtime heap and PSRAM observations (Pro QEMU)

Run `native-font-otf-cff-run01` exercised a static OpenDyslexic OTF in an EPUB on the X4 Pro QEMU machine with the CFF profile. The native font cache uses a bounded 65,536-byte PSRAM arena with 64 slots. The first Reader session ended with 52 occupied slots, 2,924 hits, 52 misses/inserts and zero evictions; the second reached 3,411 hits with the same 52 inserts and zero evictions. The cache was released on Reader exit and recreated on reopen. This verifies bounded cache behavior for this fixture/run, not cache saturation or worst-case glyph diversity.

Firmware heap telemetry reported internal free heap 190,808 bytes at the first Reader snapshot (`total=277,580`, `minFree=176,844`, largest block 139,252). After rendering, a later snapshot reported free 169,228, minimum free 169,164 and largest block 126,964. After Reader teardown, the run reported 198,312 free and largest block 147,444. These values are from the QEMU machine. The separate 2,204-byte EPUB pixel-cache allocation reduced reported PSRAM free from 7,302,900 to 7,300,656 bytes; this is not the font arena measurement.

The run recorded cold layout samples of 5,413 and 3,643 ms, page-render totals of 5,172, 2,565 and 2,789 ms (median 2,789 ms), and median BW-render work of 180 ms. These totals include emulator scheduling and virtual display work; they are not comparable to device latency. Screenshots preserve first page, next page and Reader reopen states in the run evidence bundle.

Physical PSRAM training, font-arena allocation margin, runtime allocation under BLE/USB/Wi-Fi/SDMMC load, broad cold/warm render distributions, device page-turn latency and actual device largest-block behavior remain unverified. Do not infer physical behavior or a safe universal heap margin from this single emulator run or the static linker values.

## Reproduction

Use the matching ELF/map for each candidate and the pinned Xtensa 14.2.0 toolchain. `xtensa-esp32s3-elf-size -A firmware.elf` summarizes sections; `xtensa-esp32s3-elf-nm -S -C --size-sort firmware.elf` attributes symbols; `esp_idf_size`'s `Memory Type Usage Summary` explains the dedicated IRAM/DIRAM split. Keep full maps in the local Cloud build cache; preserve their SHA-256, compact summary and symbol attribution with each durable artifact checkpoint. Compare same-target builds using the same compiler and configuration except the single measured feature flag.
