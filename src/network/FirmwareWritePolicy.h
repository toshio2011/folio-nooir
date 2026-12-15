#pragma once

// Device profiles that are still under validation set this flag to remove all
// firmware-write paths at compile time. Keep read-only image inspection
// available so tests and UI can explain why an image cannot be installed.
#if defined(NOOIR_DISABLE_FIRMWARE_FLASHING) && NOOIR_DISABLE_FIRMWARE_FLASHING
#define NOOIR_FIRMWARE_WRITE_ENABLED 0
#else
#define NOOIR_FIRMWARE_WRITE_ENABLED 1
#endif

namespace firmware_write_policy {
inline constexpr bool kFirmwareWritesEnabled = NOOIR_FIRMWARE_WRITE_ENABLED != 0;
}  // namespace firmware_write_policy
