#include "StatusBarEdgeContentsActivity.h"

#include <GfxRenderer.h>
#include <HalClock.h>
#include <I18n.h>

#include <string>

#include "CrossPointSettings.h"
#include "MappedInputManager.h"
#include "components/UITheme.h"

namespace {
constexpr int ITEM_COUNT = 6;
const StrId settingNames[2][ITEM_COUNT] = {
    {StrId::STR_TOP_BAR_PAGE_COUNT, StrId::STR_TOP_BAR_PROGRESS_PERCENT, StrId::STR_TOP_BAR_PROGRESS_BAR,
     StrId::STR_TOP_BAR_TITLE, StrId::STR_TOP_BAR_BATTERY, StrId::STR_TOP_BAR_CLOCK},
    {StrId::STR_BOTTOM_BAR_PAGE_COUNT, StrId::STR_BOTTOM_BAR_PROGRESS_PERCENT, StrId::STR_BOTTOM_BAR_PROGRESS_BAR,
     StrId::STR_BOTTOM_BAR_TITLE, StrId::STR_BOTTOM_BAR_BATTERY, StrId::STR_BOTTOM_BAR_CLOCK},
};
const StrId valueNames[] = {StrId::STR_HIDE, StrId::STR_SHOW, StrId::STR_DEFAULT_VALUE};
}  // namespace

void StatusBarEdgeContentsActivity::onEnter() {
  Activity::onEnter();
  selectedIndex = 0;
  visibleItemCount = halClock.isAvailable() ? ITEM_COUNT : ITEM_COUNT - 1;
  requestUpdate();
}

uint8_t& StatusBarEdgeContentsActivity::selectedSetting(const int index) {
  if (topPosition) {
    switch (index) {
      case 0: return SETTINGS.topStatusBarPageCount;
      case 1: return SETTINGS.topStatusBarProgressPercent;
      case 2: return SETTINGS.topStatusBarProgressBar;
      case 3: return SETTINGS.topStatusBarTitle;
      case 4: return SETTINGS.topStatusBarBattery;
      default: return SETTINGS.topStatusBarClock;
    }
  }
  switch (index) {
    case 0: return SETTINGS.bottomStatusBarPageCount;
    case 1: return SETTINGS.bottomStatusBarProgressPercent;
    case 2: return SETTINGS.bottomStatusBarProgressBar;
    case 3: return SETTINGS.bottomStatusBarTitle;
    case 4: return SETTINGS.bottomStatusBarBattery;
    default: return SETTINGS.bottomStatusBarClock;
  }
}

void StatusBarEdgeContentsActivity::loop() {
  if (optionPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  switch (handleListTouch(selectedIndex, visibleItemCount, contentTop, contentHeight, false)) {
    case ListTouchResult::Activated:
      handleSelection();
      requestUpdate();
      return;
    case ListTouchResult::Consumed:
      return;
    case ListTouchResult::None:
      break;
  }

  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    handleSelection();
    requestUpdate();
    return;
  }
  buttonNavigator.onNextRelease([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, visibleItemCount);
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, visibleItemCount);
    requestUpdate();
  });
  buttonNavigator.onNextContinuous([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, visibleItemCount);
    requestUpdate();
  });
  buttonNavigator.onPreviousContinuous([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, visibleItemCount);
    requestUpdate();
  });
}

void StatusBarEdgeContentsActivity::handleSelection() {
  const int edge = topPosition ? 0 : 1;
  uint8_t& value = selectedSetting(selectedIndex);
  const uint8_t current = value < 3 ? value : 2;
  optionPopup.show(settingNames[edge][selectedIndex], valueNames, 3, current, [this](const int selected) {
    selectedSetting(selectedIndex) = static_cast<uint8_t>(selected);
    SETTINGS.saveToFile();
  });
}

void StatusBarEdgeContentsActivity::render(RenderLock&&) {
  if (optionPopup.processRender(renderer, mappedInput)) return;

  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int screenWidth = renderer.getScreenWidth();
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  const int edge = topPosition ? 0 : 1;

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, screenWidth, metrics.headerHeight},
                 I18N.get(topPosition ? StrId::STR_TOP_STATUS_BAR_CONTENTS : StrId::STR_BOTTOM_STATUS_BAR_CONTENTS));
  GUI.drawList(
      renderer, Rect{0, contentTop, screenWidth, contentHeight}, visibleItemCount, selectedIndex,
      [edge](const int index) { return std::string(I18N.get(settingNames[edge][index])); }, nullptr, nullptr,
      [this](const int index) {
        const uint8_t selected = selectedSetting(index);
        return std::string(I18N.get(valueNames[selected < 3 ? selected : 2]));
      }, true);

  const auto labels = mappedInput.mapLabels(I18N.get(StrId::STR_BACK), I18N.get(StrId::STR_TOGGLE),
                                            I18N.get(StrId::STR_DIR_UP), I18N.get(StrId::STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
