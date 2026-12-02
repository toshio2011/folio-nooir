#pragma once

#include <cstdint>

namespace status_bar_edge_override {
constexpr bool resolveVisibility(const uint8_t overrideValue, const bool sharedValue) {
  return overrideValue > 2 ? sharedValue : (overrideValue == 2 ? sharedValue : overrideValue == 1);
}

constexpr uint8_t resolveMode(const uint8_t overrideValue, const uint8_t sharedValue, const uint8_t hiddenValue,
                              const uint8_t fallbackVisibleValue) {
  if (overrideValue > 2 || overrideValue == 2) return sharedValue;
  if (overrideValue == 0) return hiddenValue;
  return sharedValue == hiddenValue ? fallbackVisibleValue : sharedValue;
}
}  // namespace status_bar_edge_override
