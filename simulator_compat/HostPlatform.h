#pragma once

#include <esp_system.h>
#include <stdint.h>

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
