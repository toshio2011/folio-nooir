#pragma once

// Host-only replacement for the ESP-IDF monotonic microsecond clock. This
// header is visible only to the SDL2 simulator profiles via simulator_compat/.
#if defined(SIMULATOR)
#include <chrono>
#include <cstdint>

inline int64_t esp_timer_get_time(void) {
  return std::chrono::duration_cast<std::chrono::microseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}
#endif