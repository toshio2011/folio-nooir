# S3 owned streamed-font source adapter — 2026-12-04

## Checkpoint and scope

- Source branch: `codex/nooir-crosspoint-hardware-foundation-feasibility-20261127`.
- Source commit: `1fbdf4dbfe81a16262f2b1fe439c680da43b1063`.
- Prior accepted native UI/family checkpoint: `91aa1dab7c387cf0b006d1b9fe3d9f7d15a8eea8`.
- The S3 native renderer now accepts an owned, read-only, random-access `S3NativeFontSource` in addition to its existing SD path. The family retains the source until its FreeType faces are deinitialized; the SD path implements the same contract with a `HalFile` adapter. Font data remains streamed. Inspection keeps the 24 MiB file limit, and font identity combines the source identity, size and bounded start/end samples for Reader section-cache invalidation.
- This prepares an S3 rendering/resource seam for publisher fonts but does not implement EPUB CSS `@font-face`, extraction, catalog or per-book selection. Those are still C3-owned and remain pending a stable shared resource/preferences contract. The C3 continuation inspected read-only is `3e23c6555094ef0e1a04a03f997e06576064a265`; no competing parser, catalogue or settings model was introduced.

## Reproducible build inputs

- Python 3.12.14; pioarduino 6.2.0.post1; semantic-version 2.10.0.
- Espressif32 55.03.37; Arduino-ESP32 3.3.7; ESP-IDF 5.5.2; esptool 5.1.2; Xtensa 14.2.0+20251107.
- SDK submodules: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`; `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- TLS verification remained enabled with `/etc/ssl/certs/ca-certificates.crt`; the enforced network policy and shared environment configuration were not changed.
- Plain `pio run --environment nooir167_x4pro_ble_exp --jobs 2` and `pio run --environment nooir167_x4classic_ble_exp --jobs 2` completed successfully from clean build directories. No upload/program/erase target was invoked. The build continues to set `NOOIR_DISABLE_FIRMWARE_FLASHING=1` and `NOOIR_EXPERIMENTAL_DEVICE_BUILD=1`.

## Firmware outputs and memory

| Profile | BIN SHA-256 | ELF SHA-256 | MAP SHA-256 | App slot | Static RAM |
|---|---|---|---|---:|---:|
| Pro `nooir167_x4pro_ble_exp` | `95fef52d329cfbc026879977c38554c6a8fbb8b6aa87a19e949768717b452a67` | `9770638a1c13e8be01e0cc12bd9b7b2a0935b67c966b8e2a2afc8b9f48a64477` | `7f8af5e448cb07f76b6095933a8cf8c01dfe7ef5b4686a2b03b7b29396ddf04e` | 6,209,506 / 6,553,600 B; 344,094 B free | 99,164 / 327,680 B |
| Classic `nooir167_x4classic_ble_exp` | `33fbf5c14a3b5d76cd026a55d0f5e00463f6d3bead5b70a4c41a1eaa88a61f10` | `aa8b4379bbc0404bb55ace734c8c4c5b17da87227abbddf729a1850265e00459` | `6f94f2901fb0539a788c5aa72172c5fce7054231ff15cf6cc8a3fc42667f5132` | 6,199,351 / 6,553,600 B; 354,249 B free | 99,004 / 327,680 B |

Pro DIRAM was 184,426 / 341,760 B; Classic DIRAM was 183,791 / 341,760 B. Dedicated IRAM remains 16,384 / 16,384 B in both profiles (15,356 B `.text` and 1,028 B vectors). The new path adds approximately 432 B Pro and 452 B Classic to app usage relative to the prior native UI checkpoint. Partitions and features were preserved.

## Pro firmware-QEMU validation

The final Pro BIN/ELF pair above passed `scripts/run_s3_pro_qemu_native_font_family_switch.py` under eink-qemu 0.9.2 using disposable XDG data/config/cache directories and a disposable writable FAT32 SD image. The guest selected OpenDyslexic static CFF at 16 pt through Reader UI, switched to DejaVuSans TTF and back to CFF, then cold-restarted using the same SD image.

- TTF and CFF page pixels differed; the selected CFF family and 16 pt setting persisted.
- Settings temporary-file verification and atomic promotion passed; three stale section-cache entries were invalidated/rebuilt.
- Reading position restored after the cold restart. Page-body SHA-256 before exit and after restart matched: `7d601cc6d561e21ea3d997f752ec3efe5e322fd6c012423e2c6485ab3cd2e787`.
- The guest reported no Guru Meditation or abort. Expected unsupported-device diagnostics do not represent guest crashes.
- This exercises the SD-backed implementation of `S3NativeFontSource`. The new caller-injected resource-source overload was compiled into both profiles but is not yet exercised by an EPUB font provider.

Evidence is firmware-QEMU only. It does not prove physical panel, touch, SD durability, PSRAM, power, USB or radio behavior. This run did not validate publisher-embedded fonts, generic Unicode fallback, a long session, physical storage ownership or per-book preferences. The prior 733/733 CTest result belongs to the `91aa1dab` UI-font checkpoint, not this source adapter commit.

## Archive and recovery

The exact BIN/ELF pairs, linker maps, build logs, QEMU logs/screenshots, source files and manifest are stored in the private LFS bundle recorded in [`S3_ARTIFACT_ARCHIVE.md`](../S3_ARTIFACT_ARCHIVE.md). The bundle uses the required staged-LFS-pointer verification and an independent fresh-checkout retrieval check.

No physical firmware write, stable merge, public release, partition change or firmware-write safeguard change occurred.
