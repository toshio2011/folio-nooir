#pragma once

#include <stdint.h>

// Native simulator has no ESP reset reason; 0 denotes an unknown host reason.
static inline int esp_reset_reason() { return 0; }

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
