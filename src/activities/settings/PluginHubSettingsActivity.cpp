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
#include "PluginHubActions.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <Preferences.h>
#endif
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
using namespace PluginHubOffline;

// Production enrollment supplies this tuple together. SD content never supplies trust roots.
constexpr AssetCatalog::TrustAnchor kPluginTrust{};
constexpr const char* kCatalogUrl = nullptr;
constexpr const char* kPackageBaseUrl = nullptr;
constexpr const char* kDeviceId = nullptr;
constexpr const char* kFirmwareId = nullptr;

class EnableStore final : public PluginEnableStore {
 public:
  bool enabled(const char* id, const uint8_t* digest) override {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    Preferences preferences;
    if (!preferences.begin("nooir_pluggrant", true)) return false;
    char key[15];
    recordKey(id, key);
    Record record{};
    return preferences.getBytes(key, &record, sizeof(record)) == sizeof(record) &&
           std::strncmp(record.id, id, sizeof(record.id)) == 0 &&
           std::memcmp(record.digest, digest, sizeof(record.digest)) == 0 && record.enabled == 1;
#else
    (void)id;
    (void)digest;
    return false;
#endif
  }

  bool set(const char* id, const uint8_t* digest) override {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    Preferences preferences;
    if (!preferences.begin("nooir_pluggrant", false)) return false;
    char key[15];
    recordKey(id, key);
    Record record{};
    std::strcpy(record.id, id);
    if (digest) {
      std::memcpy(record.digest, digest, sizeof(record.digest));
      record.enabled = 1;
    }
    return preferences.putBytes(key, &record, sizeof(record)) == sizeof(record);
#else
    (void)id;
    return digest == nullptr;
#endif
  }

 private:
  struct Record {
    char id[kIdCapacity];
    uint8_t digest[32];
    uint8_t enabled;
  };

  static void recordKey(const char* id, char (&key)[15]) {
    // Preferences keys are limited to 15 characters. The full ID in the
    // record ensures a collision cannot transfer consent to another package.
    uint64_t hash = UINT64_C(14695981039346656037);
    for (; *id; ++id) hash = (hash ^ static_cast<unsigned char>(*id)) * UINT64_C(1099511628211);
    std::snprintf(key, sizeof(key), "%014llx", static_cast<unsigned long long>(hash & UINT64_C(0xffffffffffffff)));
  }
};

std::unique_ptr<const char[]> readInventoryFile(const char* path, size_t maximum, size_t& size) {
  size = 0;
  auto file = Storage.open(path);
  if (!file || file.isDirectory()) return nullptr;
  const auto length = file.fileSize64();
  if (!length || length > maximum) return nullptr;
  std::unique_ptr<char[]> buffer(new (std::nothrow) char[length]);
  if (!buffer) return nullptr;
  size_t received = 0;
  while (received < length) {
    const int chunk = file.read(buffer.get() + received, std::min<size_t>(1024, length - received));
    if (chunk <= 0) return nullptr;
    received += chunk;
  }
  if (file.hasError() || !file.close()) return nullptr;
  size = received;
  return buffer;
}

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

struct PluginHubSettingsActivity::InstalledPlugins {
  AssetCatalog::PreferencesSequenceBackend backend{AssetCatalog::PreferencesSequenceBackend::Scope::Plugins};
  AssetCatalog::SequenceStore sequences{backend};
  SignedPluginInventory inventory{kPluginTrust, AssetCatalog::Channel::Rc, sequences, kCatalogUrl, kPackageBaseUrl};
  EnableStore enabled;
  PluginHubActions actions{Storage, inventory, enabled, kDeviceId, kFirmwareId};

  bool loadInventory() {
    if (!kPluginTrust.keyId || !kCatalogUrl || !kPackageBaseUrl || !kDeviceId || !kFirmwareId) return false;
    size_t size, envelopeSize;
    auto payload = readInventoryFile("/plugins/inventory.json", AssetCatalog::MAX_SIGNED_PAYLOAD_BYTES, size);
    const auto envelope = readInventoryFile("/plugins/inventory.envelope.json", 1024, envelopeSize);
    return payload && envelope &&
           inventory.load(std::move(payload), size, {envelope.get(), envelopeSize}, kCatalogUrl) ==
               InventoryLookup::Verified;
  }
};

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
  plugins_ = makeUniqueNoThrow<InstalledPlugins>();
  inventoryLoaded_ = plugins_ && plugins_->loadInventory();
  recoveryRequired_ = !recoverPendingTransactions();
  refreshCatalog();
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

int PluginHubSettingsActivity::rowCount() const { return 3 + (catalog_ ? static_cast<int>(catalog_->size()) : 0); }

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
  if (!catalog_ || !plugins_ || selected_ < 3) return;
  const auto* descriptor = catalog_->at(static_cast<size_t>(selected_ - 3));
  if (!descriptor) return;
  enum class Action { Install, Remove, Enable, Disable, None };
  const std::string id(descriptor->id);
  auto& hub = plugins_->actions;
  const bool managed = hub.isManaged(id.c_str());
  const bool enabled = managed && hub.isEnabled(id.c_str());
  const bool canEnable = managed && !enabled && inventoryLoaded_;
  std::vector<std::string> options;
  std::vector<Action> actions;
  options.reserve(7);
  actions.reserve(7);
  const auto add = [&](std::string label, Action action = Action::None) {
    options.push_back(std::move(label));
    actions.push_back(action);
  };
  add(std::string(tr(STR_PLUGIN_HUB_ID)) + ": " + id);
  add(std::string(tr(STR_PLUGIN_HUB_VERSION)) + ": " + descriptor->version);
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
          return std::string(inventoryLoaded_ ? tr(STR_PLUGIN_HUB_SIGNED) : tr(STR_PLUGIN_HUB_INSTALL_DISABLED));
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
