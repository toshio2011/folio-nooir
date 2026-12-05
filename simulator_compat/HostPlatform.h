#pragma once

#include <stdint.h>

// The touch simulator profiles include real frontlight-capable boards. Enable
// the shared frontlight adapter there so the reader shortcut and its panel can
// be exercised; button-only/native C3 profiles keep the feature compiled out.
#if defined(SIMULATOR_DEVICE_X4_PRO) || defined(SIMULATOR_DEVICE_PICCO)
#ifndef NOOIR_SIM_FRONTLIGHT
#define NOOIR_SIM_FRONTLIGHT 1
#endif
// The simulator HAL exposes the BoardConfig frontlight capability but its
// HalFrontlight.h does not derive this application gate. Keep the test UI
// capability aligned with the two simulator profiles that implement it.
#ifndef NOOIR_FRONTLIGHT_UI_ENABLED
#define NOOIR_FRONTLIGHT_UI_ENABLED 1
#endif
#endif

// The simulator's ESP system header uses <cstdint> and is not on every
// PlatformIO library include path. Use it only for C++ translation units that
// can actually resolve it; the native JPEG decoder compiles this preinclude as
// C, and unrelated libraries may not have the simulator header path at all.
#ifdef __cplusplus
#if __has_include(<esp_system.h>)
#include <esp_system.h>
#endif
#endif

// The pinned host heap header omits the ESP-IDF DMA flag while shared
// diagnostics still pass it to the simulator's capability-agnostic heap API.
#ifndef MALLOC_CAP_DMA
#define MALLOC_CAP_DMA (1u << 3)
#endif

// The host has no ESP hardware RNG. Use a deterministic seed for simulator-only
// ordering and layout diagnostics; production builds use the ESP implementation.
static inline uint32_t esp_random() { return 0; }

// Native simulator stand-ins for ESP32 Arduino CPU-frequency helpers. The
// physical power-management HAL remains excluded from simulator builds.
static inline int getCpuFrequencyMhz() { return 240; }
#ifdef __cplusplus
inline bool setCpuFrequencyMhz(int) { return true; }
#else
static inline int setCpuFrequencyMhz(int) { return 1; }
#endif
