#include "PluginHubActions.h"

#include <HalStorage.h>

#include <memory>
#include <new>

namespace PluginHubOffline {
namespace {
struct BundlePaths {
  char live[BundleTransaction::kPathCapacity], stage[BundleTransaction::kPathCapacity];
  char backup[BundleTransaction::kPathCapacity], journal[BundleTransaction::kPathCapacity];
  bool resolve(const char* id) { return BundleTransaction::pathsFor(id, live, stage, backup, journal); }
};

using Files = VerifiedFileSpec[];
std::unique_ptr<Files> buildSpecs(const AuthenticatedPluginInventoryView& view) {
  auto files = std::unique_ptr<Files>(new (std::nothrow) VerifiedFileSpec[view.fileCount]);
  if (!files) return nullptr;
  for (size_t i = 0; i < view.fileCount; ++i) {
    const auto& file = view.files[i];
    files[i].name = file.name;
    files[i].bytes = file.bytes;
    std::memcpy(files[i].sha256, file.sha256, sizeof(files[i].sha256));
  }
  return files;
}
}  // namespace

PluginHubActions::PluginHubActions(HalStorage& storage, SignedPluginInventory& inventory, PluginEnableStore& enabled,
                                   const char* deviceId, const char* firmwareId)
    : storage_(storage),
      inventory_(inventory),
      enabled_(enabled),
      deviceId_(deviceId),
      firmwareId_(firmwareId),
      authorizer_(inventory, deviceId, firmwareId),
      installer_(storage, authorizer_) {}

const AuthenticatedPluginInventoryView* PluginHubActions::resolve(const char* id) {
  const AuthenticatedPluginInventoryView* view = nullptr;
  if (inventory_.resolve(id, deviceId_, firmwareId_, view) != InventoryLookup::Verified || !view ||
      !validAuthenticatedInventory(*view))
    return nullptr;
  return view;
}

bool PluginHubActions::isManaged(const char* id) const {
  BundlePaths paths;
  if (!paths.resolve(id)) return false;
  auto dir = storage_.open(paths.live);
  return dir && dir.isDirectory();
}

bool PluginHubActions::canInstall(const char* id) {
  char source[192];
  return resolve(id) &&
         installer_.resolveSourceDirectory(id, source, sizeof(source), false) == LocalSourceResult::Found;
}

bool PluginHubActions::isEnabled(const char* id) {
  const auto* view = resolve(id);
  if (!view || !enabled_.enabled(id, view->catalogSha256)) return false;
  BundlePaths paths;
  const auto files = buildSpecs(*view);
  if (!files || !paths.resolve(id)) return false;
  return PluginPackageVerifier(storage_, id, view->version, files.get(), view->fileCount).verify(paths.live);
}

LocalInstallResult PluginHubActions::install(const char* id) {
  const auto* view = resolve(id);
  if (!view) return LocalInstallResult::Unauthorized;
  char source[192];
  if (installer_.resolveSourceDirectory(id, source, sizeof(source), false) != LocalSourceResult::Found)
    return LocalInstallResult::SourceError;
  const auto files = buildSpecs(*view);
  if (!files) return LocalInstallResult::StorageError;
  // Keep these values independent of the provider view, which authorize() refreshes.
  char version[kInventoryVersionCapacity];
  std::strcpy(version, view->version);
  const size_t count = view->fileCount;
  if (!enabled_.set(id, nullptr)) return LocalInstallResult::StorageError;
  const auto result = installer_.installFromSd(source, id, version, files.get(), count);
  if (result == LocalInstallResult::InstalledOrUpdated &&
      inventory_.commitPublishedSequence() != AssetCatalog::SequenceStatus::Ok)
    return LocalInstallResult::StorageError;
  return result;
}

LocalInstallResult PluginHubActions::remove(const char* id) {
  if (!isManaged(id)) return LocalInstallResult::NotFound;
  if (!enabled_.set(id, nullptr)) return LocalInstallResult::StorageError;
  return installer_.removeManaged(id);
}

LocalInstallResult PluginHubActions::recover(const char* id) {
  const auto* view = resolve(id);
  if (!view) return installer_.recoverInterrupted(id);
  const auto files = buildSpecs(*view);
  if (!files) return LocalInstallResult::StorageError;
  char version[kInventoryVersionCapacity];
  std::strcpy(version, view->version);
  const auto result = installer_.recover(id, version, files.get(), view->fileCount);
  if (result != LocalInstallResult::InstalledOrUpdated) return result;
  return inventory_.commitPublishedSequence() == AssetCatalog::SequenceStatus::Ok ? LocalInstallResult::Recovered
                                                                                  : LocalInstallResult::StorageError;
}

LocalInstallResult PluginHubActions::setEnabled(const char* id, bool enabled, PermissionGrantV1 grant) {
  if (!isManaged(id)) return LocalInstallResult::NotFound;
  if (!enabled) return enabled_.set(id, nullptr) ? LocalInstallResult::Disabled : LocalInstallResult::StorageError;
  // Firmware has no authenticated declaration parser for companion grants.
  if (!validPermissionGrant(0, grant)) return LocalInstallResult::Unauthorized;
  const auto* view = resolve(id);
  if (!view) return LocalInstallResult::Unauthorized;
  BundlePaths paths;
  const auto files = buildSpecs(*view);
  if (!files || !paths.resolve(id)) return LocalInstallResult::StorageError;
  if (!PluginPackageVerifier(storage_, id, view->version, files.get(), view->fileCount).verify(paths.live))
    return LocalInstallResult::VerificationFailed;
  return enabled_.set(id, view->catalogSha256) ? LocalInstallResult::Enabled : LocalInstallResult::StorageError;
}

}  // namespace PluginHubOffline
