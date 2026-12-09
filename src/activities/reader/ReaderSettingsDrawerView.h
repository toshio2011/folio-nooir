#pragma once

#include <FreeInkUI.h>
#include <FreeInkUIGfxRenderer.h>
#include <GfxRenderer.h>

#include <algorithm>
#include <cstdint>

#include "ReaderSettingsDrawerModel.h"
#include "components/icons/book24.h"
#include "components/icons/settings2.h"
#include "components/icons/text24.h"

namespace reader_settings_drawer::view {
namespace fui = freeink::ui;

struct Category {
  const char* label = nullptr;
  fui::BitmapRef icon{};
};

struct Row {
  const char* label = nullptr;
  const char* value = nullptr;
  bool enabled = true;
  bool toggle = false;
  bool checked = false;
  bool navigate = false;
};

inline const Category* defaultCategories() {
  static const Category categories[] = {
      {"Reader", {Text24Icon, 24, 24, fui::BitmapFormat::Mask1}},
      {"Display", {Book24Icon, 24, 24, fui::BitmapFormat::Mask1}},
      {"Controls", {Settings2Icon, 32, 32, fui::BitmapFormat::Mask1}},
  };
  return categories;
}

template <typename ResolveRow>
inline void render(GfxRenderer& renderer, const Geometry& geometry, const int bodyFontId, const int smallFontId,
                   const char* title, const char* subtitle, const Category* categories, const int activeCategory,
                   const int rowCount, const int selectedRow, const int firstVisibleRow, const bool touch,
                   const bool dark, const char* hintPrimary, const char* hintSecondary, ResolveRow resolveRow) {
  if (rowCount <= 0) return;

  fui::GfxRendererTarget target(renderer);
  target.setFont(fui::GfxRendererTarget::FONT_BODY, bodyFontId);
  target.setFont(fui::GfxRendererTarget::FONT_SMALL, smallFontId);
  const fui::DeviceContext device = target.deviceContext();
  const fui::InputSnapshot noInput{};
  fui::InteractionBuffer<1> interactions;
  fui::Frame<1> frame(target, device, noInput, interactions);

  const int16_t width = static_cast<int16_t>(renderer.getScreenWidth());
  const fui::Color ink = dark ? fui::Color::White : fui::Color::Black;
  const fui::Color paper = dark ? fui::Color::Black : fui::Color::White;
  const fui::Color selectedPaper = dark ? fui::Color::White : fui::Color::Black;
  const fui::Color selectedInk = dark ? fui::Color::Black : fui::Color::White;
  // GfxRenderer's BW reader path inverts glyph pixels for dark pages. FUI
  // foreground paints become TextStyle colors in SettingRow/TabBar, so feed
  // those components the inverse text polarity to preserve the requested
  // foreground after GfxRenderer applies its page inversion. Surface paints
  // stay in the requested palette because solid fills are not page-inverted.
  const bool darkTextInversion = dark && renderer.isDarkMode() && renderer.getRenderMode() == GfxRenderer::BW;
  const auto textForeground = [darkTextInversion](const fui::Color color) {
    if (!darkTextInversion) return fui::Paint::solid(color);
    if (color == fui::Color::White) return fui::Paint::solid(fui::Color::Black);
    if (color == fui::Color::Black) return fui::Paint::solid(fui::Color::White);
    return fui::Paint::solid(color);
  };
  // Every GfxRenderer primitive now applies the same BW dark-page polarity.
  // Surface colors are therefore fed in inverse so the visible palette remains
  // paper/ink as requested; text keeps its separate foreground compensation.
  const auto surfaceColor = [darkTextInversion](const fui::Color color) {
    if (!darkTextInversion) return color;
    if (color == fui::Color::White) return fui::Color::Black;
    if (color == fui::Color::Black) return fui::Color::White;
    return color;
  };
  const fui::Rect panel{0, static_cast<int16_t>(geometry.top), width, static_cast<int16_t>(geometry.panelHeight)};
  // Keep the approved partial-sheet silhouette and content inset shared
  // across input profiles; only the drag affordance is touch-specific.
  constexpr uint8_t panelRadius = 12;
  constexpr uint8_t panelCorners = fui::CornersTop;
  target.fill(panel, fui::Paint::solid(surfaceColor(paper)), panelRadius, panelCorners);
  target.stroke(panel, fui::Paint::solid(surfaceColor(ink)), 1, panelRadius, panelCorners);
  const int16_t borderInset = static_cast<int16_t>(panelRadius);

  if (touch && geometry.handleHeight > 0) {
    const int16_t handleWidth = std::min<int16_t>(38, static_cast<int16_t>(width / 5));
    target.fill(fui::Rect{static_cast<int16_t>((width - handleWidth) / 2),
                          static_cast<int16_t>(panel.y + (geometry.handleHeight - 3) / 2), handleWidth, 3},
                fui::Paint::dither(dark ? fui::Color::LightGray : fui::Color::DarkGray), 2);
  }

  if (categories != nullptr && geometry.tabHeight > 0) {
    fui::TabItem tabs[3]{};
    for (int i = 0; i < reader_settings_drawer::CATEGORY_COUNT; ++i) {
      tabs[i].label = categories[i].label;
      tabs[i].icon = categories[i].icon;
      tabs[i].value = static_cast<int16_t>(i);
      tabs[i].selected = i == activeCategory;
    }
    fui::TabBarProps props;
    props.tabs = tabs;
    props.count = reader_settings_drawer::CATEGORY_COUNT;
    props.action = fui::NO_ACTION;
    props.inputMask = touch ? fui::InputTouch : static_cast<decltype(props.inputMask)>(0);
    props.iconSize = 18;
    props.minTouchSize = 44;
    props.text.font = fui::GfxRendererTarget::FONT_SMALL;
    props.tabStyles = fui::plainStyles(fui::Paint::solid(surfaceColor(ink)));
    props.tabStyles.normal.background = fui::Paint::solid(surfaceColor(paper));
    props.tabStyles.normal.foreground = textForeground(ink);
    props.tabStyles.normal.border = fui::Paint::solid(surfaceColor(ink));
    props.tabStyles.normal.borderWidth = 1;
    props.tabStyles.selected.background = fui::Paint::solid(surfaceColor(selectedPaper));
    props.tabStyles.selected.foreground = textForeground(selectedInk);
    props.tabStyles.selected.radius = 5;
    props.tabStyles.selected.border = fui::Paint::solid(surfaceColor(selectedPaper));
    props.tabStyles.selected.borderWidth = 1;
    props.tabInset = fui::Insets{3, 3, 3, 3};
    props.contentInset = fui::Insets{2, 2, 2, 2};
    props.gap = 3;
    const fui::Rect tabRect{8, static_cast<int16_t>(panel.y + geometry.handleHeight), static_cast<int16_t>(width - 16),
                            static_cast<int16_t>(geometry.tabHeight)};
    fui::tabBar(frame, tabRect, props);
  }

  const int16_t headerY = static_cast<int16_t>(panel.y + geometry.handleHeight + geometry.tabHeight);
  fui::HeaderProps header;
  header.title = title;
  // The category strip already identifies the current section. Repeating it
  // beneath the title crowded portrait button-only drawers and made the two
  // labels look like one overlapping heading.
  header.subtitle = touch || categories != nullptr ? nullptr : subtitle;
  header.centered = false;
  header.borderEdges = fui::EdgeBottom;
  header.styles = fui::plainStyles(fui::Paint::solid(surfaceColor(ink)));
  header.styles.normal.background = fui::Paint::solid(surfaceColor(paper));
  header.styles.normal.foreground = textForeground(ink);
  header.styles.normal.border = fui::Paint::solid(surfaceColor(ink));
  header.styles.normal.borderWidth = 1;
  header.titleText.font = fui::GfxRendererTarget::FONT_BODY;
  header.titleText.bold = true;
  header.subtitleText.font = fui::GfxRendererTarget::FONT_SMALL;
  header.sidePadding = 10;
  const fui::Rect headerRect{6, headerY, static_cast<int16_t>(width - 12), static_cast<int16_t>(geometry.headerHeight)};
  fui::header(frame, headerRect, header);

  fui::StyleSet rowStyles = fui::defaultListRowStyles();
  rowStyles.normal.background = fui::Paint::solid(surfaceColor(paper));
  rowStyles.normal.foreground = textForeground(ink);
  rowStyles.normal.border = fui::Paint::none();
  rowStyles.selected.background = fui::Paint::solid(surfaceColor(selectedPaper));
  rowStyles.selected.foreground = textForeground(selectedInk);
  rowStyles.selected.border = fui::Paint::solid(surfaceColor(ink));
  rowStyles.selected.borderWidth = 1;
  rowStyles.selected.radius = 5;

  const int visible = std::max(1, std::min(geometry.visibleRows, rowCount));
  const int first = std::clamp(firstVisibleRow, 0, std::max(0, rowCount - visible));
  for (int visibleIndex = 0; visibleIndex < visible; ++visibleIndex) {
    const int rowIndex = first + visibleIndex;
    const Row source = resolveRow(rowIndex);
    fui::SettingRowProps props;
    props.label = source.label;
    props.value = source.toggle ? nullptr : source.value;
    props.enabled = source.enabled;
    props.drawChevron = source.navigate;
    props.action = fui::NO_ACTION;
    props.minTouchSize = touch ? 44 : static_cast<int16_t>(geometry.rowHeight);
    props.sidePadding = 10;
    props.textGap = 8;
    props.radius = 5;
    props.styles = rowStyles;
    props.state = rowIndex == selectedRow ? fui::StateSelected : fui::StateNormal;
    props.labelText.font = fui::GfxRendererTarget::FONT_BODY;
    props.valueText.font = fui::GfxRendererTarget::FONT_SMALL;
    const fui::Rect rowRect{8, static_cast<int16_t>(geometry.rowTop(visibleIndex)), static_cast<int16_t>(width - 20),
                            static_cast<int16_t>(geometry.rowHeight)};
    if (source.toggle) {
      fui::ToggleRowProps toggle;
      toggle.row = props;
      toggle.checked = source.checked;
      toggle.radius = 4;
      toggle.knobRadius = 4;
      toggle.track = fui::Paint::solid(surfaceColor(dark ? fui::Color::DarkGray : fui::Color::LightGray));
      toggle.checkedTrack = fui::Paint::solid(surfaceColor(selectedPaper));
      toggle.border = fui::Paint::solid(surfaceColor(ink));
      toggle.knob = fui::Paint::solid(surfaceColor(ink));
      toggle.checkedKnob = fui::Paint::solid(surfaceColor(selectedInk));
      fui::toggleRow(frame, rowRect, toggle);
    } else {
      fui::settingRow(frame, rowRect, props);
    }
  }

  const int rowAreaHeight = std::max(1, visible * geometry.rowStep() - geometry.rowGap);
  if (dark && rowCount > visible) {
    const int trackX = width - 8;
    const int thumbHeight = std::max(12, rowAreaHeight * visible / rowCount);
    const int range = std::max(1, rowCount - visible);
    const int thumbTop = geometry.rowsTop() + (rowAreaHeight - thumbHeight) * std::min(first, range) / range;
    target.fill(fui::Rect{static_cast<int16_t>(trackX), static_cast<int16_t>(geometry.rowsTop()), 3,
                          static_cast<int16_t>(rowAreaHeight)},
                fui::Paint::dither(fui::Color::DarkGray));
    target.fill(
        fui::Rect{static_cast<int16_t>(trackX), static_cast<int16_t>(thumbTop), 3, static_cast<int16_t>(thumbHeight)},
        fui::Paint::solid(surfaceColor(fui::Color::White)));
  } else {
    fui::drawListScrollIndicator(frame.target(),
                                 fui::Rect{static_cast<int16_t>(width - 8), static_cast<int16_t>(geometry.rowsTop()), 4,
                                           static_cast<int16_t>(rowAreaHeight)},
                                 static_cast<uint32_t>(rowCount), static_cast<uint32_t>(visible),
                                 static_cast<uint32_t>(first), 3, 0, 1);
  }

  const int hintTop = panel.y + panel.height - geometry.hintHeight;
  target.fill(fui::Rect{8, static_cast<int16_t>(hintTop), static_cast<int16_t>(width - 16), 1},
              fui::Paint::solid(surfaceColor(ink)));
  fui::TextStyle hint;
  hint.font = fui::GfxRendererTarget::FONT_SMALL;
  hint.align = fui::TextAlign::Center;
  const int lineHeight = std::max(1, renderer.getLineHeight(smallFontId));
  const int y1 = hintTop + std::max(0, (geometry.hintHeight - 2 * lineHeight - 2) / 2);
  const fui::Rect hintRect{10, static_cast<int16_t>(y1), static_cast<int16_t>(width - 20),
                           static_cast<int16_t>(lineHeight)};
  if (hintPrimary) target.text(hintRect, hintPrimary, hint);
  if (hintSecondary) {
    target.text(
        fui::Rect{hintRect.x, static_cast<int16_t>(hintRect.y + lineHeight + 2), hintRect.width, hintRect.height},
        hintSecondary, hint);
  }
  // The button drawer header begins at the panel top and would otherwise
  // overpaint the sheet boundary. Draw this separator after all components.
  renderer.drawLine(borderInset, geometry.top, width - borderInset - 1, geometry.top);
}

}  // namespace reader_settings_drawer::view
