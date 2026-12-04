# Picco reusable streamed-font source adapter — 2026-12-04

## Source and build

- Picco base source: `fb974d46`; streamed-font adapter forward-port: `678d6438` (`feat(picco): port streamed native font source adapter`); exact build checkout `8db9dade137cd62268a500cd869f64f50b606d77`.
- Profile: `nooir167_picco_exp`; SDK gitlinks: `freeink-sdk` `958720659ea289ae325e83db20049d0ea844800d`, `freeink-sdk-s3` `4d01f71ec5f322987cad4a309684ae2f6f6dc047`.
- Toolchain: Python 3.12.14, pioarduino Core 6.2.0.post1, semantic-version 2.10.0, Espressif32 55.03.37, Arduino-ESP32 3.3.7 / ESP-IDF 5.5.2, esptool 5.1.2, Xtensa 14.2.0+20251107.
- The firmware compiled successfully as an app-only experimental image. BIN SHA-256 `5c3d30c2a4fbeee02fddb8d2e493918c43b6347bde78770c93d10900b5110321` (5,711,920 B); matching ELF SHA-256 `b8b9e085eadb23eecb90fd589098cf05c4248ee49fea72cbdd5d9ed22b553898` (98,818,296 B); linker-map SHA-256 `0a186cf7b22336adc1c2cae27e963b9d98856f4a1a187159aad61bcb2bd47376` (34,367,608 B).
- Application use: 5,711,382 / 15,138,816 B (37.7%; 9,427,434 B reported remaining). Static RAM 95,440 / 327,680 B (29.1%); DIRAM 162,698 / 341,760 B (47.61%); dedicated IRAM 16,384 / 16,384 B (100%), with 1,028 B vectors and 15,356 B `.text`. Partition layout is unchanged.
- The pinned PlatformIO bootstrap was validated with TLS enabled against `/etc/ssl/certs/ca-certificates.crt`. The platform’s local `penv_setup.py` needed a temporary environment-only adjustment to make its `uv` dependency fetch use the system CA and bypass the problematic cached TLS path. The temporary tool-file change was restored after the build; no repository or shared Cloud configuration was changed. No certificate verification was disabled.
- Firmware-write safeguards were enabled. No upload, erase, recovery or physical device write was performed.

## Integration boundary

Picco now compiles the shared S3 `S3NativeFontSource` owned, bounded, random-access interface and `S3NativeFontFamily` streamed rendering implementation. It adds no Picco-specific EPUB parser or typography preferences. C3 remains responsible for CSS `@font-face` discovery, the shared publisher-font catalog and per-book preferences. The adapter can consume a validated resource provider when C3 publishes it. Existing SD font loading and Nooir fallback remain intact.

This is firmware compilation evidence only. It does not validate native font rendering in Picco QEMU/SDL2, publisher-embedded fonts, cache behavior at runtime, physical PSRAM, or sleep/USB/SD lifecycle. Existing Picco simulator and QEMU results are from separately identified firmware pairs and are not attributed to this BIN. The BIN/ELF/map and sanitized build summary are preserved in the private archive.
