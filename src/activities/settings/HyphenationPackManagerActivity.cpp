#include "HyphenationPackManagerActivity.h"

#include <Epub/hyphenation/LanguageRegistry.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "AuthenticatedResourceInstall.h"
#include "CrossPointState.h"
#include "HyphenationPackStore.h"
#include "I18nKeys.h"
#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "components/UITheme.h"
#include "fontIds.h"

HyphenationPackManagerActivity::HyphenationPackManagerActivity(
    GfxRenderer& renderer, MappedInputManager& input, VerifiedResourceInstall::Context* installContext)
    : Activity("HyphenationPackManager", renderer, input), installContext_(installContext) {}

void HyphenationPackManagerActivity::onEnter() {
  Activity::onEnter();
  catalog_ = makeUniqueNoThrow<Catalog>();
  if (!catalog_) {
    LOG_ERR("HYPH", "OOM: local pack catalog");
    finish();
    return;
  }
  rebuildCatalog();
  requestUpdate();
}

void HyphenationPackManagerActivity::onExit() {
  popup_.clear();
  catalog_.reset();
  Activity::onExit();
}

void HyphenationPackManagerActivity::rebuildCatalog() {
  if (!catalog_) return;
  catalog_->count = 0;
  const auto append = [this](const char* code, const char* status, const bool builtIn, const bool installed,
                             const bool hasSource) {
    if (catalog_->count >= MAX_ROWS || !code || std::strlen(code) != 2) return;
    Row& row = catalog_->rows[catalog_->count++];
    row.code[0] = code[0];
    row.code[1] = code[1];
    row.code[2] = '\0';
    row.builtIn = builtIn;
    row.installed = installed;
    row.hasSource = hasSource;
    char upperCode[3] = {static_cast<char>(code[0] - 'a' + 'A'), static_cast<char>(code[1] - 'a' + 'A'), '\0'};
    const Language language = I18n::languageFromCode(upperCode);
    const char* name = I18N.getLanguageName(language);
    if (language == Language::EN && std::strcmp(code, "en") != 0)
      std::snprintf(row.label, sizeof(row.label), "%s: %s", code, status);
    else
      std::snprintf(row.label, sizeof(row.label), "%s (%s): %s", name, code, status);
  };

  HyphenationPackStore::LocalPack local[MAX_LOCAL_PACKS] = {};
  const size_t count = HyphenationPackStore::listLocalPacks(local, MAX_LOCAL_PACKS);

  const auto languages = getLanguageEntries();
  for (size_t i = 0; i < languages.size && catalog_->count < MAX_ROWS; ++i) {
    const auto& entry = languages.data[i];
    if (entry.hyphenator) {
      append(entry.primaryTag, tr(STR_HYPHENATION_BUILT_IN), true, true, false);
      continue;
    }
    const auto found = std::find_if(local, local + count,
                                    [&entry](const HyphenationPackStore::LocalPack& pack) {
                                      return !std::strcmp(pack.code, entry.primaryTag);
                                    });
    const bool installed = found != local + count && found->installed;
    const bool hasSource = found != local + count && found->hasSource;
    const char* status = installed ? tr(STR_INSTALLED)
                          : hasSource ? tr(STR_HYPHENATION_INSTALL_FROM_SD)
                                      : tr(STR_HYPHENATION_RESOURCE_NOT_INSTALLED);
    append(entry.primaryTag, status, false, installed, hasSource);
  }

  for (size_t i = 0; i < count && catalog_->count < MAX_ROWS; ++i) {
    const auto* known = findLanguageEntry(local[i].code);
    const bool alreadyListed = std::any_of(languages.begin(), languages.end(), [&local, i](const auto& entry) {
      return !std::strcmp(entry.primaryTag, local[i].code);
    });
    if (alreadyListed || (known && known->hyphenator)) continue;
    const bool duplicate = std::any_of(catalog_->rows, catalog_->rows + catalog_->count,
                                       [&local, i](const Row& row) { return !std::strcmp(row.code, local[i].code); });
    if (duplicate) continue;
    append(local[i].code, local[i].installed ? tr(STR_INSTALLED) : tr(STR_HYPHENATION_INSTALL_FROM_SD), false,
           local[i].installed, local[i].hasSource);
  }
  const AssetCatalog::Catalog* online = installContext_ && installContext_->session
                                            ? installContext_->session->catalog()
                                            : nullptr;
  if (online && online->kind == AssetCatalog::Kind::Hyphenation) {
    for (size_t rowIndex = 0; rowIndex < catalog_->count; ++rowIndex) {
      Row& row = catalog_->rows[rowIndex];
      row.onlineAvailable = std::any_of(online->entries, online->entries + online->count,
                                        [&row](const AssetCatalog::Entry& entry) {
                                          return std::strcmp(entry.code, row.code) == 0;
                                        });
    }
  }
  if (selected_ < 0 || size_t(selected_) >= catalog_->count) selected_ = 0;
}

const HyphenationPackManagerActivity::Row* HyphenationPackManagerActivity::selectedRow() const {
  if (!catalog_ || selected_ < 0 || size_t(selected_) >= catalog_->count) return nullptr;
  return &catalog_->rows[selected_];
}

void HyphenationPackManagerActivity::selectRow() {
  const Row* row = selectedRow();
  if (!row || row->builtIn) return;
  if (!row->installed) {
    if (row->hasSource) apply(false);
    else if (row->onlineAvailable && installContext_) apply(false, true);
    else showMissingPack();
    return;
  }

  if (row->onlineAvailable) {
    if (row->hasSource) {
      const StrId options[] = {StrId::STR_DOWNLOAD, StrId::STR_UPDATE, StrId::STR_DELETE, StrId::STR_CANCEL};
      popup_.show(StrId::STR_HYPHENATION_PACKS, options, 4, 3, [this](int index) {
        pending_ = index == 0 ? Pending::InstallOnline
                   : index == 1 ? Pending::Install
                   : index == 2 ? Pending::Remove
                                : Pending::None;
      });
    } else {
      const StrId options[] = {StrId::STR_DOWNLOAD, StrId::STR_DELETE, StrId::STR_CANCEL};
      popup_.show(StrId::STR_HYPHENATION_PACKS, options, 3, 2, [this](int index) {
        pending_ = index == 0 ? Pending::InstallOnline : index == 1 ? Pending::Remove : Pending::None;
      });
    }
  } else if (row->hasSource) {
    const StrId options[] = {StrId::STR_UPDATE, StrId::STR_DELETE, StrId::STR_CANCEL};
    popup_.show(StrId::STR_HYPHENATION_PACKS, options, 3, 2, [this](int index) {
      pending_ = index == 0 ? Pending::Install : index == 1 ? Pending::Remove : Pending::None;
    });
  } else {
    const StrId options[] = {StrId::STR_DELETE, StrId::STR_CANCEL};
    popup_.show(StrId::STR_HYPHENATION_PACKS, options, 2, 1, [this](int index) {
      if (index == 0) pending_ = Pending::Remove;
    });
  }
  requestUpdate();
}

void HyphenationPackManagerActivity::apply(const bool remove, const bool online) {
  const Row* row = selectedRow();
  if (!row || row->builtIn) return;
  const char code[3] = {row->code[0], row->code[1], '\0'};
  popup_.clear();
  {
    RenderLock lock(*this);
    GUI.drawPopup(renderer, tr(STR_LOADING), true);
    renderer.displayBuffer();
  }
  if (!APP_STATE.saveToFile()) {
    LOG_ERR("HYPH", "Could not save state before changing pack %s", code);
    showError();
    return;
  }
  if (online) {
    if (!installContext_ || !installContext_->session) {
      showError();
      return;
    }
    onlineInstalling_ = true;
    onlineCancel_ = false;
    onlineReceived_ = onlineTotal_ = 0;
    const auto previousCancel = installContext_->cancel;
    const auto previousProgress = installContext_->progress;
    void* const previousProgressContext = installContext_->progressContext;
    installContext_->cancel = &onlineCancel_;
    installContext_->progress = &HyphenationPackManagerActivity::onlineProgress;
    installContext_->progressContext = this;
    const char* const previousSelectedId = installContext_->selectedId;
    installContext_->selectedId = code;
    const auto status = VerifiedResourceInstall::publishVerifiedSelection(*installContext_->session, *installContext_);
    installContext_->selectedId = previousSelectedId;
    installContext_->cancel = previousCancel;
    installContext_->progress = previousProgress;
    installContext_->progressContext = previousProgressContext;
    onlineInstalling_ = false;
    if (status == AssetCatalog::SequenceStatus::Ok) {
      silentRestart();
      return;
    }
    LOG_ERR("HYPH", "Authenticated install failed for %s", code);
    if (onlineCancel_) {
      const StrId options[] = {StrId::STR_CONFIRM};
      popup_.show(StrId::STR_CANCEL, options, 1, 0, [this](int) { pending_ = Pending::List; });
      requestUpdate();
    } else {
      showError();
    }
    return;
  }
  const auto result = remove ? HyphenationPackStore::remove(code) : HyphenationPackStore::install(code);
  if (result == hyphenation_pack::Result::Ok) {
    // The active mapped bank stays pinned until restart; never invalidate reader pointers in place.
    silentRestart();
    return;
  }
  if (result == hyphenation_pack::Result::Unchanged) {
    rebuildCatalog();
    requestUpdate();
    return;
  }
  LOG_ERR("HYPH", "Pack operation failed for %s: %s", code, hyphenation_pack::resultName(result));
  showError();
}

void HyphenationPackManagerActivity::showError() {
  const StrId options[] = {StrId::STR_CONFIRM};
  popup_.show(StrId::STR_UPDATE_FAILED, options, 1, 0, [this](int) { pending_ = Pending::List; });
  requestUpdate();
}

void HyphenationPackManagerActivity::showMissingPack() {
  const StrId options[] = {StrId::STR_CONFIRM};
  popup_.show(StrId::STR_HYPHENATION_PACK_REQUIRED, options, 1, 0,
              [this](int) { pending_ = Pending::List; });
  requestUpdate();
}

void HyphenationPackManagerActivity::loop() {
  const Pending pending = pending_;
  pending_ = Pending::None;
  switch (pending) {
    case Pending::List:
      rebuildCatalog();
      requestUpdate();
      return;
    case Pending::Select:
      selectRow();
      return;
    case Pending::Install:
      apply(false);
      return;
    case Pending::InstallOnline:
      apply(false, true);
      return;
    case Pending::Remove:
      apply(true);
      return;
    case Pending::None:
      break;
  }
  if (popup_.isActive()) {
    popup_.handleInput(mappedInput, [this] { requestUpdate(); });
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
    finish();
    return;
  }
  if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
    selectRow();
    return;
  }
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = renderer.getScreenHeight() - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
  switch (handleListTouch(selected_, catalog_ ? static_cast<int>(catalog_->count) : 0, contentTop, contentHeight, false)) {
    case ListTouchResult::Activated:
      selectRow();
      return;
    case ListTouchResult::Consumed:
      return;
    case ListTouchResult::None:
      break;
  }
  const int total = catalog_ ? static_cast<int>(catalog_->count) : 0;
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
  buttonNavigator_.onNextContinuous([this, pageItems, total] {
    selected_ = ButtonNavigator::nextPageIndex(selected_, total, pageItems);
    requestUpdate();
  });
  buttonNavigator_.onPreviousContinuous([this, pageItems, total] {
    selected_ = ButtonNavigator::previousPageIndex(selected_, total, pageItems);
    requestUpdate();
  });
}

void HyphenationPackManagerActivity::onlineProgress(void* context, const uint32_t receivedBytes,
                                                    const uint32_t totalBytes) {
  auto* self = static_cast<HyphenationPackManagerActivity*>(context);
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

void HyphenationPackManagerActivity::render(RenderLock&&) {
  if (onlineInstalling_) {
    renderer.clearScreen();
    const auto& metrics = UITheme::getInstance().getMetrics();
    const int width = renderer.getScreenWidth();
    const int height = renderer.getScreenHeight();
    GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_HYPHENATION_PACKS));
    const int lineHeight = renderer.getLineHeight(UI_10_FONT_ID);
    const int centerY = (height - lineHeight) / 2;
    renderer.drawCenteredText(UI_10_FONT_ID, centerY - lineHeight, tr(STR_DOWNLOADING));
    const int barWidth = std::max(40, width - 80);
    const int barY = centerY + lineHeight;
    renderer.drawRect((width - barWidth) / 2, barY, barWidth, 12, 1, true);
    if (onlineTotal_)
      renderer.fillRect((width - barWidth) / 2 + 2, barY + 2,
                        (barWidth - 4) * onlineReceived_ / onlineTotal_, 8);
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
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_HYPHENATION_PACKS));
  const int contentTop = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = height - contentTop - metrics.buttonHintsHeight - metrics.verticalSpacing;
  const size_t count = catalog_ ? catalog_->count : 0;
  GUI.drawList(renderer, Rect{0, contentTop, width, contentHeight}, static_cast<int>(count), selected_,
               [this](int index) { return catalog_->rows[index].label; }, nullptr, nullptr, nullptr, true);
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
