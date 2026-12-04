#include "StatusBarSlotEditorActivity.h"

#include <GfxRenderer.h>
#include <HalClock.h>
#include <I18n.h>

#include <algorithm>
#include <string>
#include <vector>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "StatusBarLayoutPreview.h"
#include "components/UITheme.h"

namespace {
using status_bar_layout_model::Field;
using status_bar_layout_model::kFieldCount;
using status_bar_layout_model::Slot;

const StrId kSlotNames[status_bar_layout_model::kSlotCount] = {
    StrId::STR_TOP_LEFT_STATUS_SLOT,      StrId::STR_TOP_CENTER_STATUS_SLOT,
    StrId::STR_TOP_RIGHT_STATUS_SLOT,     StrId::STR_BOTTOM_LEFT_STATUS_SLOT,
    StrId::STR_BOTTOM_CENTER_STATUS_SLOT, StrId::STR_BOTTOM_RIGHT_STATUS_SLOT};
const StrId kFieldNames[kFieldCount] = {
    StrId::STR_CHAPTER_PAGE_COUNT, StrId::STR_BOOK_PROGRESS_PERCENTAGE, StrId::STR_TITLE,
    StrId::STR_BATTERY, StrId::STR_CLOCK};

std::vector<std::string> orderOptions() {
  std::vector<std::string> options;
  options.reserve(status_bar_layout_model::kMaxFieldsPerSlot + 1);
  options.emplace_back(I18N.get(StrId::STR_HIDE));
  for (uint8_t order = 1; order <= status_bar_layout_model::kMaxFieldsPerSlot; ++order) {
    options.emplace_back(std::to_string(order));
  }
  return options;
}

}  // namespace

void StatusBarSlotEditorActivity::onEnter() {
  Activity::onEnter();
  visibleFieldCount = halClock.isAvailable() ? kFieldCount : kFieldCount - 1;
  selectedIndex = 0;
  requestUpdate();
}

void StatusBarSlotEditorActivity::loop() {
  if (optionPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int previewTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int previewHeight = std::min(104, std::max(72, renderer.getScreenHeight() / 10));
  const int contentTop = previewTop + previewHeight + metrics.verticalSpacing;
  const int contentHeight = renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  switch (handleListTouch(selectedIndex, visibleFieldCount, contentTop, contentHeight, false)) {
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
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, visibleFieldCount);
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, visibleFieldCount);
    requestUpdate();
  });
  buttonNavigator.onNextContinuous([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, visibleFieldCount);
    requestUpdate();
  });
  buttonNavigator.onPreviousContinuous([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, visibleFieldCount);
    requestUpdate();
  });
}

void StatusBarSlotEditorActivity::handleSelection() {
  const Field field = static_cast<Field>(selectedIndex + 1);
  auto layout = SETTINGS.getStatusBarLayout();
  const uint8_t currentOrder = status_bar_layout_model::fieldOrder(layout, slot, field);
  const auto options = orderOptions();
  optionPopup.show(kFieldNames[selectedIndex], options, currentOrder, [this, field](const int order) {
    auto updated = SETTINGS.getStatusBarLayout();
    if (status_bar_layout_model::assignFieldOrder(updated, slot, field, static_cast<uint8_t>(order))) {
      SETTINGS.setStatusBarLayout(updated);
      SETTINGS.statusBarLayoutConfigured = 1;
      SETTINGS.saveToFile();
    }
  });
}

void StatusBarSlotEditorActivity::render(RenderLock&&) {
  if (optionPopup.processRender(renderer, mappedInput)) return;
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int previewTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int previewHeight = std::min(104, std::max(72, renderer.getScreenHeight() / 10));
  const int contentTop = previewTop + previewHeight + metrics.verticalSpacing;
  const int contentHeight = renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  const auto layout = SETTINGS.getStatusBarLayout();
  const auto fields = status_bar_layout_model::fieldsFor(layout, slot);

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight},
                 I18N.get(kSlotNames[status_bar_layout_model::slotIndex(slot)]));
  drawStatusBarLayoutPreview(renderer, metrics.contentSidePadding, previewTop,
                             width - metrics.contentSidePadding * 2, previewHeight, layout, halClock.isAvailable(),
                             static_cast<int>(slot));
  GUI.drawList(
      renderer, Rect{0, contentTop, width, contentHeight}, visibleFieldCount, selectedIndex,
      [](const int index) { return std::string(I18N.get(kFieldNames[index])); }, nullptr, nullptr,
      [&fields](const int index) {
        const Field field = static_cast<Field>(index + 1);
        for (uint8_t position = 0; position < fields.count; ++position) {
          if (fields.fields[position] == field) return std::to_string(position + 1);
        }
        return std::string(I18N.get(StrId::STR_HIDE));
      }, true);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_TOGGLE), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
