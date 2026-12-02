#pragma once

#include <algorithm>
#include <cstdint>

#include "ReaderSettingsDrawerModel.h"

namespace txt_reader_settings_drawer {
enum class Row : uint8_t {
  FontFamily,
  FontSize,
  LineSpacing,
  ScreenMargin,
  WordSpacing,
  CharacterSpacing,
  TextDarkness,
  DarkMode,
  StatusBarTop,
  StatusBarBottom,
  AutoPageTurn,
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
}  // namespace txt_reader_settings_drawer
