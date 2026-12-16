#include "PluginHubSettingsActivity.h"

#include <GfxRenderer.h>
#include <HalStorage.h>
#include <I18n.h>
#include <Memory.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "MappedInputManager.h"
#include "PluginHubLocalInstall.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
class DenyUncatalogued final : public PluginHubOffline::InventoryAuthorizer {
 public:
  bool authorize(const char*, const char*, const PluginHubOffline::VerifiedFileSpec*, size_t) override { return false; }
};

bool pluginIdFromJournalName(const char* name, char id[PluginHubOffline::kIdCapacity]) {
  if (!name || name[0] != '.') return false;
  constexpr char suffix[] = ".plugin-journal";
  constexpr char committed[] = ".plugin-journal.done";
  const size_t nameLength = std::strlen(name);
  size_t suffixLength = 0;
  if (nameLength > sizeof(committed) - 1 &&
      std::strcmp(name + nameLength - (sizeof(committed) - 1), committed) == 0) {
    suffixLength = sizeof(committed) - 1;
  } else if (nameLength > sizeof(suffix) - 1 &&
             std::strcmp(name + nameLength - (sizeof(suffix) - 1), suffix) == 0) {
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
  recoveryRequired_ = !recoverPendingTransactions();
  scanReport_ = PluginHubOffline::scanLocalManifests(Storage, *manifestReader_, *catalog_);
  selected_ = 0;
  requestUpdate();
}

void PluginHubSettingsActivity::onExit() {
  detailsPopup_.dismiss();
  manifestReader_.reset();
  catalog_.reset();
  Activity::onExit();
}

int PluginHubSettingsActivity::rowCount() const { return 3 + (catalog_ ? static_cast<int>(catalog_->size()) : 0); }

bool PluginHubSettingsActivity::recoverPendingTransactions() {
  if (!Storage.ready()) return true;
  auto root = Storage.open("/.crosspoint/plugins");
  if (!root || !root.isDirectory()) return true;

  DenyUncatalogued denied;
  PluginHubOffline::LocalInstallService installer(Storage, denied);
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
    const auto result = installer.recoverInterrupted(id);
    if (result != PluginHubOffline::LocalInstallResult::Recovered &&
        result != PluginHubOffline::LocalInstallResult::Removed) {
      ok = false;
    }
  }
  return root.close() && ok;
}

void PluginHubSettingsActivity::showSelectedDetails() {
  if (!catalog_ || selected_ < 3) return;
  using BundleTxn = PluginHubOffline::BundleTransaction;
  const auto* descriptor = catalog_->at(static_cast<size_t>(selected_ - 3));
  if (!descriptor) return;

  char livePath[BundleTxn::kPathCapacity];
  char stagePath[BundleTxn::kPathCapacity];
  char backupPath[BundleTxn::kPathCapacity];
  char journalPath[BundleTxn::kPathCapacity];
  const bool managedPath = BundleTxn::pathsFor(descriptor->id, livePath, stagePath, backupPath, journalPath);
  bool isManagedPackage = false;
  if (managedPath) {
    auto managedPackage = Storage.open(livePath);
    isManagedPackage = managedPackage && managedPackage.isDirectory();
  }
  if (isManagedPackage) {
    static constexpr StrId options[] = {StrId::STR_DELETE, StrId::STR_CANCEL};
    const std::string id(descriptor->id);
    detailsPopup_.show(StrId::STR_PLUGIN_HUB, options, 2, 1, [this, id](int choice) {
      if (choice != 0) return;
      DenyUncatalogued denied;
      PluginHubOffline::LocalInstallService installer(Storage, denied);
      const auto result = installer.removeManaged(id.c_str());
      if (result == PluginHubOffline::LocalInstallResult::Removed ||
          result == PluginHubOffline::LocalInstallResult::NotFound) {
        if (catalog_ && manifestReader_) {
          scanReport_ = PluginHubOffline::scanLocalManifests(Storage, *manifestReader_, *catalog_);
        }
      }
      requestUpdate();
    });
    requestUpdate();
    return;
  }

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
        if (row == 1) return std::string(tr(STR_PLUGIN_HUB_INSTALL_DISABLED));
        if (row == 2) {
          if (recoveryRequired_) return std::string(tr(STR_PLUGIN_HUB_UNVERIFIED));
          if (scanReport_.storageUnavailable) return std::string(tr(STR_PLUGIN_HUB_UNAVAILABLE));
          if (scanReport_.truncated) return std::string(tr(STR_PLUGIN_HUB_LIMIT));
          if (!catalog_ || catalog_->size() == 0) return std::string(tr(STR_PLUGIN_HUB_EMPTY));
          return std::string(tr(STR_PLUGIN_HUB_CATALOG_LOADED));
        }
        const auto* descriptor = catalog_->at(static_cast<size_t>(row - 3));
        if (!descriptor) return std::string();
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
