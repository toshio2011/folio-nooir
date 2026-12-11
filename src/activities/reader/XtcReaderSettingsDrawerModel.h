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

inline reader_settings_drawer::RowList rowsForCategory(const reader_settings_drawer::Category category) {
  static constexpr uint8_t reader[] = {static_cast<uint8_t>(Row::PageFit)};
  static constexpr uint8_t display[] = {static_cast<uint8_t>(Row::DarkMode), static_cast<uint8_t>(Row::StatusBar)};
  static constexpr uint8_t controls[] = {
      static_cast<uint8_t>(Row::AutoPageTurn),     static_cast<uint8_t>(Row::Orientation),
      static_cast<uint8_t>(Row::ReadingDirection), static_cast<uint8_t>(Row::PageNote),
      static_cast<uint8_t>(Row::Annotations),      static_cast<uint8_t>(Row::Presets),
      static_cast<uint8_t>(Row::MoreSettings)};
  switch (category) {
    case reader_settings_drawer::Category::Reader:
      return {reader, static_cast<uint8_t>(std::size(reader))};
    case reader_settings_drawer::Category::Display:
      return {display, static_cast<uint8_t>(std::size(display))};
    case reader_settings_drawer::Category::Controls:
      return {controls, static_cast<uint8_t>(std::size(controls))};
  }
  return {};
}

inline reader_settings_drawer::RowList allRows() {
  static constexpr uint8_t rows[] = {
      static_cast<uint8_t>(Row::DarkMode),    static_cast<uint8_t>(Row::PageFit),
      static_cast<uint8_t>(Row::StatusBar),   static_cast<uint8_t>(Row::AutoPageTurn),
      static_cast<uint8_t>(Row::Orientation), static_cast<uint8_t>(Row::ReadingDirection),
      static_cast<uint8_t>(Row::PageNote),    static_cast<uint8_t>(Row::Annotations),
      static_cast<uint8_t>(Row::Presets),     static_cast<uint8_t>(Row::MoreSettings)};
  return {rows, static_cast<uint8_t>(std::size(rows))};
}

inline reader_settings_drawer::Category categoryForRow(const int row) {
  using reader_settings_drawer::Category;
  for (const auto category : {Category::Reader, Category::Display, Category::Controls}) {
    if (reader_settings_drawer::localRowFor(xtc_reader_settings_drawer::rowsForCategory(category), row) >= 0)
      return category;
  }
  return Category::Reader;
}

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
