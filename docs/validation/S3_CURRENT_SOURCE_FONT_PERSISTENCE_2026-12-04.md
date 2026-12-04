# Current-source Pro native font persistence — 2026-12-04

## Source and firmware

- S3 branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`
- Firmware source: `3faf4da184ea234276bcb5a8136676b8e16daa16`
- SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`
- Device/profile: X4 Pro, `nooir167_x4pro_ble_exp`, `x4pro` firmware-QEMU model, UC8279-68 panel
- Toolchain: Python 3.12.14; pioarduino 6.2.0.post1; semantic-version 2.10.0; Espressif32 55.03.37; Arduino-ESP32 3.3.7; ESP-IDF 5.5.2; esptool 5.1.2; Xtensa 14.2.0+20251107
- TLS certificate verification used the system CA bundle `/etc/ssl/certs/ca-certificates.crt`; PlatformIO strict SSL stayed enabled. No device writes occurred.

## Build outputs

| Target | BIN SHA-256 | ELF SHA-256 | App slot use | Static RAM |
|---|---|---|---:|---:|
| Pro | `305f63a8731654f6c605e2c9a933877b321a0373c91fbffd5107f4e5275ca4eb` | `99d7485be1562227df7d17eac6d18b7890be9e578f4f43c94e33c94d09afb691` | 6,207,338 / 6,553,600 B (94.7%) | 99,164 / 327,680 B (30.3%) |
| Classic | `0262f9801087653d1d63d4843c75bef26e94cfcbe158394155c7957dcf02859f` | `5b8fbd106c4773bfbc29d1cbfe329773982e00e50eea0be07be7baff470d9082` | 6,197,135 / 6,553,600 B (94.6%) | 99,004 / 327,680 B (30.2%) |

Both profile builds completed with CFF enabled by the S3-only profile and the existing 6,553,600-byte application slot. Dedicated IRAM reports 16,384 / 16,384 B in both builds; this is the dedicated linker region, not total IRAM/DIRAM attribution. Full linker maps, build logs, app images and manifests are in the private evidence bundle. No partition was enlarged.

## Bootstrap finding

The earlier explicit `platformio @ URL` diagnostic failed because the URL archive identifies its Python distribution as `pioarduino-core`. That experiment did not match the pinned Espressif32 55.03.37 bootstrap: its `penv_setup.py` supplies the v6.1.19 URL as a bare package URL. A fresh isolated Python 3.12.14 diagnostic resolved the complete 47-package dependency set with TLS verification; the pinned active PlatformIO environment then built Pro and Classic successfully. This was a metadata-alias diagnostic, not a missing network permission or certificate failure. The system CA bundle and strict TLS configuration were preserved, and shared Cloud configuration was not changed.

## Pro guest validation

All cases ran against the exact Pro BIN/ELF above on disposable virtual SD cards with XDG data/config/cache redirected under `.cloud`:

- Settings migration passed temporary-file parse and semantic validation, primary promotion, and verified settings content.
- Backup-only recovery restored the valid backup as primary; cold restart preserved the settings SHA-256.
- Truncated/interrupted temporary settings were rejected while a valid primary remained intact; malformed primary settings recovered from a valid backup.
- Reader UI changed 14 pt to 16 pt, reflowed the EPUB page, promoted the preference, and restored both preference and reflowed page across a cold restart.
- The Reader UI selected OpenDyslexic static OTF/CFF, switched to DejaVuSans TTF, then switched back to OpenDyslexic. Distinct body-page pixel hashes confirmed the selected faces rendered. Both settings writes passed temp validation and primary promotion. After a cold restart, `sdFontFamilyName=OpenDyslexic`, `fontSize=2` (16 pt), and the same spine/page (1/1) were restored. The page-body crop SHA-256 matched before/after restart: `7d601cc6d561e21ea3d997f752ec3efe5e322fd6c012423e2c6485ab3cd2e787`. The bottom status/progress footer differed in 17 pixels, so the position comparison uses the unchanged page body and guest progress records.
- Two stale section-cache parameter mismatches logged a deserialization `ERR`; each was safely invalidated (`ok=1`, no stale cache files remained) and rebuilt. The guest also logged the QEMU model's unsupported virtual IMU diagnostic. These known messages did not produce a panic/abort or fail the runner; the stale-cache behavior is expected reflow invalidation, not a failed font render.
- Logs report a bounded native glyph cache of 65,536 bytes / 64 slots. Font-load sizes were 759,720 B for DejaVuSans TTF and 175,808 B for OpenDyslexic OTF/CFF. These are firmware-QEMU heap measurements, not physical PSRAM capacity, fragmentation or performance qualification.

The reusable current-source family-switch runner is [`scripts/run_s3_pro_qemu_native_font_family_switch.py`](../../scripts/run_s3_pro_qemu_native_font_family_switch.py). Other runners are [`run_s3_pro_qemu_settings_persistence.py`](../../scripts/run_s3_pro_qemu_settings_persistence.py), [`run_s3_pro_qemu_settings_faults.py`](../../scripts/run_s3_pro_qemu_settings_faults.py) and [`run_s3_pro_qemu_reader_settings.py`](../../scripts/run_s3_pro_qemu_reader_settings.py). Each generates disposable images and isolated XDG state under `.cloud`.

## Limits and remaining work

This is X4 Pro firmware-QEMU evidence. It does not validate physical touch, panel, storage, PSRAM or power behavior. The font fixtures are external SD fonts; publisher-embedded EPUB fonts, native UI fallback, malformed/missing glyph recovery, per-book preference scope, sleep/USB/SD resource ownership, broader character coverage and long-session multi-family cache behavior remain open. C3 continues to own common application settings and serializers. The 2756113f settings failure remains historical evidence and is not current-source acceptance.

eink-qemu 0.9.2 provides `x3`, `x4`, `x4pro` and `picco` models but no `x4classic` model. Booting Classic firmware on generic `x4pro` verifies only early boot compatibility; Classic display and buttons remain on SDL2/SDK-host/mocked paths until a dedicated emulator exists. Do not alter production behavior to fit an emulator. See the consolidated [physical acceptance checklist](../hardware/S3_CONSOLIDATED_PHYSICAL_ACCEPTANCE.md).
