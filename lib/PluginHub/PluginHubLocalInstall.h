#pragma once

#include <functional>

#include "AuthenticatedPluginInventory.h"
#include "PluginBundleHalStorage.h"
#include "PluginBundleTransaction.h"
#include "PluginPackageVerifier.h"

class HalStorage;

namespace PluginHubOffline {

enum class LocalSourceResult : uint8_t {
  Found,
  NotFound,
  InvalidId,
  StorageUnavailable,
  PathTooLong,
  Busy,
  SourceError
};

enum class LocalInstallResult : uint8_t {
  InstalledOrUpdated,
  Enabled,
  Disabled,
  Removed,
  Recovered,
  NotFound,
  Canceled,
  Unauthorized,
  InvalidInput,
  SourceError,
  StorageError,
  VerificationFailed,
  RecoveryRequired,
};

// Production integrations must implement this with an authenticated external
// inventory. This service never trusts hashes declared inside a plugin folder.
class InventoryAuthorizer {
 public:
  virtual ~InventoryAuthorizer() = default;
  virtual bool authorize(const char* id, const char* version, const VerifiedFileSpec* files, size_t count) = 0;
};

// Bridges the shared signed-inventory provider to the existing transactional
// local installer. The provider-owned view is consumed synchronously and is
// never retained or copied.
class AuthenticatedInventoryAuthorizer final : public InventoryAuthorizer {
 public:
  AuthenticatedInventoryAuthorizer(AuthenticatedPluginInventoryProvider& provider, const char* deviceId,
                                   const char* firmwareId)
      : provider_(provider), deviceId_(deviceId), firmwareId_(firmwareId) {}
  bool authorize(const char* id, const char* version, const VerifiedFileSpec* files, size_t count) override;

 private:
  AuthenticatedPluginInventoryProvider& provider_;
  const char* deviceId_;
  const char* firmwareId_;
};

// Copies a user-selected SD plugin folder into the transaction's private stage,
// verifies it against an externally authorized inventory, then uses the merged
// crash-safe BundleTransaction for publish/update/remove/recovery.
class LocalInstallService {
 public:
  LocalInstallService(HalStorage& storage, InventoryAuthorizer& authorizer)
      : storage_(storage), authorizer_(authorizer) {}

  // Resolve a package ID to a direct-child SD source folder using explicit
  // import roots before CrossPoint-compatible roots. The path is only a
  // location; installFromSd still requires an authenticated external inventory.
  LocalSourceResult resolveSourceDirectory(const char* id, char* output, size_t outputCapacity,
                                           bool includeManaged = true) const;
  LocalInstallResult installFromSd(const char* sourceDirectory, const char* id, const char* version,
                                   const VerifiedFileSpec* files, size_t count, bool* cancel = nullptr);
  // The writer receives the private stage after authorization and recovery.
  // Publication uses the same exact package verification as SD installation.
  using StageWriter = std::function<LocalInstallResult(const char* stage)>;
  LocalInstallResult installVerified(const char* id, const char* version, const VerifiedFileSpec* files, size_t count,
                                     const StageWriter& write, bool* cancel = nullptr);
  LocalInstallResult removeManaged(const char* id);
  // Roll back only journal states that are safe without accepting a new package.
  // A committed install/update remains fail-closed until its inventory is available.
  LocalInstallResult recoverInterrupted(const char* id);
  LocalInstallResult recover(const char* id, const char* version, const VerifiedFileSpec* files, size_t count);

 private:
  enum class CopyResult : uint8_t { OK, Canceled, InvalidInput, SourceError, StorageError };

  static bool validSourcePath(const char* path, const char* id);
  CopyResult copyInventory(const char* sourceDirectory, const char* stageDirectory, const VerifiedFileSpec* files,
                           size_t count, bool* cancel);
  bool cleanupStage(PluginBundleHalStorage& storage, const char* stagePath);
  LocalInstallResult mapTransaction(BundleResult result) const;

  HalStorage& storage_;
  InventoryAuthorizer& authorizer_;
};

}  // namespace PluginHubOffline
