#include "LanguageSelectActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <string>

#include "AuthenticatedResourceInstall.h"
#include "CrossPointSettings.h"
#include "I18nKeys.h"
#include "MappedInputManager.h"
#include "components/OptionPopup.h"
#include "fontIds.h"

void LanguageSelectActivity::onEnter() {
  Activity::onEnter();
  catalog.reset();
  const auto result = I18N.discover(catalog);
  if (result != language_cache::Result::Ok) {
    LOG_ERR("LANG", "Language picker discovery failed: %s", language_cache::resultName(result));
    catalog.reset();
    catalog.add("EN", "English", "");
    if (std::strcmp(I18N.getCode(), "EN") != 0) catalog.add(I18N.getCode(), I18N.getName(), "", true);
  }
  localItemCount = static_cast<int>(catalog.count);
  const AssetCatalog::Catalog* online = installContext_ && installContext_->session
                                            ? installContext_->session->catalog()
                                            : nullptr;
  totalItems = localItemCount +
               (online && online->kind == AssetCatalog::Kind::Translation ? static_cast<int>(online->count) : 0);
  selectedIndex = 0;
  for (int i = 0; i < localItemCount; ++i) {
    if (std::strcmp(catalog.code(static_cast<size_t>(i)), SETTINGS.languageCode) == 0) {
      selectedIndex = i;
      break;
    }
  }
  requestUpdate();
}

void LanguageSelectActivity::onExit() {
  popup_.clear();
  catalog.reset();
  Activity::onExit();
}

void LanguageSelectActivity::loop() {
  const PendingAction pending = pendingAction_;
  pendingAction_ = PendingAction::None;
  if (pending == PendingAction::UseOrUpdate) {
    applyRequested_ = true;
    handleSelection();
    return;
  }
  if (pending == PendingAction::ConfirmRemove) {
    const StrId options[] = {StrId::STR_DELETE, StrId::STR_CANCEL};
    popup_.show(StrId::STR_LANGUAGE_REMOVE_CONFIRM, options, 2, 1, [this](int index) {
      if (index == 0) pendingAction_ = PendingAction::Remove;
    });
    requestUpdate();
    return;
  }
  if (pending == PendingAction::Remove) {
    removeSelectedPack();
    return;
  }
  if (popup_.isActive()) {
    popup_.handleInput(mappedInput, [this] { requestUpdate(); });
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    onBack();
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    handleSelection();
    return;
  }

  const auto& metrics = UITheme::getInstance().getMetrics();
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight =
      renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
  switch (handleListTouch(selectedIndex, totalItems, contentTop, contentHeight, false)) {
    case ListTouchResult::Activated:
      handleSelection();
      return;
    case ListTouchResult::Consumed:
      return;
    case ListTouchResult::None:
      break;
  }

  const int pageItems = UITheme::getNumberOfItemsPerPage(renderer, true, false, true, false);
  const auto swipe = mappedInput.wasSwipe();
  if (swipe == MappedInputManager::SwipeDir::Up) {
    selectedIndex = ButtonNavigator::nextPageIndex(selectedIndex, totalItems, pageItems);
    requestUpdate();
    return;
  }
  if (swipe == MappedInputManager::SwipeDir::Down) {
    selectedIndex = ButtonNavigator::previousPageIndex(selectedIndex, totalItems, pageItems);
    requestUpdate();
    return;
  }
  buttonNavigator.onNextRelease([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, totalItems);
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, totalItems);
    requestUpdate();
  });
  buttonNavigator.onNextContinuous([this, pageItems] {
    selectedIndex = ButtonNavigator::nextPageIndex(selectedIndex, totalItems, pageItems);
    requestUpdate();
  });
  buttonNavigator.onPreviousContinuous([this, pageItems] {
    selectedIndex = ButtonNavigator::previousPageIndex(selectedIndex, totalItems, pageItems);
    requestUpdate();
  });
}

void LanguageSelectActivity::handleSelection() {
  if (selectedIndex < 0 || selectedIndex >= totalItems) return;
  const AssetCatalog::Catalog* online = installContext_ && installContext_->session
                                            ? installContext_->session->catalog()
                                            : nullptr;
  if (selectedIndex >= localItemCount) {
    const int onlineIndex = selectedIndex - localItemCount;
    if (!online || online->kind != AssetCatalog::Kind::Translation || onlineIndex < 0 ||
        onlineIndex >= static_cast<int>(online->count) || !installContext_)
      return;
    onlineInstalling_ = true;
    onlineCancel_ = false;
    onlineReceived_ = onlineTotal_ = 0;
    const auto previousCancel = installContext_->cancel;
    const auto previousProgress = installContext_->progress;
    void* const previousProgressContext = installContext_->progressContext;
    installContext_->cancel = &onlineCancel_;
    installContext_->progress = &LanguageSelectActivity::onlineProgress;
    installContext_->progressContext = this;
    const char* const previousSelectedId = installContext_->selectedId;
    installContext_->selectedId = online->entries[onlineIndex].code;
    const auto status = VerifiedResourceInstall::publishVerifiedSelection(*installContext_->session, *installContext_);
    installContext_->selectedId = previousSelectedId;
    installContext_->cancel = previousCancel;
    installContext_->progress = previousProgress;
    installContext_->progressContext = previousProgressContext;
    onlineInstalling_ = false;
    if (status == AssetCatalog::SequenceStatus::Ok) {
      catalog.reset();
      if (I18N.discover(catalog) == language_cache::Result::Ok) {
        localItemCount = static_cast<int>(catalog.count);
        totalItems = localItemCount;
        selectedIndex = 0;
        for (int i = 0; i < localItemCount; ++i)
          if (std::strcmp(catalog.code(static_cast<size_t>(i)), online->entries[onlineIndex].code) == 0) {
            selectedIndex = i;
            break;
          }
      }
    } else {
      const StrId options[] = {StrId::STR_CONFIRM};
      popup_.show(onlineCancel_ ? StrId::STR_CANCEL : StrId::STR_UPDATE_FAILED, options, 1, 0,
                  [this](int) { requestUpdate(); });
    }
    requestUpdate();
    return;
  }
  I18n::Option selected{};
  catalog.select(static_cast<size_t>(selectedIndex), selected);
  if (selected.duplicate) return;
  if (selected.path[0] && !std::strcmp(selected.code, "EN")) {
    onBack();
    return;
  }
  if (selected.path[0] && !applyRequested_) {
    selectedPack = selected;
    showPackActions();
    return;
  }
  applyRequested_ = false;
  if (!selected.path[0] && std::strcmp(selected.code, SETTINGS.languageCode) == 0 &&
      (!selected.generation || selected.generation == SETTINGS.languageCacheGeneration)) {
    onBack();
    return;
  }

  if (selected.path[0]) {
    {
      RenderLock lock(*this);
      GUI.drawPopup(renderer, tr(STR_LOADING));
      renderer.displayBuffer();
    }
    language_cache::Installed installed{};
    const auto status = I18N.prepare(selected.path, installed);
    if (status != language_cache::Result::Ok && status != language_cache::Result::Unchanged) {
      LOG_ERR("LANG", "Could not install %s: %s", selected.code, language_cache::resultName(status));
      {
        RenderLock lock(*this);
        GUI.drawPopup(renderer, language_cache::resultName(status));
        renderer.displayBuffer();
      }
      requestUpdate();
      return;
    }
    if (status == language_cache::Result::Unchanged) installed.generation = selected.generation;
    std::strcpy(installed.metadata.code, selected.code);
    const char* previousCode = SETTINGS.languageCode;
    char savedCode[sizeof(SETTINGS.languageCode)];
    std::strcpy(savedCode, previousCode);
    const uint64_t previousGeneration = SETTINGS.languageCacheGeneration;
    const uint8_t previousLanguage = SETTINGS.language;
    std::strncpy(SETTINGS.languageCode, selected.code, sizeof(SETTINGS.languageCode) - 1);
    SETTINGS.languageCode[sizeof(SETTINGS.languageCode) - 1] = '\0';
    SETTINGS.language = static_cast<uint8_t>(I18N.languageFromCode(selected.code));
    SETTINGS.languageCacheGeneration = installed.generation;
    if (!SETTINGS.saveToFile()) {
      std::strcpy(SETTINGS.languageCode, savedCode);
      SETTINGS.languageCacheGeneration = previousGeneration;
      SETTINGS.language = previousLanguage;
      LOG_ERR("LANG", "Could not save selected locale %s", selected.code);
      requestUpdate();
      return;
    }
    restartRequired = true;
    requestUpdate();
    return;
  }

  // English is the embedded fallback. Other pathless entries are the active cache.
  char savedCode[sizeof(SETTINGS.languageCode)];
  std::strcpy(savedCode, SETTINGS.languageCode);
  const uint8_t savedLanguage = SETTINGS.language;
  const uint64_t savedGeneration = SETTINGS.languageCacheGeneration;
  std::strncpy(SETTINGS.languageCode, selected.code, sizeof(SETTINGS.languageCode) - 1);
  SETTINGS.languageCode[sizeof(SETTINGS.languageCode) - 1] = '\0';
  SETTINGS.language = static_cast<uint8_t>(I18N.languageFromCode(selected.code));
  SETTINGS.languageCacheGeneration = selected.generation;
  if (!SETTINGS.saveToFile()) {
    std::strcpy(SETTINGS.languageCode, savedCode);
    SETTINGS.language = savedLanguage;
    SETTINGS.languageCacheGeneration = savedGeneration;
    LOG_ERR("LANG", "Could not save selected locale %s", selected.code);
    return;
  }
  if (std::strcmp(selected.code, "EN") == 0) I18N.setLanguage(Language::EN);
  onBack();
}

void LanguageSelectActivity::showPackActions() {
  const StrId options[] = {StrId::STR_LANGUAGE_USE_UPDATE, StrId::STR_DELETE, StrId::STR_CANCEL};
  popup_.show(StrId::STR_LANGUAGE, options, 3, 0, [this](int index) {
    if (index == 0)
      pendingAction_ = PendingAction::UseOrUpdate;
    else if (index == 1)
      pendingAction_ = PendingAction::ConfirmRemove;
  });
  requestUpdate();
}

void LanguageSelectActivity::removeSelectedPack() {
  if (!selectedPack.path[0] || !std::strcmp(selectedPack.code, "EN")) return;
  const bool active = std::strcmp(selectedPack.code, SETTINGS.languageCode) == 0;
  char oldCode[sizeof(SETTINGS.languageCode)];
  std::strcpy(oldCode, SETTINGS.languageCode);
  const uint8_t oldLanguage = SETTINGS.language;
  const uint64_t oldGeneration = SETTINGS.languageCacheGeneration;
  if (active) {
    std::strcpy(SETTINGS.languageCode, "EN");
    SETTINGS.language = static_cast<uint8_t>(I18N.languageFromCode("EN"));
    SETTINGS.languageCacheGeneration = 0;
    if (!SETTINGS.saveToFile()) {
      std::strcpy(SETTINGS.languageCode, oldCode);
      SETTINGS.language = oldLanguage;
      SETTINGS.languageCacheGeneration = oldGeneration;
      LOG_ERR("LANG", "Could not persist English fallback before removing %s", selectedPack.code);
      return;
    }
  }
  if (!Storage.remove(selectedPack.path)) {
    if (active) {
      std::strcpy(SETTINGS.languageCode, oldCode);
      SETTINGS.language = oldLanguage;
      SETTINGS.languageCacheGeneration = oldGeneration;
      if (!SETTINGS.saveToFile()) LOG_ERR("LANG", "Could not restore language preference after remove failure");
    }
    LOG_ERR("LANG", "Could not remove language pack %s", selectedPack.code);
    requestUpdate();
    return;
  }
  if (active) I18N.setLanguage(Language::EN);
  restartRequired = active;
  LOG_INF("LANG", "Removed SD language source %s; English remains the built-in fallback", selectedPack.code);
  catalog.reset();
  const auto result = I18N.discover(catalog);
  totalItems = static_cast<int>(catalog.count);
  selectedIndex = 0;
  if (result != language_cache::Result::Ok) LOG_ERR("LANG", "Language list refresh failed: %s", language_cache::resultName(result));
  requestUpdate();
}

void LanguageSelectActivity::onlineProgress(void* context, const uint32_t receivedBytes, const uint32_t totalBytes) {
  auto* self = static_cast<LanguageSelectActivity*>(context);
  if (!self) return;
  self->onlineReceived_ = receivedBytes;
  self->onlineTotal_ = totalBytes;
  if (self->mappedInput.isPressed(MappedInputManager::Button::Back)) self->onlineCancel_ = true;
  const unsigned long now = millis();
  if (now - self->onlineLastProgressRenderMs_ >= 350 || receivedBytes >= totalBytes) {
    self->onlineLastProgressRenderMs_ = now;
    self->requestUpdateAndWait();
  }
}

void LanguageSelectActivity::render(RenderLock&&) {
  if (onlineInstalling_) {
    renderer.clearScreen();
    const int width = renderer.getScreenWidth();
    const int height = renderer.getScreenHeight();
    const auto metrics = UITheme::getInstance().getMetrics();
    GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_LANGUAGE));
    const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
    const int centerY = (height - lineHeight) / 2;
    renderer.drawCenteredText(UI_10_FONT_ID, centerY - lineHeight, tr(STR_DOWNLOADING));
    const int barWidth = std::max(40, width - 80);
    const int barY = centerY + lineHeight;
    renderer.drawRect((width - barWidth) / 2, barY, barWidth, 12, 1, true);
    if (onlineTotal_)
      renderer.fillRect((width - barWidth) / 2 + 2, barY + 2, (barWidth - 4) * onlineReceived_ / onlineTotal_, 8);
    const auto labels = mappedInput.mapLabels(tr(STR_CANCEL), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
    renderer.displayBuffer();
    return;
  }
  if (popup_.isActive()) {
    renderer.clearScreen();
    popup_.processRender(renderer, mappedInput);
    return;
  }
  renderer.clearScreen();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();
  const auto metrics = UITheme::getInstance().getMetrics();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_LANGUAGE));
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = pageHeight - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
  const AssetCatalog::Catalog* online = installContext_ && installContext_->session
                                            ? installContext_->session->catalog()
                                            : nullptr;
  GUI.drawList(
      renderer, Rect{0, contentTop, pageWidth, contentHeight}, totalItems, selectedIndex,
      [this, online](int index) {
        if (index < localItemCount) return std::string(catalog.name(static_cast<size_t>(index)));
        const int onlineIndex = index - localItemCount;
        return online && onlineIndex >= 0 && onlineIndex < static_cast<int>(online->count)
                   ? std::string(online->entries[onlineIndex].name)
                   : std::string{};
      }, nullptr, nullptr,
      [this, online](int index) {
        if (index < localItemCount) {
          const auto row = static_cast<size_t>(index);
          if (std::strcmp(catalog.code(row), SETTINGS.languageCode) == 0) return std::string(tr(STR_SELECTED));
          return *catalog.file(row) ? std::string(tr(STR_INSTALLED)) : std::string{};
        }
        return online && online->kind == AssetCatalog::Kind::Translation ? std::string(tr(STR_DOWNLOAD))
                                                                          : std::string{};
      },
      true);
  if (restartRequired) {
    renderer.drawCenteredText(UI_10_FONT_ID, pageHeight - metrics.buttonHintsHeight / 2, tr(STR_LANGUAGE_PACK_RESTART));
  } else {
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  }
  renderer.displayBuffer();
}
