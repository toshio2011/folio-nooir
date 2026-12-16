#include "WhatsNewActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <array>

#include "CrossPointState.h"
#include "components/UITheme.h"

namespace {
constexpr std::array<StrId, 4> kReleaseNotes = {
    StrId::STR_WHATS_NEW_READER,
    StrId::STR_WHATS_NEW_BOOKSHELF,
    StrId::STR_WHATS_NEW_TOUCH,
    StrId::STR_WHATS_NEW_CONTROLS,
};
}  // namespace

WhatsNewActivity::WhatsNewActivity(GfxRenderer& renderer, MappedInputManager& input)
    : Activity("WhatsNew", renderer, input) {}

void WhatsNewActivity::onExit() {
  const uint16_t previous = APP_STATE.whatsNewVersion;
  if (previous < RELEASE_VERSION) {
    APP_STATE.whatsNewVersion = RELEASE_VERSION;
    if (!APP_STATE.saveToFile()) APP_STATE.whatsNewVersion = previous;
  }
  Activity::onExit();
}

void WhatsNewActivity::loop() {
  if (mappedInput.wasPressed(MappedInputManager::Button::Back) ||
      mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    finish();
    return;
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight =
      renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
  const auto touch =
      handleListTouch(selected_, static_cast<int>(kReleaseNotes.size()), contentTop, contentHeight, false);
  if (touch == ListTouchResult::Activated) {
    finish();
    return;
  }
  if (touch != ListTouchResult::None) return;

  const int count = static_cast<int>(kReleaseNotes.size());
  buttonNavigator_.onNextRelease([this, count] {
    selected_ = ButtonNavigator::nextIndex(selected_, count);
    requestUpdate();
  });
  buttonNavigator_.onPreviousRelease([this, count] {
    selected_ = ButtonNavigator::previousIndex(selected_, count);
    requestUpdate();
  });
}

void WhatsNewActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_WHATS_NEW));
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = height - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
  GUI.drawList(
      renderer, Rect{0, contentTop, width, contentHeight}, static_cast<int>(kReleaseNotes.size()), selected_,
      [](const int row) {
        return row >= 0 && row < static_cast<int>(kReleaseNotes.size()) ? I18N.get(kReleaseNotes[row]) : "";
      },
      nullptr, nullptr, nullptr, true);
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
