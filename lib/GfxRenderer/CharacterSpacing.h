#pragma once

#include <Utf8.h>

#include <algorithm>
#include <cstdint>

// CrossInk's compact character-spacing model adapted to Nooir's 4.4 bitmap
// metrics. A level is a half-pixel step; accumulation is rounded only as the
// line advances so drawing and measurement use the same bounded geometry.
namespace characterSpacing {
constexpr int8_t MIN_LEVEL = -5;
constexpr int8_t MAX_LEVEL = 5;
constexpr uint8_t LEVEL_COUNT = 11;
constexpr uint8_t NORMAL_INDEX = 5;

constexpr int8_t levelFromIndex(const uint8_t index) {
  return static_cast<int8_t>(static_cast<int>(index < LEVEL_COUNT ? index : NORMAL_INDEX) - NORMAL_INDEX);
}

constexpr int pixelsForGaps(const int gaps, const int8_t level) {
  const int32_t fixed = gaps * std::clamp<int>(level, MIN_LEVEL, MAX_LEVEL) * 8;
  return static_cast<int>((fixed + 8) >> 4);
}

constexpr bool isVariationSelector(const uint32_t cp) {
  return (cp >= 0xFE00 && cp <= 0xFE0F) || (cp >= 0xE0100 && cp <= 0xE01EF);
}

constexpr bool isUnicodeSpace(const uint32_t cp) {
  return cp <= 0x20 || cp == 0x00A0 || cp == 0x1680 || (cp >= 0x2000 && cp <= 0x200A) || cp == 0x2028 ||
         cp == 0x2029 || cp == 0x202F || cp == 0x205F || cp == 0x3000;
}

inline bool isBoundary(const uint32_t left, const uint32_t right) {
  const auto isBase = [](const uint32_t cp) {
    return !isUnicodeSpace(cp) && !utf8IsTextMark(cp) && !isVariationSelector(cp) &&
           !utf8IsNonRenderingFormat(cp);
  };
  return isBase(left) && isBase(right);
}
}  // namespace characterSpacing
