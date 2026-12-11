#pragma once

// Host-side approximation of the ESP heap capability API used by diagnostic
// logging and allocation guards. This header is found only by native simulator
// profiles through their simulator_compat include path; firmware uses ESP-IDF.
#include <Arduino.h>
#include <esp_err.h>

#include <cstddef>
#include <cstdint>

#ifndef MALLOC_CAP_DEFAULT
#define MALLOC_CAP_DEFAULT 0u
#endif
#ifndef MALLOC_CAP_8BIT
#define MALLOC_CAP_8BIT (1u << 0)
#endif
#ifndef MALLOC_CAP_INTERNAL
#define MALLOC_CAP_INTERNAL (1u << 1)
#endif
#ifndef MALLOC_CAP_DMA
#define MALLOC_CAP_DMA (1u << 2)
#endif

static inline size_t heap_caps_get_free_size(uint32_t /*caps*/) {
  return static_cast<size_t>(ESP.getFreeHeap());
}

static inline size_t heap_caps_get_largest_free_block(uint32_t /*caps*/) {
  return static_cast<size_t>(ESP.getMaxAllocHeap());
}

static inline size_t heap_caps_get_minimum_free_size(uint32_t /*caps*/) {
  return static_cast<size_t>(ESP.getMinFreeHeap());
}

static inline esp_err_t heap_caps_monitor_local_minimum_free_size_start() {
  return ESP_OK;
}

static inline esp_err_t heap_caps_monitor_local_minimum_free_size_stop() {
  return ESP_OK;
}

static inline size_t heap_caps_get_allocated_size(const void* /*address*/) {
  return 0;
}

static inline esp_err_t heap_caps_register_failed_alloc_callback(
    void (*callback)(size_t, uint32_t, const char*)) {
  (void)callback;
  return ESP_OK;
}
