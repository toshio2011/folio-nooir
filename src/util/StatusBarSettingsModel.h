#pragma once

#include <cstdint>

namespace status_bar_settings_model {

// Keep values saved by older or malformed settings documents inside the
// corresponding UI option range before they are used as list indexes.
constexpr uint8_t normalizeOption(const uint8_t storedValue, const uint8_t optionCount,
                                  const uint8_t fallbackValue) {
  return storedValue < optionCount ? storedValue : fallbackValue;
}

}  // namespace status_bar_settings_model
