#include "PluginHubSettingsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Memory.h>

#include <algorithm>
#include <string>
#include <vector>

#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "fontIds.h"

PluginHubSettingsActivity::PluginHubSettingsActivity(GfxRenderer& renderer, MappedInputManager& input)
    : Activity("PluginHubSettings", renderer, input) {}

void PluginHubSettingsActivity::onEnter() {
  Activity::onEnter();
  provider_ = makeUniqueNoThrow<PluginHubOffline::LocalCatalogProvider>();
  if (!provider_) {
    finish();
    return;
  }
  provider_->begin();
  selected_ = 0;
  requestUpdate();
}

void PluginHubSettingsActivity::onExit() {
  detailsPopup_.dismiss();
  provider_.reset();
  Activity::onExit();
}

int PluginHubSettingsActivity::rowCount() const {
  return 2 + (provider_ ? static_cast<int>(provider_->catalog().size()) : 0);
}

void PluginHubSettingsActivity::showSelectedDetails() {
  if (!provider_ || selected_ < 2) return;
  const auto* descriptor = provider_->catalog().at(static_cast<size_t>(selected_ - 2));
  if (!descriptor) return;

  std::vector<std::string> details;
  details.reserve(4);
  details.emplace_back(std::string(tr(STR_PLUGIN_HUB_ID)) + ": " + descriptor->id);
  details.emplace_back(std::string(tr(STR_PLUGIN_HUB_VERSION)) + ": " + descriptor->version);
  details.emplace_back(tr(STR_PLUGIN_HUB_UNVERIFIED));
  details.emplace_back(tr(STR_PLUGIN_HUB_INSTALL_DISABLED));
  detailsPopup_.show(StrId::STR_PLUGIN_HUB, details, 0, [](int) {});
  requestUpdate();
}

void PluginHubSettingsActivity::loop() {
  if (provider_ && provider_->step()) {
    selected_ = std::clamp(selected_, 0, std::max(0, rowCount() - 1));
    requestUpdate();
  }

  if (detailsPopup_.isActive()) {
    detailsPopup_.handleInput(mappedInput, [this] { requestUpdate(); });
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    showSelectedDetails();
    return;
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight =
      renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
  switch (handleListTouch(selected_, rowCount(), contentTop, contentHeight, false)) {
    case ListTouchResult::Activated:
      showSelectedDetails();
      return;
    case ListTouchResult::Consumed:
      return;
    case ListTouchResult::None:
      break;
  }
  const int total = rowCount();
  const int pageItems = UITheme::getNumberOfItemsPerPage(renderer, true, false, true, false);
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up) {
    selected_ = ButtonNavigator::nextPageIndex(selected_, total, pageItems);
    requestUpdate();
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Down) {
    selected_ = ButtonNavigator::previousPageIndex(selected_, total, pageItems);
    requestUpdate();
    return;
  }
  buttonNavigator_.onNextRelease([this, total] {
    selected_ = ButtonNavigator::nextIndex(selected_, total);
    requestUpdate();
  });
  buttonNavigator_.onPreviousRelease([this, total] {
    selected_ = ButtonNavigator::previousIndex(selected_, total);
    requestUpdate();
  });
  buttonNavigator_.onNextContinuous([this, total, pageItems] {
    selected_ = ButtonNavigator::nextPageIndex(selected_, total, pageItems);
    requestUpdate();
  });
  buttonNavigator_.onPreviousContinuous([this, total, pageItems] {
    selected_ = ButtonNavigator::previousPageIndex(selected_, total, pageItems);
    requestUpdate();
  });
}

void PluginHubSettingsActivity::render(RenderLock&&) {
  if (detailsPopup_.processRender(renderer, mappedInput)) return;
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_PLUGIN_HUB));
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = height - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;

  GUI.drawList(
      renderer, Rect{0, contentTop, width, contentHeight}, rowCount(), selected_,
      [this](const int row) {
        if (row == 0) return std::string(tr(STR_PLUGIN_HUB_NOTICE));
        if (row == 1) {
          if (!provider_) return std::string(tr(STR_PLUGIN_HUB_UNAVAILABLE));
          switch (provider_->state()) {
            case PluginHubOffline::LocalCatalogProvider::State::Scanning:
              return std::string(tr(STR_PLUGIN_HUB_SCANNING));
            case PluginHubOffline::LocalCatalogProvider::State::Unavailable:
              return std::string(tr(STR_PLUGIN_HUB_UNAVAILABLE));
            case PluginHubOffline::LocalCatalogProvider::State::Complete:
              return provider_->catalog().size() == 0 ? std::string(tr(STR_PLUGIN_HUB_EMPTY))
                                                       : std::string(tr(STR_PLUGIN_HUB_CATALOG_LOADED));
            case PluginHubOffline::LocalCatalogProvider::State::LimitReached:
              return std::string(tr(STR_PLUGIN_HUB_LIMIT));
            case PluginHubOffline::LocalCatalogProvider::State::Idle:
              return std::string(tr(STR_PLUGIN_HUB_SCANNING));
          }
        }
        const auto* descriptor = provider_->catalog().at(static_cast<size_t>(row - 2));
        if (!descriptor) return std::string();
        return std::string(descriptor->name) + "  " + descriptor->version + "  [" +
               tr(STR_PLUGIN_HUB_UNVERIFIED) + "]";
      },
      nullptr, nullptr, nullptr, true);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
