#pragma once

#include <stdint.h>

// Prefer the pinned simulator's native declaration when available; older
// simulator revisions do not define one, so retain the unknown-host fallback.
#ifdef __cplusplus
#if defined(__has_include)
#if __has_include(<esp_system.h>)
#include <esp_system.h>
#define NOOIR_SIMULATOR_HAS_RESET_REASON 1
#endif
#endif
#endif
#ifndef NOOIR_SIMULATOR_HAS_RESET_REASON
static inline int esp_reset_reason() { return 0; }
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
