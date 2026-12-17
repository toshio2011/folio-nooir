#include "PluginHubLocalInstall.h"

#include <HalStorage.h>

#include <cstdio>
#include <cstring>

#include "PluginHubManifestReader.h"

namespace PluginHubOffline {

bool AuthenticatedInventoryAuthorizer::authorize(const char* id, const char* version, const VerifiedFileSpec* files,
                                                 const size_t count) {
  if (!deviceId_ || !firmwareId_) return false;
  const AuthenticatedPluginInventoryView* inventory = nullptr;
  if (provider_.resolve(id, deviceId_, firmwareId_, inventory) != InventoryLookup::Verified || !inventory) return false;
  return matchesInstallRequest(*inventory, id, version, files, count);
}

namespace {
constexpr uint64_t kMaxPackageBytes = PluginPackageVerifier::kMaxPackageBytes;

bool sameFatName(const char* left, const char* right) {
  if (!left || !right) return false;
  size_t i = 0;
  while (left[i] && right[i]) {
    char a = left[i], b = right[i];
    if (a >= 'A' && a <= 'Z') a = static_cast<char>(a + ('a' - 'A'));
    if (b >= 'A' && b <= 'Z') b = static_cast<char>(b + ('a' - 'A'));
    if (a != b) return false;
    ++i;
  }
  return left[i] == right[i];
}

bool validFlatName(const char* name) {
  if (!name || !*name || name[0] == '.') return false;
  size_t length = 0;
  for (; name[length]; ++length) {
    const char c = name[length];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
          c == '.'))
      return false;
    if (length >= PluginPackageVerifier::kMaxNameBytes) return false;
  }
  return name[length - 1] != '.';
}

bool safeId(const char* id) {
  char live[BundleTransaction::kPathCapacity], stage[BundleTransaction::kPathCapacity];
  char backup[BundleTransaction::kPathCapacity], journal[BundleTransaction::kPathCapacity];
  return BundleTransaction::pathsFor(id, live, stage, backup, journal);
}
}  // namespace

LocalSourceResult LocalInstallService::resolveSourceDirectory(const char* id, char* output, const size_t outputCapacity,
                                                              bool includeManaged) const {
  if (!output || outputCapacity == 0) return LocalSourceResult::PathTooLong;
  output[0] = '\0';
  if (!safeId(id)) return LocalSourceResult::InvalidId;
  if (!storage_.ready()) return LocalSourceResult::StorageUnavailable;
  const size_t minimumPathBytes = sizeof("/plugins/") - 1 + std::strlen(id) + 1;
  if (outputCapacity < minimumPathBytes) return LocalSourceResult::PathTooLong;

  // Keep explicit import folders ahead of legacy visible roots. Never recurse:
  // package IDs are bounded direct-child names and cannot introduce separators.
  static constexpr const char* roots[] = {"/plugins/import", "/.plugins/import", "/plugins", "/.plugins",
                                          "/.crosspoint/plugins"};
  char path[192];
  char marker[224];
  char manifestPath[224];
  bool sawIncompleteSource = false;
  for (const char* root : roots) {
    if (!includeManaged && std::strcmp(root, "/.crosspoint/plugins") == 0) continue;
    const int pathLength = std::snprintf(path, sizeof(path), "%s/%s", root, id);
    if (pathLength <= 0 || static_cast<size_t>(pathLength) >= sizeof(path)) return LocalSourceResult::PathTooLong;
    if (!storage_.exists(path)) continue;

    HalFile directory = storage_.open(path);
    if (!directory) return LocalSourceResult::SourceError;
    if (!directory.isDirectory()) {
      if (!directory.close()) return LocalSourceResult::SourceError;
      continue;
    }
    if (!directory.close()) return LocalSourceResult::SourceError;

    int length = std::snprintf(marker, sizeof(marker), "%s/.installing", path);
    if (length <= 0 || static_cast<size_t>(length) >= sizeof(marker)) return LocalSourceResult::PathTooLong;
    if (storage_.exists(marker)) return LocalSourceResult::Busy;

    if (includeManaged) {
      length = std::snprintf(manifestPath, sizeof(manifestPath), "%s/manifest.json", path);
      if (length <= 0 || static_cast<size_t>(length) >= sizeof(manifestPath)) return LocalSourceResult::PathTooLong;
      HalFile manifest = storage_.open(manifestPath);
      if (!manifest || manifest.isDirectory() || manifest.fileSize64() == 0 ||
          manifest.fileSize64() > ManifestReader::kMaxManifestBytes) {
        if (manifest && !manifest.close()) return LocalSourceResult::SourceError;
        sawIncompleteSource = true;
        continue;
      }
      if (!manifest.close()) return LocalSourceResult::SourceError;
    }
    // Import-only callers rely on the authenticated verifier to check the
    // runtime surface, which can be a script without a manifest.

    const size_t required = static_cast<size_t>(pathLength) + 1;
    if (required > outputCapacity) return LocalSourceResult::PathTooLong;
    std::memcpy(output, path, required);
    return LocalSourceResult::Found;
  }
  return sawIncompleteSource ? LocalSourceResult::SourceError : LocalSourceResult::NotFound;
}

bool LocalInstallService::validSourcePath(const char* path, const char* id) {
  if (!path || !id || !safeId(id) || std::strlen(path) >= 192) return false;
  static constexpr const char* roots[] = {"/plugins/", "/.plugins/", "/plugins/import/", "/.plugins/import/",
                                          "/.crosspoint/plugins/"};
  for (const char* root : roots) {
    const size_t rootLength = std::strlen(root);
    if (std::strncmp(path, root, rootLength) != 0) continue;
    const char* leaf = path + rootLength;
    if (std::strcmp(leaf, id) == 0) return true;
  }
  return false;
}

LocalInstallService::CopyResult LocalInstallService::copyInventory(const char* sourceDirectory,
                                                                   const char* stageDirectory,
                                                                   const VerifiedFileSpec* files, const size_t count,
                                                                   bool* cancel) {
  if (!files || count == 0 || count > PluginPackageVerifier::kMaxFiles) return CopyResult::InvalidInput;
  if (cancel && *cancel) return CopyResult::Canceled;
  auto source = storage_.open(sourceDirectory);
  if (!source || !source.isDirectory()) return CopyResult::SourceError;

  // Verify that the folder contains exactly the externally inventoried flat
  // files. A fixed bitset bounds memory even for the 64-file package ceiling.
  uint64_t seen = 0;
  size_t entries = 0;
  char name[PluginPackageVerifier::kMaxNameBytes + 1];
  while (true) {
    auto item = source.openNextFile();
    if (!item) break;
    const size_t nameLength = item.getName(name, sizeof(name));
    const bool isDirectory = item.isDirectory();
    const bool closeOk = item.close();
    if (!closeOk || isDirectory || nameLength == 0 || nameLength >= sizeof(name) || !validFlatName(name)) {
      source.close();
      return CopyResult::SourceError;
    }
    size_t match = count;
    for (size_t i = 0; i < count; ++i) {
      if (sameFatName(files[i].name, name)) {
        match = i;
        break;
      }
    }
    if (match == count || (seen & (uint64_t{1} << match)) != 0) {
      source.close();
      return CopyResult::SourceError;
    }
    seen |= uint64_t{1} << match;
    ++entries;
    if (entries > count) {
      source.close();
      return CopyResult::SourceError;
    }
  }
  if (source.hasError()) {
    source.close();
    return CopyResult::SourceError;
  }
  const bool sourceClosed = source.close();
  const uint64_t expectedMask = count == 64 ? UINT64_MAX : ((uint64_t{1} << count) - 1);
  if (!sourceClosed || entries != count || seen != expectedMask) return CopyResult::SourceError;

  uint64_t totalBytes = 0;
  uint8_t buffer[512];
  for (size_t i = 0; i < count; ++i) {
    if (cancel && *cancel) return CopyResult::Canceled;
    const auto& spec = files[i];
    if (!validFlatName(spec.name) || spec.bytes == 0 || totalBytes > kMaxPackageBytes - spec.bytes)
      return CopyResult::InvalidInput;
    totalBytes += spec.bytes;

    char sourcePath[256], destinationPath[256];
    const int sourceLength = std::snprintf(sourcePath, sizeof(sourcePath), "%s/%s", sourceDirectory, spec.name);
    const int destinationLength =
        std::snprintf(destinationPath, sizeof(destinationPath), "%s/%s", stageDirectory, spec.name);
    if (sourceLength <= 0 || static_cast<size_t>(sourceLength) >= sizeof(sourcePath) || destinationLength <= 0 ||
        static_cast<size_t>(destinationLength) >= sizeof(destinationPath))
      return CopyResult::InvalidInput;

    HalFile input, output;
    if (!storage_.openFileForRead("PLG", sourcePath, input)) return CopyResult::SourceError;
    if (input.isDirectory() || input.fileSize64() != spec.bytes) {
      input.close();
      return CopyResult::SourceError;
    }
    if (!storage_.openFileForWrite("PLG", destinationPath, output)) {
      input.close();
      return CopyResult::StorageError;
    }
    uint64_t remaining = spec.bytes;
    bool ok = true;
    while (remaining) {
      if (cancel && *cancel) {
        ok = false;
        break;
      }
      const size_t wanted = remaining < sizeof(buffer) ? static_cast<size_t>(remaining) : sizeof(buffer);
      const int read = input.read(buffer, wanted);
      if (read <= 0 || static_cast<size_t>(read) > wanted) {
        ok = false;
        break;
      }
      const size_t readBytes = static_cast<size_t>(read);
      if (output.write(buffer, readBytes) != readBytes) {
        ok = false;
        break;
      }
      remaining -= readBytes;
    }
    if (input.hasError() || input.fileSize64() != spec.bytes || !output.sync()) ok = false;
    const bool inputClosed = input.close();
    const bool outputClosed = output.close();
    if (!ok || !inputClosed || !outputClosed) {
      return cancel && *cancel ? CopyResult::Canceled : CopyResult::StorageError;
    }
  }
  return CopyResult::OK;
}

bool LocalInstallService::cleanupStage(PluginBundleHalStorage& bundleStorage, const char* stagePath) {
  const BundleEntry entry = bundleStorage.inspect(stagePath);
  if (entry == BundleEntry::Missing) return true;
  return entry == BundleEntry::Directory && bundleStorage.removeDirectory(stagePath);
}

LocalInstallResult LocalInstallService::mapTransaction(const BundleResult result) const {
  switch (result) {
    case BundleResult::Ok:
      return LocalInstallResult::InstalledOrUpdated;
    case BundleResult::Removed:
      return LocalInstallResult::Removed;
    case BundleResult::NothingToRecover:
      return LocalInstallResult::Recovered;
    case BundleResult::InvalidId:
      return LocalInstallResult::InvalidInput;
    case BundleResult::VerificationFailed:
      return LocalInstallResult::VerificationFailed;
    case BundleResult::StorageError:
      return LocalInstallResult::StorageError;
    case BundleResult::RecoveryRequired:
    case BundleResult::RolledBack:
      return LocalInstallResult::RecoveryRequired;
  }
  return LocalInstallResult::StorageError;
}

LocalInstallResult LocalInstallService::installFromSd(const char* sourceDirectory, const char* id, const char* version,
                                                      const VerifiedFileSpec* files, const size_t count, bool* cancel) {
  if (cancel && *cancel) return LocalInstallResult::Canceled;
  if (!validSourcePath(sourceDirectory, id)) return LocalInstallResult::InvalidInput;
  return installVerified(
      id, version, files, count,
      [&](const char* stage) {
        switch (copyInventory(sourceDirectory, stage, files, count, cancel)) {
          case CopyResult::OK:
            return LocalInstallResult::InstalledOrUpdated;
          case CopyResult::Canceled:
            return LocalInstallResult::Canceled;
          case CopyResult::InvalidInput:
            return LocalInstallResult::InvalidInput;
          case CopyResult::SourceError:
            return LocalInstallResult::SourceError;
          case CopyResult::StorageError:
            return LocalInstallResult::StorageError;
        }
        return LocalInstallResult::StorageError;
      },
      cancel);
}

LocalInstallResult LocalInstallService::installVerified(const char* id, const char* version,
                                                        const VerifiedFileSpec* files, size_t count,
                                                        const StageWriter& write, bool* cancel) {
  if (cancel && *cancel) return LocalInstallResult::Canceled;
  if (!safeId(id) || !version || !files || !count || count > PluginPackageVerifier::kMaxFiles || !write)
    return LocalInstallResult::InvalidInput;
  PluginPackageVerifier verifier(storage_, id, version, files, count);
  if (!verifier.valid()) return LocalInstallResult::VerificationFailed;
  if (!authorizer_.authorize(id, version, files, count)) return LocalInstallResult::Unauthorized;

  PluginBundleHalStorage bundleStorage(storage_, id);
  if (!bundleStorage.valid()) return LocalInstallResult::InvalidInput;
  BundleTransaction transaction(bundleStorage);
  char live[BundleTransaction::kPathCapacity], stage[BundleTransaction::kPathCapacity];
  char backup[BundleTransaction::kPathCapacity], journal[BundleTransaction::kPathCapacity];
  if (!BundleTransaction::pathsFor(id, live, stage, backup, journal)) return LocalInstallResult::InvalidInput;

  if (!storage_.ensureDirectoryExists("/.crosspoint/plugins")) return LocalInstallResult::StorageError;
  const BundleResult recovery = transaction.recover(id, &PluginPackageVerifier::callback, &verifier);
  if (recovery != BundleResult::NothingToRecover && recovery != BundleResult::Ok) return mapTransaction(recovery);
  if (!cleanupStage(bundleStorage, stage)) return LocalInstallResult::StorageError;
  if (!storage_.mkdir(stage, false)) return LocalInstallResult::StorageError;

  const auto staged = write(stage);
  if (staged != LocalInstallResult::InstalledOrUpdated)
    return cleanupStage(bundleStorage, stage) ? staged : LocalInstallResult::StorageError;

  if (cancel && *cancel) {
    return cleanupStage(bundleStorage, stage) ? LocalInstallResult::Canceled : LocalInstallResult::StorageError;
  }
  if (!verifier.verify(stage)) {
    return cleanupStage(bundleStorage, stage) ? LocalInstallResult::VerificationFailed
                                              : LocalInstallResult::StorageError;
  }
  return mapTransaction(transaction.publish(id, &PluginPackageVerifier::callback, &verifier));
}

LocalInstallResult LocalInstallService::removeManaged(const char* id) {
  if (!safeId(id)) return LocalInstallResult::InvalidInput;
  PluginBundleHalStorage bundleStorage(storage_, id);
  if (!bundleStorage.valid()) return LocalInstallResult::InvalidInput;
  BundleTransaction transaction(bundleStorage);
  const BundleResult result = transaction.remove(id);
  return result == BundleResult::NothingToRecover ? LocalInstallResult::NotFound : mapTransaction(result);
}

LocalInstallResult LocalInstallService::recoverInterrupted(const char* id) {
  if (!safeId(id)) return LocalInstallResult::InvalidInput;
  if (!storage_.ensureDirectoryExists("/.crosspoint/plugins")) return LocalInstallResult::StorageError;

  PluginBundleHalStorage bundleStorage(storage_, id);
  if (!bundleStorage.valid()) return LocalInstallResult::InvalidInput;
  BundleTransaction transaction(bundleStorage);
  char live[BundleTransaction::kPathCapacity], stage[BundleTransaction::kPathCapacity];
  char backup[BundleTransaction::kPathCapacity], journal[BundleTransaction::kPathCapacity];
  if (!BundleTransaction::pathsFor(id, live, stage, backup, journal)) return LocalInstallResult::InvalidInput;

  const BundleResult result = transaction.recover(id, nullptr, nullptr);
  if (result == BundleResult::RolledBack || result == BundleResult::NothingToRecover) {
    return cleanupStage(bundleStorage, stage) ? LocalInstallResult::Recovered : LocalInstallResult::StorageError;
  }
  return mapTransaction(result);
}

LocalInstallResult LocalInstallService::recover(const char* id, const char* version, const VerifiedFileSpec* files,
                                                const size_t count) {
  if (!safeId(id) || !version || !files || count == 0 || count > PluginPackageVerifier::kMaxFiles)
    return LocalInstallResult::InvalidInput;
  PluginPackageVerifier verifier(storage_, id, version, files, count);
  if (!verifier.valid()) return LocalInstallResult::VerificationFailed;
  if (!authorizer_.authorize(id, version, files, count)) return LocalInstallResult::Unauthorized;
  PluginBundleHalStorage bundleStorage(storage_, id);
  if (!bundleStorage.valid()) return LocalInstallResult::InvalidInput;
  BundleTransaction transaction(bundleStorage);
  return mapTransaction(transaction.recover(id, &PluginPackageVerifier::callback, &verifier));
}

}  // namespace PluginHubOffline
