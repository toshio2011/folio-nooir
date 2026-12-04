#include "StatusBarLayoutPreview.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <cstdio>
#include <string>

#include "fontIds.h"

namespace {
using status_bar_layout_model::Field;
using status_bar_layout_model::Slot;

const char* sampleFor(const Field field, const char* title, const bool clockAvailable) {
  switch (field) {
    case Field::PageCount: return "8/32";
    case Field::ProgressPercent: return "25%";
    case Field::Title: return title;
    case Field::Battery: return "84%";
    case Field::Clock: return clockAvailable ? "14:30" : "";
  }
  return "";
}

void drawSlot(GfxRenderer& renderer, const int x, const int y, const int width, const int height,
              const status_bar_layout_model::Layout& layout, const Slot slot, const char* title,
              const bool clockAvailable, const bool highlighted) {
  const int inset = 5;
  if (highlighted && width > inset * 2 && height > inset * 2) {
    renderer.drawRect(x + inset, y + inset, width - inset * 2, height - inset * 2, 1, true);
  }

  const auto fields = status_bar_layout_model::fieldsFor(layout, slot);
  char value[128] = {};
  size_t valueLength = 0;
  for (uint8_t index = 0; index < fields.count; ++index) {
    const char* sample = sampleFor(fields.fields[index], title, clockAvailable);
    if (sample[0] == '\0') continue;
    const int written = snprintf(value + valueLength, sizeof(value) - valueLength, "%s%s",
                                 valueLength == 0 ? "" : "  ", sample);
    if (written < 0) break;
    valueLength = std::min(sizeof(value) - 1, valueLength + static_cast<size_t>(written));
  }
  if (valueLength == 0) value[0] = '-';

  const int maxTextWidth = std::max(1, width - inset * 2);
  const int valueWidth = renderer.getTextWidth(UI_10_FONT_ID, value);
  std::string fitted;
  const char* displayValue = value;
  int textWidth = valueWidth;
  if (valueWidth > maxTextWidth) {
    fitted = renderer.truncatedText(UI_10_FONT_ID, value, maxTextWidth);
    displayValue = fitted.c_str();
    textWidth = renderer.getTextWidth(UI_10_FONT_ID, displayValue);
  }
  int textX = x + inset;
  if (status_bar_layout_model::slotColumn(slot) == 1) {
    textX = x + std::max(inset, (width - textWidth) / 2);
  } else if (status_bar_layout_model::slotColumn(slot) == 2) {
    textX += std::max(0, width - textWidth - inset);
  }
  const int textY = y + std::max(0, (height - renderer.getLineHeight(UI_10_FONT_ID)) / 2);
  renderer.drawText(UI_10_FONT_ID, textX, textY, displayValue);
}
}  // namespace

void drawStatusBarLayoutPreview(GfxRenderer& renderer, const int x, const int y, const int width, const int height,
                                const status_bar_layout_model::Layout& layout, const bool clockAvailable,
                                const int highlightedSlot) {
  if (width < 80 || height < 32) return;

  renderer.drawRect(x, y, width, height);
  const int rowHeight = height / 2;
  const int labelWidth = std::min(50, width / 5);
  const int dataX = x + labelWidth;
  const int dataWidth = width - labelWidth;
  const int cellWidth = dataWidth / 3;
  renderer.drawLine(x + labelWidth, y, x + labelWidth, y + height - 1);
  renderer.drawLine(x, y + rowHeight, x + width - 1, y + rowHeight);
  for (int column = 1; column < 3; ++column) {
    renderer.drawLine(dataX + cellWidth * column, y, dataX + cellWidth * column, y + height - 1);
  }

  const int labelY = y + std::max(0, (rowHeight - renderer.getLineHeight(UI_10_FONT_ID)) / 2);
  renderer.drawText(UI_10_FONT_ID, x + 4, labelY, tr(STR_TOP));
  renderer.drawText(UI_10_FONT_ID, x + 4, y + rowHeight + labelY - y, tr(STR_BOTTOM));

  const char* title = tr(STR_EXAMPLE_BOOK);
  for (int slotIndex = 0; slotIndex < static_cast<int>(status_bar_layout_model::kSlotCount); ++slotIndex) {
    const Slot slot = static_cast<Slot>(slotIndex);
    const int row = slotIndex / 3;
    const int column = slotIndex % 3;
    const int slotX = dataX + column * cellWidth;
    const int slotY = y + row * rowHeight;
    const int slotWidth = column == 2 ? x + width - slotX : cellWidth;
    drawSlot(renderer, slotX, slotY, slotWidth, rowHeight, layout, slot, title, clockAvailable,
             slotIndex == highlightedSlot);
  }
}
