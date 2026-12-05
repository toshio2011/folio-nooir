# Five-device capability matrix

Updated: 2026-12-05  
Integration branch: `codex/nooir-1.6.8-unified-integration`

This matrix separates shared application behavior from hardware-specific capability. “Supported” describes a software profile or accepted product policy, not physical-device acceptance. Ongoing source-level comparisons against CrossPoint, CrossInk and FreeInk SDK, with per-device evidence and a regression checklist, are maintained in [UPSTREAM_HARDWARE_COMPATIBILITY.md](UPSTREAM_HARDWARE_COMPATIBILITY.md).

| Device | MCU / model selection | PSRAM | Reader interaction | Publisher-font rendering | Hardware owner |
| --- | --- | --- | --- | --- | --- |
| X3 | ESP32-C3; runtime-selected with Original X4 | No | Button-only | Disabled; retain bitmap rendering | C3 adapter |
| Original X4 | ESP32-C3; runtime-selected with X3 | No | Button-only | Disabled; retain bitmap rendering | C3 adapter |
| X4 Pro | ESP32-S3; separate build profile | Yes | Touch gestures and hardware buttons through the shared touch policy | S3 native adapter; shared chooser menu wiring remains pending | S3 adapter |
| X4 Classic | ESP32-S3; separate build profile | Yes | Button-only | S3 native adapter; shared chooser callback adoption remains pending | S3 adapter |
| BOOX Picco | ESP32-S3; separate build profile | Yes | Touch gestures, tilt and hardware function-switch route through the shared touch policy | Shared chooser/store forward-port is provisional; exact QEMU selection smoke and S-1 settings review remain open | Picco adapter |

## Shared application boundary

The shared application owns Reader actions, settings and stable per-book font-family IDs, release/resource metadata, updater UI, Sync/Nearby flows, and feature visibility. A device exposes publisher-font choices only when both its capability and selection callback are present. The chooser persists the stable family ID before invoking that callback. Picco's `2c11f23` forward-port uses its existing streamed-font session, pending QEMU selection-smoke and settings-schema review; S3 menu wiring remains pending. The current profile table records physical buttons on all five models, touch on X4 Pro and Picco, and tilt/function-switch only on Picco; these flags do not initialize hardware or replace adapter routing.

C3 supplies no publisher-font callback and advertises the capability as disabled. Its Reader keeps bitmap rendering; the S3 native renderer is not part of the C3 hardware adapter. The shared bounded EPUB CSS/catalog/resource interfaces do not themselves render TTF/OTF data.

## Hardware adapter boundary

- C3 preserves runtime X3/Original X4 detection, button navigation, checked SD reads, the SPI fallback path, and Lite redraw/cache policies.
- X4 Pro and X4 Classic share the S3 SDK pin but retain separate build and interaction profiles.
- Picco retains its GPIO6 function-switch, IMU, touch/frontlight/charger lifecycle and HalFile ownership in its own adapter.
- Display/controller initialization, input, power, storage ownership, BLE lifecycle and panel/partition identity remain hardware-owned. The C3, S3 and Picco SDK pins and firmware output/partition identities stay separate.

## Matrix limits and next reconciliation

The compile-time `NooirDeviceProfile` model records MCU family, runtime selection, PSRAM, native-font capability, physical buttons, touchscreen, tilt sensor and function switch. Tests keep X3, Original X4 and Classic button-only, Pro touch-capable, and Picco touch/tilt/function-switch capable. These are profile facts, not physical acceptance. Storage, BLE coexistence, display, power, OTA compatibility and partition/output identity still need explicit per-model review before a unified build consumes them.

This is a source/design matrix. Cloud host, C3, QEMU and SDL2 results are tracked separately in [PROGRESS.md](PROGRESS.md); no physical acceptance is claimed.

## Shared-source build targets

Integration commit `0e33056cd02d93a9aa6bd7482fe2551214eea499` adds separate build profiles without merging the device branches or changing the SDK pins:

| Product output | PlatformIO environment | SDK / partition | Validation at first attempt |
| --- | --- | --- | --- |
| X3 + Original X4 | `gh_release_nooir168_dev_x4` (runtime C3 model selection) | `freeink-sdk@9587206`; `partitions.csv` | Existing exact C3 source passed at `411c166`; exact profile rerun is part of integration workflow `47496156586`. |
| X4 Pro | `unified_x4pro_s3` | `freeink-sdk-s3@4d01f71`; `partitions.csv` | Run `47497643889` passed host and advanced compilation beyond the initial HAL/version issues, then found `NearbyTransfer` missing from S3 `lib_deps`. S3-only dependency has been added for the next exact-source rerun. |
| X4 Classic | `unified_x4classic_s3` | `freeink-sdk-s3@4d01f71`; `partitions.csv` | Same missing S3 `NearbyTransfer` dependency in run `47497643889`; S3-only dependency has been added for the next exact-source rerun. |
| BOOX Picco | `unified_picco_s3` | `freeink-sdk-s3@4d01f71`; stock `partitions_picco.csv` | Same compile seam in run `47497643889`; the next exact-source rerun includes the S3-specific `NearbyTransfer` dependency. |

All S3-family profiles set `NOOIR_DISABLE_FIRMWARE_FLASHING` and use the S3 SDK without C3 core-rebuild configuration. The pinned S3 SDK lacks C3's `SDCardManager::readFileChecked`; its HAL compatibility implementation uses a 256-byte bounded read under the existing storage lock and preserves the C3 missing/I/O distinction. Removing the redundant version-macro unflag restored `CROSSPOINT_VERSION`. The next build increment adds the matching S3 SDK `NearbyTransfer` library only to S3 profiles. Its implementation preserves active Wi-Fi modes, sharing only a connected STA on the same channel and failing closed otherwise. These are build/API compatibility changes; all four builds must pass on one source SHA before the matrix calls this a unified firmware candidate.

## Evidence basis

- `src/util/NooirDeviceProfile.h` at integration source `411c16681164cac1b65a1e2fb045aafb655c65fd` records the five models, MCU family, runtime selection, memory/rendering capabilities and app-facing input traits; `test/device_profile/NooirDeviceProfileTest.cpp` covers the five-model table.
- [Three-way source and SDK audit](THREE_WAY_SOURCE_SDK_AUDIT.md) records the separate C3 and S3/Picco SDK pins, startup/storage boundaries, Picco GPIO6 and IMU lifecycle, and separate partition contracts.
- Reader interaction and capability policy reflects the accepted shared touch-control milestone and the product constraint to preserve button-only navigation on X3, Original X4 and X4 Classic.


Upstream compatibility is a separate acceptance gate from profile compilation. Preserve the distinct C3 and S3/Picco SDK pins; review recent upstream display, power and recovery fixes against each exact panel/board path before adopting bounded patches. The current FreeInk upstream grayscale-window safety delta and its device-specific applicability are recorded in [UPSTREAM_HARDWARE_COMPATIBILITY.md](UPSTREAM_HARDWARE_COMPATIBILITY.md).
