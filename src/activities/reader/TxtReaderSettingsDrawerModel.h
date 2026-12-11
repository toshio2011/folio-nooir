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

inline reader_settings_drawer::RowList rowsForCategory(const reader_settings_drawer::Category category) {
  static constexpr uint8_t reader[] = {
      static_cast<uint8_t>(Row::FontFamily),  static_cast<uint8_t>(Row::FontSize),
      static_cast<uint8_t>(Row::LineSpacing), static_cast<uint8_t>(Row::ScreenMargin),
      static_cast<uint8_t>(Row::WordSpacing), static_cast<uint8_t>(Row::CharacterSpacing),
      static_cast<uint8_t>(Row::TextDarkness)};
  static constexpr uint8_t display[] = {static_cast<uint8_t>(Row::DarkMode), static_cast<uint8_t>(Row::StatusBarTop),
                                        static_cast<uint8_t>(Row::StatusBarBottom)};
  static constexpr uint8_t controls[] = {static_cast<uint8_t>(Row::AutoPageTurn), static_cast<uint8_t>(Row::PageNote),
                                         static_cast<uint8_t>(Row::Annotations), static_cast<uint8_t>(Row::Presets),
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
      static_cast<uint8_t>(Row::FontFamily),   static_cast<uint8_t>(Row::FontSize),
      static_cast<uint8_t>(Row::LineSpacing),  static_cast<uint8_t>(Row::ScreenMargin),
      static_cast<uint8_t>(Row::WordSpacing),  static_cast<uint8_t>(Row::CharacterSpacing),
      static_cast<uint8_t>(Row::TextDarkness), static_cast<uint8_t>(Row::DarkMode),
      static_cast<uint8_t>(Row::StatusBarTop), static_cast<uint8_t>(Row::StatusBarBottom),
      static_cast<uint8_t>(Row::AutoPageTurn), static_cast<uint8_t>(Row::PageNote),
      static_cast<uint8_t>(Row::Annotations),  static_cast<uint8_t>(Row::Presets),
      static_cast<uint8_t>(Row::MoreSettings)};
  return {rows, static_cast<uint8_t>(std::size(rows))};
}

inline reader_settings_drawer::Category categoryForRow(const int row) {
  using reader_settings_drawer::Category;
  for (const auto category : {Category::Reader, Category::Display, Category::Controls}) {
    if (reader_settings_drawer::localRowFor(txt_reader_settings_drawer::rowsForCategory(category), row) >= 0)
      return category;
  }
  return Category::Reader;
}

inline int clampSelection(const int index) { return std::clamp(index, 0, ROW_COUNT - 1); }

inline int firstVisibleRow(const int selectedIndex) {
  return std::clamp(clampSelection(selectedIndex) - VISIBLE_ROWS + 1, 0, ROW_COUNT - VISIBLE_ROWS);
}
}  // namespace txt_reader_settings_drawer
