#p

// A shorter sheet exposes framebuffer pixels previously covered by the drawer.
// Those pixels belong to the reading page and must be restored by a full page
// render (including grayscale-mask cleanup) before drawing the smaller sheet.
inline bool requiresUnderlyingPageRestore(const Geometry& previous, const Geometry& next) {
  return next.top > previous.top && previous.top + previous.panelHeight > next.top;
}ragma once

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <iterator>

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
constexpr int CATEGORY_COUNT = 3;

enum class Category : uint8_t { Reader, Display, Controls };

struct RowList {
  const uint8_t* rows = nullptr;
  uint8_t count = 0;
};

inline int globalRowAt(const RowList list, const int localIndex) {
  if (list.rows == nullptr || localIndex < 0 || localIndex >= list.count) return -1;
  return list.rows[localIndex];
}

inline int localRowFor(const RowList list, const int globalIndex) {
  if (list.rows == nullptr) return -1;
  for (int i = 0; i < list.count; ++i) {
    if (list.rows[i] == globalIndex) return i;
  }
  return -1;
}

inline int firstVisibleRow(const int selectedIndex, const int rowCount, const int visibleRows) {
  if (rowCount <= 0) return 0;
  const int visible = std::clamp(visibleRows, 1, rowCount);
  return std::clamp(selectedIndex - visible + 1, 0, rowCount - visible);
}

inline RowList rowsForCategory(const Category category) {
  static constexpr uint8_t reader[] = {
      static_cast<uint8_t>(Row::FontFamily),       static_cast<uint8_t>(Row::FontSize),
      static_cast<uint8_t>(Row::LineSpacing),      static_cast<uint8_t>(Row::WordSpacing),
      static_cast<uint8_t>(Row::CharacterSpacing), static_cast<uint8_t>(Row::TextDarkness),
      static_cast<uint8_t>(Row::Hyphenation)};
  static constexpr uint8_t display[] = {static_cast<uint8_t>(Row::ScreenMargin), static_cast<uint8_t>(Row::DarkMode),
                                        static_cast<uint8_t>(Row::StatusBarTop),
                                        static_cast<uint8_t>(Row::StatusBarBottom)};
  static constexpr uint8_t controls[] = {static_cast<uint8_t>(Row::Presets), static_cast<uint8_t>(Row::MoreSettings)};
  switch (category) {
    case Category::Reader:
      return {reader, static_cast<uint8_t>(std::size(reader))};
    case Category::Display:
      return {display, static_cast<uint8_t>(std::size(display))};
    case Category::Controls:
      return {controls, static_cast<uint8_t>(std::size(controls))};
  }
  return {};
}

inline RowList allRows() {
  static constexpr uint8_t rows[] = {
      static_cast<uint8_t>(Row::FontFamily),      static_cast<uint8_t>(Row::FontSize),
      static_cast<uint8_t>(Row::LineSpacing),     static_cast<uint8_t>(Row::ScreenMargin),
      static_cast<uint8_t>(Row::WordSpacing),     static_cast<uint8_t>(Row::CharacterSpacing),
      static_cast<uint8_t>(Row::TextDarkness),    static_cast<uint8_t>(Row::Hyphenation),
      static_cast<uint8_t>(Row::DarkMode),        static_cast<uint8_t>(Row::StatusBarTop),
      static_cast<uint8_t>(Row::StatusBarBottom), static_cast<uint8_t>(Row::Presets),
      static_cast<uint8_t>(Row::MoreSettings)};
  return {rows, static_cast<uint8_t>(std::size(rows))};
}

inline Category categoryForRow(const int row) {
  for (const auto category : {Category::Reader, Category::Display, Category::Controls}) {
    if (localRowFor(rowsForCategory(category), row) >= 0) return category;
  }
  return Category::Reader;
}

struct Geometry {
  int top = 0;
  int panelHeight = 0;
  int handleHeight = 0;
  int tabHeight = 0;
  int headerHeight = 0;
  int rowHeight = 0;
  int rowGap = 0;
  int hintHeight = 0;
  int rowTextHeight = 0;
  int hintTextHeight = 0;
  int visibleRows = VISIBLE_ROWS;

  int rowsTop() const { return top + handleHeight + tabHeight + headerHeight; }
  int rowStep() const { return rowHeight + rowGap; }
  int rowTop(const int visibleRow) const { return rowsTop() + visibleRow * rowStep(); }

  int visibleRowAt(const int screenY) const {
    if (rowStep() <= 0 || screenY < rowsTop()) return -1;
    const int offset = screenY - rowsTop();
    const int row = offset / rowStep();
    if (row >= visibleRows || offset % rowStep() >= rowHeight) return -1;
    return row;
  }
};

// Keep the drawer geometry tied to the actual UI font metrics. UI scale swaps
// built-in font roles, so fixed 17 px rows clip at the larger sizes. The
// constant minimum also leaves comfortable separation on small UI scales.
inline Geometry geometryFor(const int screenHeight, const int rowTextHeight, const int hintTextHeight,
                            const bool touch = false, const int rowCount = ROW_COUNT, const int screenWidth = 0) {
  Geometry geometry;
  // CrossInk's in-reader drawer leaves the page visible above the sheet. Use
  // the same adaptive portrait/landscape proportions for both touch and
  // button profiles; controls that do not fit scroll within this bounded area.
  const int panelLimit = std::max(1, screenHeight * (screenWidth > screenHeight ? 65 : 50) / 100);
  geometry.rowTextHeight = std::clamp(rowTextHeight, 1, 32);
  geometry.hintTextHeight = std::clamp(hintTextHeight, 1, 24);
  geometry.hintHeight = geometry.hintTextHeight * 2 + 8;
  if (touch) {
    geometry.handleHeight = 12;
    geometry.tabHeight = 52;
    geometry.headerHeight = std::max(40, geometry.rowTextHeight + 8);
    geometry.rowHeight = std::max(46, geometry.rowTextHeight + 20);
    geometry.rowGap = 5;
    const int fixed = geometry.handleHeight + geometry.tabHeight + geometry.headerHeight + geometry.hintHeight + 14;
    const int rowSpace = std::max(1, panelLimit - fixed);
    geometry.visibleRows =
        std::clamp((rowSpace + geometry.rowGap) / geometry.rowStep(), 1, std::max(1, std::min(VISIBLE_ROWS, rowCount)));
    const int content = geometry.handleHeight + geometry.tabHeight + geometry.headerHeight +
                        geometry.visibleRows * geometry.rowStep() - geometry.rowGap + geometry.hintHeight + 14;
    geometry.panelHeight = std::min(content, panelLimit);
    geometry.top = std::max(0, screenHeight - geometry.panelHeight);
  } else {
    geometry.headerHeight = std::max(40, geometry.rowTextHeight + 8);
    geometry.rowHeight = std::max(30, geometry.rowTextHeight + 12);
    geometry.rowGap = 4;
    geometry.handleHeight = 0;
    // Keep the same Reader/Display/Controls icon tabs visible on button-only
    // profiles. Their active state follows the focused row; buttons continue
    // to navigate the complete list without adding a new control path.
    geometry.tabHeight = 52;
    geometry.panelHeight = panelLimit;
    geometry.top = std::max(0, screenHeight - geometry.panelHeight);
    const int rowsAvailable = std::max(1, geometry.panelHeight - geometry.handleHeight - geometry.tabHeight -
                                              geometry.headerHeight - geometry.hintHeight - 8);
    geometry.visibleRows = std::clamp((rowsAvailable + geometry.rowGap) / geometry.rowStep(), 1, std::max(1, rowCount));
  }
  return geometry;
}

inline int clampSelection(const int index) { return std::clamp(index, 0, ROW_COUNT - 1); }

inline int firstVisibleRow(const int selectedIndex, const int visibleRows = VISIBLE_ROWS) {
  const int visible = std::clamp(visibleRows, 1, ROW_COUNT);
  return std::clamp(clampSelection(selectedIndex) - visible + 1, 0, ROW_COUNT - visible);
}

inline int categoryTabAt(const int x, const int screenWidth, const int tabCount = CATEGORY_COUNT) {
  if (screenWidth <= 0 || tabCount <= 0) return 0;
  return std::clamp(x * tabCount / screenWidth, 0, tabCount - 1);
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
