#include "StatusBarLayoutActivity.h"

#include <GfxRenderer.h>
#include <HalClock.h>
#include <I18n.h>

#include <algorithm>
#include <memory>
#include <string>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "StatusBarLayoutPreview.h"
#include "StatusBarSlotEditorActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
using status_bar_layout_model::Field;
using status_bar_layout_model::Layout;
using status_bar_layout_model::Slot;

constexpr int kMenuCount = 8;
constexpr int kSlotCount = 6;
const StrId kSlotNames[kSlotCount] = {
    StrId::STR_TOP_LEFT_STATUS_SLOT,     StrId::STR_TOP_CENTER_STATUS_SLOT,
    StrId::STR_TOP_RIGHT_STATUS_SLOT,    StrId::STR_BOTTOM_LEFT_STATUS_SLOT,
    StrId::STR_BOTTOM_CENTER_STATUS_SLOT, StrId::STR_BOTTOM_RIGHT_STATUS_SLOT};
const StrId kFieldNames[status_bar_layout_model::kFieldCount] = {
    StrId::STR_CHAPTER_PAGE_COUNT, StrId::STR_BOOK_PROGRESS_PERCENTAGE, StrId::STR_TITLE,
    StrId::STR_BATTERY, StrId::STR_CLOCK};

Slot slotForIndex(const int index) { return static_cast<Slot>(index - 1); }

void seedLayoutFromExistingSettings() {
  Layout layout{};
  const auto add = [&layout](const Slot slot, const Field field) {
    status_bar_layout_model::toggleField(layout, slot, field);
  };

  for (int edge = 0; edge < 2; ++edge) {
    const bool top = edge == 0;
    const auto spec = SETTINGS.statusBarSpecForEdge(top);
    const Slot left = top ? Slot::TopLeft : Slot::BottomLeft;
    const Slot center = top ? Slot::TopCenter : Slot::BottomCenter;
    const Slot right = top ? Slot::TopRight : Slot::BottomRight;
    if (spec.showBattery) add(left, Field::Battery);
    if (spec.showsClock() && halClock.isAvailable()) {
      const bool clockOnLeft = spec.clockMode == CrossPointSettings::STATUS_BAR_CLOCK_LEFT;
      add(clockOnLeft ? left : right, Field::Clock);
    }
    if (spec.showsTitle()) add(center, Field::Title);
    if (spec.showChapterPageCount) add(right, Field::PageCount);
    if (spec.showBookProgressPercent) add(right, Field::ProgressPercent);
  }

  SETTINGS.setStatusBarLayout(layout);
  SETTINGS.statusBarLayoutConfigured = 1;
}

std::string slotSummary(const Layout& layout, const Slot slot) {
  const auto fields = status_bar_layout_model::fieldsFor(layout, slot);
  if (fields.count == 0) return tr(STR_HIDE);
  std::string summary;
  for (uint8_t index = 0; index < fields.count; ++index) {
    const auto fieldIndex = static_cast<uint8_t>(fields.fields[index]) - 1;
    if (fieldIndex >= status_bar_layout_model::kFieldCount) continue;
    if (!summary.empty()) summary += ", ";
    summary += I18N.get(kFieldNames[fieldIndex]);
  }
  return summary.empty() ? tr(STR_HIDE) : summary;
}

}  // namespace

void StatusBarLayoutActivity::onEnter() {
  Activity::onEnter();
  selectedIndex = 0;
  requestUpdate();
}

void StatusBarLayoutActivity::loop() {
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int previewTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int previewHeight = std::min(112, std::max(72, renderer.getScreenHeight() / 9));
  const int contentTop = previewTop + previewHeight + metrics.verticalSpacing;
  const int contentHeight = renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  switch (handleListTouch(selectedIndex, kMenuCount, contentTop, contentHeight, false)) {
    case ListTouchResult::Activated:
      handleSelection();
      requestUpdate();
      return;
    case ListTouchResult::Consumed:
      return;
    case ListTouchResult::None:
      break;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    handleSelection();
    requestUpdate();
    return;
  }
  buttonNavigator.onNextRelease([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, kMenuCount);
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, kMenuCount);
    requestUpdate();
  });
  buttonNavigator.onNextContinuous([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, kMenuCount);
    requestUpdate();
  });
  buttonNavigator.onPreviousContinuous([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, kMenuCount);
    requestUpdate();
  });
}

void StatusBarLayoutActivity::handleSelection() {
  if (selectedIndex == 0) {
    if (!SETTINGS.statusBarLayoutEnabled && !SETTINGS.statusBarLayoutConfigured) seedLayoutFromExistingSettings();
    SETTINGS.statusBarLayoutEnabled = SETTINGS.statusBarLayoutEnabled ? 0 : 1;
    SETTINGS.saveToFile();
    return;
  }
  if (selectedIndex <= kSlotCount) {
    if (!SETTINGS.statusBarLayoutConfigured) seedLayoutFromExistingSettings();
    startActivityForResult(
        std::make_unique<StatusBarSlotEditorActivity>(renderer, mappedInput, slotForIndex(selectedIndex)), nullptr);
    return;
  }
  if (selectedIndex == kMenuCount - 1) {
    seedLayoutFromExistingSettings();
    SETTINGS.saveToFile();
  }
}

void StatusBarLayoutActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int previewTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int previewHeight = std::min(112, std::max(72, renderer.getScreenHeight() / 9));
  const int contentTop = previewTop + previewHeight + metrics.verticalSpacing;
  const int contentHeight = renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  const auto layout = SETTINGS.getStatusBarLayout();

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_STATUS_BAR_LAYOUT));
  drawStatusBarLayoutPreview(renderer, metrics.contentSidePadding, previewTop,
                             width - metrics.contentSidePadding * 2, previewHeight, layout, halClock.isAvailable());
  GUI.drawList(
      renderer, Rect{0, contentTop, width, contentHeight}, kMenuCount, selectedIndex,
      [](const int index) {
        if (index == 0) return std::string(I18N.get(StrId::STR_STATUS_BAR_LAYOUT));
        if (index <= kSlotCount) return std::string(I18N.get(kSlotNames[index - 1]));
        return std::string(I18N.get(StrId::STR_STATUS_BAR_LAYOUT_RESET));
      }, nullptr, nullptr,
      [&layout](const int index) {
        if (index == 0) return std::string(SETTINGS.statusBarLayoutEnabled ? tr(STR_SHOW) : tr(STR_HIDE));
        if (index <= kSlotCount) return slotSummary(layout, slotForIndex(index));
        return std::string();
      }, true, nullptr, nullptr, [](const int index) { return index > 0 && index <= kSlotCount; });

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_TOGGLE), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
