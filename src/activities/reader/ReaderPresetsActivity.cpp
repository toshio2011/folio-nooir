#include "ReaderPresetsActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>

#include <algorithm>
#include <memory>

#include "MappedInputManager.h"
#include "SdCardFontSystem.h"
#include "activities/settings/TextSettingsActivity.h"
#include "activities/util/ConfirmationActivity.h"
#include "activities/util/KeyboardEntryActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr int FOOTER_HEIGHT = 44;
constexpr int PRESET_NAME_LIMIT = static_cast<int>(ReaderPersonalizationStore::MAX_PRESET_NAME);
}

void ReaderPresetsActivity::reload() {
  presets = ReaderPersonalizationStore::listPresets();
  if (presets.empty()) selectedIndex = 0;
  else selectedIndex = std::clamp(selectedIndex, 0, static_cast<int>(presets.size()) - 1);
}

void ReaderPresetsActivity::onEnter() {
  Activity::onEnter();
  reload();
  statusMessage.clear();
  requestUpdate();
}

void ReaderPresetsActivity::applySelected() {
  if (selectedIndex < 0 || selectedIndex >= static_cast<int>(presets.size())) return;
  if (ReaderPersonalizationStore::applyPresetToCurrentBook(presets[static_cast<size_t>(selectedIndex)])) {
    readerSettingsChanged = true;
    setResult(ReaderSettingsResult{true});
    finish();
  } else {
    statusMessage = "Could not apply preset. Check the SD card.";
    requestUpdate(true);
  }
}

void ReaderPresetsActivity::editSelected() {
  if (selectedIndex < 0 || selectedIndex >= static_cast<int>(presets.size())) return;
  const std::string name = presets[static_cast<size_t>(selectedIndex)];
  if (!ReaderPersonalizationStore::applyPresetToCurrentBook(name)) {
    statusMessage = "Could not load preset. Check the SD card.";
    requestUpdate(true);
    return;
  }
  readerSettingsChanged = true;
  startActivityForResult(
      std::make_unique<TextSettingsActivity>(renderer, mappedInput, &sdFontSystem.registry(),
                                             TextSettingsActivity::Tab::Family),
      [this, name](const ActivityResult&) {
        const bool presetSaved = ReaderPersonalizationStore::saveCurrentAsPreset(name);
        const bool bookSaved = ReaderPersonalizationStore::saveCurrent();
        statusMessage = presetSaved && bookSaved ? "Preset updated and applied to this book."
                                                 : "Preset or book settings could not be saved.";
        requestUpdate(true);
      });
}

void ReaderPresetsActivity::saveAs(const std::string& initialName) {
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, "Reader preset name", initialName,
                                              PRESET_NAME_LIMIT),
      [this](const ActivityResult& result) {
        if (!result.isCancelled && std::holds_alternative<KeyboardResult>(result.data)) {
          const std::string name = std::get<KeyboardResult>(result.data).text;
          if (!name.empty() && ReaderPersonalizationStore::saveCurrentAsPreset(name)) {
            statusMessage = "Reader preset saved.";
            reload();
            const std::string safe = ReaderPersonalizationStore::sanitizeName(name);
            const auto found = std::find(presets.begin(), presets.end(), safe);
            if (found != presets.end()) selectedIndex = static_cast<int>(found - presets.begin());
          } else if (!name.empty()) {
            statusMessage = "Preset could not be saved. Check the name and SD card.";
          }
        }
        requestUpdate(true);
      });
}

void ReaderPresetsActivity::duplicateSelected() {
  if (selectedIndex < 0 || selectedIndex >= static_cast<int>(presets.size())) return;
  const std::string source = presets[static_cast<size_t>(selectedIndex)];
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, "Duplicate preset as", source + " copy",
                                              PRESET_NAME_LIMIT),
      [this, source](const ActivityResult& result) {
        if (!result.isCancelled && std::holds_alternative<KeyboardResult>(result.data)) {
          const std::string name = std::get<KeyboardResult>(result.data).text;
          if (ReaderPersonalizationStore::duplicatePreset(source, name)) {
            statusMessage = "Preset duplicated.";
            reload();
          } else {
            statusMessage = "Could not duplicate preset. The name may already exist.";
          }
        }
        requestUpdate(true);
      });
}

void ReaderPresetsActivity::renameSelected() {
  if (selectedIndex < 0 || selectedIndex >= static_cast<int>(presets.size())) return;
  const std::string source = presets[static_cast<size_t>(selectedIndex)];
  startActivityForResult(
      std::make_unique<KeyboardEntryActivity>(renderer, mappedInput, "Rename reader preset", source,
                                              PRESET_NAME_LIMIT),
      [this, source](const ActivityResult& result) {
        if (!result.isCancelled && std::holds_alternative<KeyboardResult>(result.data)) {
          const std::string destination = std::get<KeyboardResult>(result.data).text;
          if (ReaderPersonalizationStore::renamePreset(source, destination)) {
            statusMessage = "Preset renamed.";
            reload();
          } else {
            statusMessage = "Could not rename preset. The new name may already exist.";
          }
        }
        requestUpdate(true);
      });
}

void ReaderPresetsActivity::deleteSelected() {
  if (selectedIndex < 0 || selectedIndex >= static_cast<int>(presets.size())) return;
  const std::string name = presets[static_cast<size_t>(selectedIndex)];
  startActivityForResult(std::make_unique<ConfirmationActivity>(renderer, mappedInput, "Delete reader preset?", name),
                         [this, name](const ActivityResult& result) {
                           if (!result.isCancelled) {
                             if (ReaderPersonalizationStore::removePreset(name)) {
                               statusMessage = "Reader preset deleted.";
                               reload();
                             } else {
                               statusMessage = "Preset could not be deleted.";
                             }
                           }
                           requestUpdate(true);
                         });
}

void ReaderPresetsActivity::saveToSelected() {
  if (selectedIndex < 0 || selectedIndex >= static_cast<int>(presets.size())) return;
  const std::string name = presets[static_cast<size_t>(selectedIndex)];
  if (ReaderPersonalizationStore::saveCurrentAsPreset(name)) statusMessage = "Reader preset updated.";
  else statusMessage = "Preset could not be saved. Check the SD card.";
  requestUpdate(true);
}

void ReaderPresetsActivity::resetBook() {
  if (ReaderPersonalizationStore::resetBookToGlobal()) {
    readerSettingsChanged = true;
    setResult(ReaderSettingsResult{true});
    statusMessage.clear();
    finish();
  } else {
    statusMessage = "Could not restore global reader settings.";
    requestUpdate(true);
  }
}

void ReaderPresetsActivity::showActions() {
  std::vector<std::string> options{"Cancel"};
  if (presets.empty()) {
    options.emplace_back("Save current as preset");
    options.emplace_back("Use global settings for this book");
  } else {
    options.emplace_back("Apply preset");
    options.emplace_back("Edit preset");
    options.emplace_back("Duplicate preset");
    options.emplace_back("Rename preset");
    options.emplace_back("Delete preset");
    options.emplace_back("Save current as preset");
    options.emplace_back("Update selected preset");
    options.emplace_back("Use global settings for this book");
  }
  actionsPopup.show(StrId::STR_READER_PRESETS, options, 0, [this](const int action) {
    if (presets.empty()) {
      if (action == 1) saveAs();
      else if (action == 2) resetBook();
      else requestUpdate(true);
      return;
    }
    switch (action) {
      case 1:
        applySelected();
        break;
      case 2:
        editSelected();
        break;
      case 3:
        duplicateSelected();
        break;
      case 4:
        renameSelected();
        break;
      case 5:
        deleteSelected();
        break;
      case 6:
        saveAs();
        break;
      case 7:
        saveToSelected();
        break;
      case 8:
        resetBook();
        break;
      default:
        requestUpdate(true);
        break;
    }
  });
}

void ReaderPresetsActivity::loop() {
  renderer.setUiScaleTextEnabled(true);
  if (actionsPopup.handleInput(mappedInput, [this] { requestUpdate(); })) return;
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    if (readerSettingsChanged) setResult(ReaderSettingsResult{true});
    finish();
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    showActions();
    requestUpdate();
    return;
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = renderer.getScreenHeight() - contentTop - FOOTER_HEIGHT - metrics.verticalSpacing;
  switch (handleListTouch(selectedIndex, static_cast<int>(presets.size()), contentTop, contentHeight, false)) {
    case ListTouchResult::Activated:
      showActions();
      requestUpdate();
      return;
    case ListTouchResult::Consumed:
      return;
    case ListTouchResult::None:
      break;
  }

  const int pageItems = UITheme::getNumberOfItemsPerPage(renderer, true, false, true, false);
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up) {
    if (!presets.empty()) selectedIndex = ButtonNavigator::nextPageIndex(selectedIndex, presets.size(), pageItems);
    requestUpdate();
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Down) {
    if (!presets.empty()) selectedIndex = ButtonNavigator::previousPageIndex(selectedIndex, presets.size(), pageItems);
    requestUpdate();
    return;
  }
  buttonNavigator.onNextRelease([this] {
    if (!presets.empty()) selectedIndex = ButtonNavigator::nextIndex(selectedIndex, presets.size());
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    if (!presets.empty()) selectedIndex = ButtonNavigator::previousIndex(selectedIndex, presets.size());
    requestUpdate();
  });
}

void ReaderPresetsActivity::render(RenderLock&&) {
  renderer.setUiScaleTextEnabled(true);
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_READER_PRESETS));
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int noticeHeight = statusMessage.empty() ? 0 : 34;
  const int contentHeight = height - contentTop - FOOTER_HEIGHT - metrics.verticalSpacing - noticeHeight;

  if (presets.empty()) {
    renderer.drawCenteredText(UI_12_FONT_ID, contentTop + contentHeight / 2 - 18, "No reader presets saved", true,
                              EpdFontFamily::BOLD);
    renderer.drawCenteredText(SMALL_FONT_ID, contentTop + contentHeight / 2 + 16,
                              "Press OK to save current reader settings");
  } else {
    GUI.drawList(renderer, Rect{0, contentTop, width, contentHeight}, static_cast<int>(presets.size()), selectedIndex,
                 [this](const int index) { return presets[static_cast<size_t>(index)]; }, nullptr, nullptr,
                 [](const int) { return std::string("Reader settings"); }, true);
  }
  if (!statusMessage.empty()) {
    renderer.drawCenteredText(SMALL_FONT_ID, contentTop + contentHeight + metrics.verticalSpacing, statusMessage.c_str());
  }
  if (actionsPopup.processRender(renderer, mappedInput)) return;
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
