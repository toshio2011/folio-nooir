#include "PluginHubSettingsActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "MappedInputManager.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/PluginHubSession.h"

namespace {
using namespace PluginHubOffline;

bool pluginIdFromJournalName(const char* name, char id[PluginHubOffline::kIdCapacity]) {
  if (!name || name[0] != '.') return false;
  constexpr char suffix[] = ".plugin-journal";
  constexpr char committed[] = ".plugin-journal.done";
  const size_t nameLength = std::strlen(name);
  size_t suffixLength = 0;
  if (nameLength > sizeof(committed) - 1 && std::strcmp(name + nameLength - (sizeof(committed) - 1), committed) == 0) {
    suffixLength = sizeof(committed) - 1;
  } else if (nameLength > sizeof(suffix) - 1 && std::strcmp(name + nameLength - (sizeof(suffix) - 1), suffix) == 0) {
    suffixLength = sizeof(suffix) - 1;
  } else {
    return false;
  }
  if (nameLength <= suffixLength + 1) return false;
  const size_t idLength = nameLength - suffixLength - 1;
  if (idLength == 0 || idLength >= PluginHubOffline::kIdCapacity) return false;
  std::memcpy(id, name + 1, idLength);
  id[idLength] = '\0';
  for (size_t i = 0; i < idLength; ++i) {
    const char c = id[i];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
  }
  return true;
}
}  // namespace

PluginHubSettingsActivity::PluginHubSettingsActivity(GfxRenderer& renderer, MappedInputManager& input)
    : Activity("PluginHubSettings", renderer, input) {}

PluginHubSettingsActivity::~PluginHubSettingsActivity() = default;

void PluginHubSettingsActivity::onEnter() {
  Activity::onEnter();
  catalog_ = makeUniqueNoThrow<PluginHubOffline::Catalog>();
  manifestReader_ = makeUniqueNoThrow<PluginHubOffline::ManifestReader>("settings-catalog");
  if (!catalog_ || !manifestReader_) {
    catalog_.reset();
    manifestReader_.reset();
    finish();
    return;
  }
  plugins_ = makeUniqueNoThrow<PluginHubSession>();
  inventoryLoaded_ = plugins_ && plugins_->loadInventory();
  recoveryRequired_ = !recoverPendingTransactions();
  refreshCatalog();
  refreshOnlineRows();
  selected_ = 0;
  requestUpdate();
}

void PluginHubSettingsActivity::onExit() {
  detailsPopup_.dismiss();
  plugins_.reset();
  manifestReader_.reset();
  catalog_.reset();
  Activity::onExit();
}

int PluginHubSettingsActivity::rowCount() const {
  return 3 + (catalog_ ? static_cast<int>(catalog_->size() + onlineRows_.size()) : 0);
}

void PluginHubSettingsActivity::refreshOnlineRows() {
  onlineRows_.clear();
  if (inventoryLoaded_) {
    onlineRows_.reserve(128);
    for (size_t i = 0; i < 128; ++i) {
      char id[kInventoryIdCapacity];
      const auto* entry = plugins_->actions.onlineCandidate(i, id);
      if (!id[0]) break;
      if (entry && !catalog_->find(id)) onlineRows_.emplace_back(id);
    }
  }
  selected_ = std::min(selected_, rowCount() - 1);
}

bool PluginHubSettingsActivity::recoverPendingTransactions() {
  if (!Storage.ready()) return true;
  auto root = Storage.open("/.crosspoint/plugins");
  if (!root || !root.isDirectory()) return true;

  if (!plugins_) return false;
  bool ok = true;
  size_t visited = 0;
  while (true) {
    auto entry = root.openNextFile();
    if (!entry) break;
    if (++visited > PluginHubOffline::kMaxLocalDirectoryEntries) {
      entry.close();
      ok = false;
      break;
    }
    char name[48] = {};
    const size_t length = entry.getName(name, sizeof(name));
    const bool closed = entry.close();
    if (!closed) {
      ok = false;
      continue;
    }
    if (length == 0 || length >= sizeof(name)) continue;

    char id[PluginHubOffline::kIdCapacity] = {};
    if (!pluginIdFromJournalName(name, id)) continue;
    const auto result = plugins_->actions.recover(id);
    if (result != PluginHubOffline::LocalInstallResult::Recovered &&
        result != PluginHubOffline::LocalInstallResult::Removed) {
      ok = false;
    }
  }
  return root.close() && ok;
}

void PluginHubSettingsActivity::refreshCatalog() {
  scanReport_ = scanLocalManifests(Storage, *manifestReader_, *catalog_);
  selected_ = std::min(selected_, rowCount() - 1);
}

void PluginHubSettingsActivity::showSelectedDetails() {
  if (!catalog_ || !plugins_) return;
  if (selected_ == 1 && plugins_->configured()) {
    const auto refresh = [this] {
      status_ = StrId::STR_PLUGIN_HUB_DISCOVER;
      requestUpdateAndWait();
      inventoryLoaded_ = plugins_->discover() == InventoryLookup::Verified;
      refreshOnlineRows();
      status_ = inventoryLoaded_ ? StrId::STR_PLUGIN_HUB_SIGNED : StrId::STR_ERROR_GENERAL_FAILURE;
      requestUpdate();
    };
    if (WiFi.status() == WL_CONNECTED) {
      refresh();
    } else {
      auto wifi = makeUniqueNoThrow<WifiSelectionActivity>(renderer, mappedInput, true, false);
      if (wifi)
        startActivityForResult(std::move(wifi), [refresh](const ActivityResult& result) {
          if (!result.isCancelled) refresh();
        });
    }
    return;
  }
  if (selected_ < 3) return;
  const auto row = static_cast<size_t>(selected_ - 3);
  const auto* descriptor = catalog_->at(row);
  const auto online = row >= catalog_->size() ? row - catalog_->size() : onlineRows_.size();
  if (!descriptor && online >= onlineRows_.size()) return;
  const char* pluginId = descriptor ? descriptor->id : onlineRows_[online].c_str();
  const auto* signedEntry = plugins_->lookup(pluginId);
  const bool hasSignedEntry = signedEntry != nullptr;
  const std::string version(signedEntry ? signedEntry->version : descriptor ? descriptor->version : "");
  enum class Action { Install, Download, Remove, Enable, Disable, None };
  const std::string id(pluginId);
  auto& hub = plugins_->actions;
  const bool managed = hub.isManaged(id.c_str());
  const bool enabled = managed && hub.isEnabled(id.c_str());
  const bool canEnable = managed && !enabled && hasSignedEntry;
  std::vector<std::string> options;
  std::vector<Action> actions;
  options.reserve(8);
  actions.reserve(8);
  const auto add = [&](std::string label, Action action = Action::None) {
    options.push_back(std::move(label));
    actions.push_back(action);
  };
  add(std::string(tr(STR_PLUGIN_HUB_ID)) + ": " + id);
  add(std::string(tr(STR_PLUGIN_HUB_VERSION)) + ": " + version);
  if (hasSignedEntry && WiFi.status() == WL_CONNECTED) add(tr(STR_PLUGIN_HUB_DOWNLOAD), Action::Download);
  if (hub.canInstall(id.c_str())) add(managed ? tr(STR_UPDATE) : tr(STR_HYPHENATION_INSTALL_FROM_SD), Action::Install);
  if (managed) {
    add(tr(STR_PLUGIN_HUB_DISABLE), Action::Disable);
    if (canEnable) add(tr(STR_PLUGIN_HUB_ENABLE), Action::Enable);
    add(tr(STR_DELETE), Action::Remove);
  }
  add(tr(STR_CANCEL));
  detailsPopup_.show(StrId::STR_PLUGIN_HUB, options, options.size() - 1,
                     [this, id, actions = std::move(actions)](int choice) {
                       auto& hub = plugins_->actions;
                       LocalInstallResult result;
                       switch (actions[choice]) {
                         case Action::Install:
                           result = hub.install(id.c_str());
                           break;
                         case Action::Download:
                           status_ = StrId::STR_PLUGIN_HUB_DOWNLOAD;
                           requestUpdateAndWait();
                           result = plugins_->installOnline(id.c_str());
                           break;
                         case Action::Remove:
                           result = hub.remove(id.c_str());
                           break;
                         case Action::Enable:
                           result = hub.setEnabled(id.c_str(), true);
                           break;
                         case Action::Disable:
                           result = hub.setEnabled(id.c_str(), false);
                           break;
                         case Action::None:
                           return;
                       }
                       switch (result) {
                         case LocalInstallResult::InstalledOrUpdated:
                           status_ = StrId::STR_INSTALLED;
                           break;
                         case LocalInstallResult::Enabled:
                           status_ = StrId::STR_PLUGIN_HUB_ENABLED;
                           break;
                         case LocalInstallResult::Disabled:
                           status_ = StrId::STR_DISABLED;
                           break;
                         case LocalInstallResult::Removed:
                           status_ = StrId::STR_DONE;
                           break;
                         case LocalInstallResult::Unauthorized:
                         case LocalInstallResult::VerificationFailed:
                           status_ = StrId::STR_PLUGIN_HUB_UNVERIFIED;
                           break;
                         case LocalInstallResult::RecoveryRequired:
                           recoveryRequired_ = true;
                           [[fallthrough]];
                         default:
                           status_ = StrId::STR_ERROR_GENERAL_FAILURE;
                           break;
                       }
                       refreshCatalog();
                       refreshOnlineRows();
                       showStatus_ = true;
                       requestUpdate();
                     });
  requestUpdate();
}

void PluginHubSettingsActivity::loop() {
  if (detailsPopup_.isActive()) {
    detailsPopup_.handleInput(mappedInput, [this] { requestUpdate(); });
    if (showStatus_) {
      showStatus_ = false;
      const StrId message[] = {status_};
      detailsPopup_.show(StrId::STR_PLUGIN_HUB, message, 1, 0, [](int) {});
    }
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
        if (row == 0) return std::string(I18N.get(status_));
        if (row == 1)
          return std::string(plugins_ && plugins_->configured() ? tr(STR_PLUGIN_HUB_DISCOVER)
                                                                : tr(STR_PLUGIN_HUB_INSTALL_DISABLED));
        if (row == 2) {
          if (recoveryRequired_) return std::string(tr(STR_PLUGIN_HUB_UNVERIFIED));
          if (scanReport_.storageUnavailable) return std::string(tr(STR_PLUGIN_HUB_UNAVAILABLE));
          if (scanReport_.truncated) return std::string(tr(STR_PLUGIN_HUB_LIMIT));
          if (rowCount() == 3) return std::string(tr(STR_PLUGIN_HUB_EMPTY));
          return std::string(tr(STR_PLUGIN_HUB_CATALOG_LOADED));
        }
        const auto* descriptor = catalog_->at(static_cast<size_t>(row - 3));
        if (!descriptor) {
          const auto index = static_cast<size_t>(row - 3) - catalog_->size();
          return index < onlineRows_.size() ? onlineRows_[index] : std::string();
        }
        std::string label(descriptor->name);
        label += "  ";
        label += descriptor->version;
        label += "  [";
        label += tr(STR_PLUGIN_HUB_UNVERIFIED);
        label += "]";
        return label;
      },
      nullptr, nullptr, nullptr, true);

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), tr(STR_DIR_UP), tr(STR_DIR_DOWN));
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
