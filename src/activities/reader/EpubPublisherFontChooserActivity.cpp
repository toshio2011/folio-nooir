#include "EpubPublisherFontChooserActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <utility>

#include "components/UITheme.h"
#include "fontIds.h"

using namespace epub_publisher_font_catalog;

EpubPublisherFontChooserActivity::EpubPublisherFontChooserActivity(
    GfxRenderer& renderer, MappedInputManager& mappedInput, std::shared_ptr<Epub> publication, const Catalog& catalog,
    const Capabilities capabilities, const FamilyId savedFamilyId, const ChooserSelectionCallback persistSelection,
    void* persistContext, const DeviceAdapterCallbacks deviceAdapter)
    : Activity("EpubPublisherFontChooser", renderer, mappedInput),
      publication(std::move(publication)),
      catalog(catalog),
      chooser(catalog, capabilities, savedFamilyId),
      persistSelection(persistSelection),
      persistContext(persistContext),
      deviceAdapter(deviceAdapter) {}

void EpubPublisherFontChooserActivity::onEnter() {
  Activity::onEnter();
  showOptions();
}

void EpubPublisherFontChooserActivity::onExit() {
  optionPopup.clear();
  Activity::onExit();
}

bool EpubPublisherFontChooserActivity::handleHomeGesture() {
  closeCancelled();
  return true;
}

void EpubPublisherFontChooserActivity::showOptions() {
  options.clear();
  optionLabels.clear();
  if (!chooser.visible()) {
    closeCancelled();
    return;
  }

  int selectedIndex = 0;
  for (size_t index = 0; index < chooser.optionCount(); ++index) {
    ChooserOption option{};
    if (!chooser.optionAt(index, option)) continue;
    if (option.selected) selectedIndex = static_cast<int>(options.size());
    options.push_back(option);
    optionLabels.emplace_back(option.label);
  }
  if (options.empty()) {
    closeCancelled();
    return;
  }

  // OptionPopup copies its labels, so these pointers only need to live through
  // show(). Stale saved-family rows remain visible but cannot be committed.
  std::vector<const char*> labels(optionLabels.size());
  std::transform(optionLabels.begin(), optionLabels.end(), labels.begin(),
                 [](const std::string& label) { return label.c_str(); });
  const char* title = I18N.get(StrId::STR_FONT_FAMILY);
  if (unavailableSelection) title = "Saved publisher font unavailable";
  if (persistenceFailed) title = "Could not save publisher font preference";
  optionPopup.show(title, labels.data(), static_cast<int>(labels.size()), selectedIndex,
                   [this](const int index) { selectOption(index); });
  requestUpdate();
}

void EpubPublisherFontChooserActivity::selectOption(const int optionIndex) {
  if (optionIndex < 0 || static_cast<size_t>(optionIndex) >= options.size()) return;
  const auto option = options[static_cast<size_t>(optionIndex)];
  if (!option.enabled) {
    unavailableSelection = true;
    persistenceFailed = false;
    showOptions();
    return;
  }

  const ChooserCommitResult result = chooser.commit(option.familyId, persistSelection, persistContext);
  if (result == ChooserCommitResult::Applied) {
    if (!deviceAdapter.applyFamilySelection(publication, catalog, option.familyId)) {
      LOG_ERR("EPUBFONT", "Device adapter rejected a validated publisher family selection");
    }
    complete(true);
    return;
  }
  if (result == ChooserCommitResult::Unchanged) {
    complete(false);
    return;
  }

  persistenceFailed = result == ChooserCommitResult::PersistenceFailed;
  unavailableSelection = result == ChooserCommitResult::UnknownFamily;
  LOG_ERR("EPUBFONT", "Publisher font selection rejected; result=%u", static_cast<unsigned>(result));
  showOptions();
}

void EpubPublisherFontChooserActivity::complete(const bool changed) {
  if (resultSent) return;
  ActivityResult result;
  result.data = ReaderSettingsResult{changed};
  resultSent = true;
  setResult(std::move(result));
  finish();
}

void EpubPublisherFontChooserActivity::closeCancelled() {
  if (resultSent) return;
  ActivityResult result;
  result.isCancelled = true;
  result.data = ReaderSettingsResult{false};
  resultSent = true;
  setResult(std::move(result));
  finish();
}

void EpubPublisherFontChooserActivity::loop() {
  renderer.setUiScaleTextEnabled(true);
  if (optionPopup.handleInput(mappedInput, [this] { requestUpdate(); })) {
    if (!optionPopup.isActive() && !resultSent) closeCancelled();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) closeCancelled();
}

void EpubPublisherFontChooserActivity::render(RenderLock&&) {
  renderer.setUiScaleTextEnabled(true);
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const Rect screen = UITheme::getInstance().getScreenSafeArea(renderer, true, false);
  GUI.drawHeader(renderer, Rect{screen.x, screen.y + metrics.topPadding, screen.width, metrics.headerHeight},
                 I18N.get(StrId::STR_FONT_FAMILY));
  if (optionPopup.processRender(renderer, mappedInput)) return;
  renderer.displayBuffer();
}
