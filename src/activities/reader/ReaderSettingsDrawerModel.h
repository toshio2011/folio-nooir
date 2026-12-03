#pragma once

#include <algorithm>
#include <cstdint>

namespace reader_settings_drawer {

enum class Row : uint8_t {
  FontFamily,
  FontSize,
  LineSpacing,
  ScreenMargin,
  WordSpacing,
  CharacterSpacing,
  TextDarkness,
  Hyphenation,
  DarkMode,
  StatusBarTop,
  StatusBarBottom,
  Presets,
  MoreSettings,
  Count
};

constexpr int ROW_COUNT = static_cast<int>(Row::Count);
constexpr int VISIBLE_ROWS = 4;

inline int clampSelection(const int index) { return std::clamp(index, 0, ROW_COUNT - 1); }

inline int firstVisibleRow(const int selectedIndex) {
  return std::clamp(clampSelection(selectedIndex) - VISIBLE_ROWS + 1, 0, ROW_COUNT - VISIBLE_ROWS);
}

inline uint8_t stepEnum(const uint8_t value, const int direction, const uint8_t count) {
  if (count == 0 || direction == 0) return 0;
  const int normalized = std::min<int>(value, count - 1);
  return static_cast<uint8_t>((normalized + (direction > 0 ? 1 : count - 1)) % count);
}

inline uint8_t stepRange(const uint8_t value, const int direction, const uint8_t minimum, const uint8_t maximum,
                         const uint8_t step) {
  if (direction == 0 || step == 0 || minimum > maximum) return std::clamp(value, minimum, maximum);
  const int clamped = std::clamp<int>(value, minimum, maximum);
  const int next = clamped + (direction > 0 ? step : -static_cast<int>(step));
  return static_cast<uint8_t>(std::clamp(next, static_cast<int>(minimum), static_cast<int>(maximum)));
}

inline int scaledLineHeight(const int baseLineHeight, const uint8_t percent) {
  return std::max(1, baseLineHeight * static_cast<int>(percent) / 100);
}

constexpr uint32_t SETTINGS_RELAYOUT_DEBOUNCE_MS = 180;
constexpr uint32_t SETTINGS_SAVE_DEBOUNCE_MS = 300;

// Fixed-size quiet-period timer for coalescing repeated reader-setting work.
// Millisecond comparisons remain valid across uint32_t wraparound.
class DebouncedAction final {
 public:
  constexpr explicit DebouncedAction(const uint32_t delayMs) : delayMs_(delayMs) {}

  void schedule(const uint32_t nowMs) {
    deadlineMs_ = nowMs + delayMs_;
    pending_ = true;
  }

  bool takeIfDue(const uint32_t nowMs) {
    if (!pending_ || static_cast<uint32_t>(nowMs - deadlineMs_) > 0x7FFFFFFFUL) return false;
    pending_ = false;
    return true;
  }

  bool takePending() {
    const bool wasPending = pending_;
    pending_ = false;
    return wasPending;
  }

 private:
  uint32_t delayMs_ = 0;
  uint32_t deadlineMs_ = 0;
  bool pending_ = false;
};

}  // namespace reader_settings_drawer
