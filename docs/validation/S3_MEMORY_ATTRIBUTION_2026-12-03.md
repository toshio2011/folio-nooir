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

## Runtime heap and PSRAM limits

The OTF Pro QEMU run records free/largest-block heap snapshots before/after first render, page turn, Reader exit and reopen, plus three rendered pages and timing samples. Those are emulator measurements. Physical PSRAM training, runtime allocation under radio/storage load, cold/warm render distribution, page-turn latency and actual device largest-block behavior remain unverified. No safe single heap/PSRAM result can be inferred from the static linker values.

## Reproduction

Use the matching ELF/map for each candidate and the pinned Xtensa 14.2.0 toolchain. `xtensa-esp32s3-elf-size -A firmware.elf` summarizes sections; `xtensa-esp32s3-elf-nm -S -C --size-sort firmware.elf` attributes symbols; `esp_idf_size`'s `Memory Type Usage Summary` explains the dedicated IRAM/DIRAM split. Keep full maps in the local Cloud build cache; preserve their SHA-256, compact summary and symbol attribution with each durable artifact checkpoint. Compare same-target builds using the same compiler and configuration except the single measured feature flag.
