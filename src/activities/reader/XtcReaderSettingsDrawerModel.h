#pragma once

#include <algorithm>
#include <cstdint>

#include "ReaderSettingsDrawerModel.h"

namespace xtc_reader_settings_drawer {

// XTC and XTCH are rendered page images; keep their compact drawer limited to
// raster controls and shared reader appearance actions.
enum class Row : uint8_t {
  DarkMode,
  PageFit,
  StatusBar,
  AutoPageTurn,
  Orientation,
  ReadingDirection,
  PageNote,
  Annotations,
  Presets,
  MoreSettings,
  Count
};

constexpr int ROW_COUNT = static_cast<int>(Row::Count);
constexpr int VISIBLE_ROWS = reader_settings_drawer::VISIBLE_ROWS;

inline int clampSelection(const int index) { return std::clamp(index, 0, ROW_COUNT - 1); }

inline int firstVisibleRow(const int selectedIndex) {
  return std::clamp(clampSelection(selectedIndex) - VISIBLE_ROWS + 1, 0, ROW_COUNT - VISIBLE_ROWS);
}

inline uint8_t stepEnum(const uint8_t value, const int direction, const uint8_t count) {
  if (count == 0) return 0;
  const int normalized = std::min<int>(value, count - 1);
  if (direction == 0) return static_cast<uint8_t>(normalized);
  return static_cast<uint8_t>((normalized + (direction > 0 ? 1 : count - 1)) % count);
}

}  // namespace xtc_reader_settings_drawer
