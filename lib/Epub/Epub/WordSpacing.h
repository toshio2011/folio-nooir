#pragma once

#include <algorithm>
#include <cstdint>

// Reader word-spacing values are stored as a slider index: 0..3 tighten,
// 4 is natural spacing, and 5..8 add space. The default therefore remains
// compact and neutral while the persisted format stays a single byte.
namespace WordSpacing {
constexpr uint8_t MAX_VALUE = 8;
constexpr uint8_t NORMAL = 4;
constexpr int MIN_LEVEL = -4;
constexpr int MAX_LEVEL = 4;

inline int level(const uint8_t value) {
  return std::clamp<int>(value, 0, MAX_VALUE) + MIN_LEVEL;
}

inline int extra(const int naturalGap, const uint8_t value) {
  if (naturalGap <= 0) return 0;
  const int adjustment = level(value);
  if (adjustment > 0) return adjustment * 10;
  if (adjustment < 0) return -std::min(naturalGap - 1, (naturalGap * -adjustment + 2) / 5);
  return 0;
}
}  // namespace WordSpacing
