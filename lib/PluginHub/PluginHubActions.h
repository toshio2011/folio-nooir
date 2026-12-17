#pragma once

#include "PluginHubLocalInstall.h"
#include "SignedPluginInventory.h"

namespace PluginHubOffline {

// Store explicit enablement outside the package and the removable SD card.
// The catalog digest binds consent to the exact signed inventory revision.
class PluginEnableStore {
 public:
  virtual ~PluginEnableStore() = default;
  virtual bool enabled(const char* id, const uint8_t* catalogDigest) = 0;
  virtual bool set(const char* id, const uint8_t* catalogDigest) = 0;  // Null revokes.
};

class PluginHubActions {
 public:
  PluginHubActions(HalStorage& storage, SignedPluginInventory& inventory, PluginEnableStore& enabled,
                   const char* deviceId, const char* firmwareId);
  bool isManaged(const char* id) const;
  bool canInstall(const char* id);
  bool isEnabled(const char* id);
  LocalInstallResult install(const char* id);
  LocalInstallResult remove(const char* id);
  LocalInstallResult recover(const char* id);
  LocalInstallResult setEnabled(const char* id, bool enabled, PermissionGrantV1 grant = {});

 private:
  const AuthenticatedPluginInventoryView* resolve(const char* id);
  HalStorage& storage_;
  SignedPluginInventory& inventory_;
  PluginEnableStore& enabled_;
  const char* deviceId_;
  const char* firmwareId_;
  AuthenticatedInventoryAuthorizer authorizer_;
  LocalInstallService installer_;
};

}  // namespace PluginHubOffline
