#pragma once

#include <string>

#include "PluginHubLocalInstall.h"
#include "SignedPluginInventory.h"

namespace PluginHubOffline {

// Store explicit enablement outside the package and the removable SD card.
// The catalog digest binds consent to the exact signed inventory revision.
class PluginEnableStore {
 public:
  virtual ~PluginEnableStore() = default;
  virtual bool enabled(const char* id, const uint8_t* catalogDigest) = 0;
  virtual bool grantedCapabilities(const char* id, const uint8_t* catalogDigest, uint32_t& capabilities) {
    capabilities = 0;
    return enabled(id, catalogDigest);
  }
  virtual bool set(const char* id, const uint8_t* catalogDigest, uint32_t capabilities = 0) = 0;  // Null revokes.
};

enum class AuthenticatedPluginActionV1 : uint8_t { Install, Update, Remove, Enable, Disable };

class PluginHubActions {
 public:
  PluginHubActions(HalStorage& storage, SignedPluginInventory& inventory, PluginEnableStore& enabled,
                   const char* deviceId, const char* firmwareId);
  using Chunk = std::function<bool(const uint8_t*, size_t)>;
  using Fetch = std::function<bool(const std::string&, const Chunk&, bool*)>;
  InventoryLookup discover(const char* catalogUrl, const char* envelopeUrl, const Fetch& fetch, bool* cancel = nullptr);
  static constexpr const char* kCacheCatalog = "/.crosspoint/plugins/.online-inventory.json";
  static constexpr const char* kCacheEnvelope = "/.crosspoint/plugins/.online-inventory.envelope.json";
  const AuthenticatedPluginInventoryView* onlineCandidate(size_t index, char (&id)[kInventoryIdCapacity]);
  LocalInstallResult installOnline(const char* id, const Fetch& fetch, bool* cancel = nullptr);
  bool isManaged(const char* id) const;
  bool canInstall(const char* id);
  bool isEnabled(const char* id);
  bool hasCompanionScript(const char* id);
  std::unique_ptr<uint8_t[]> readCompanionScript(const char* id, size_t& size);
  LocalInstallResult install(const char* id);
  LocalInstallResult remove(const char* id);
  LocalInstallResult recover(const char* id);
  LocalInstallResult setEnabled(const char* id, bool enabled, PermissionGrantV1 grant = {});
  LocalInstallResult applyAuthenticatedAction(const char* deviceId, const char* id, const char* version,
                                              const uint8_t* catalogDigest, AuthenticatedPluginActionV1 action,
                                              PermissionGrantV1 grant = {});
  bool authorizeReaderMetadataRead(const char* id, const char* version, const uint8_t* catalogDigest);
  bool authorizeReaderProgressEvent(const char* id, const char* version, const uint8_t* catalogDigest,
                                    const uint8_t* packageDigest, const char* deviceId, const ReaderEventV1& event);

 private:
  const AuthenticatedPluginInventoryView* resolve(const char* id);
  bool currentInventoryMatches(const char* id, const char* version, const uint8_t* catalogDigest,
                               const AuthenticatedPluginInventoryView*& view);
  HalStorage& storage_;
  SignedPluginInventory& inventory_;
  PluginEnableStore& enabled_;
  const char* deviceId_;
  const char* firmwareId_;
  AuthenticatedInventoryAuthorizer authorizer_;
  LocalInstallService installer_;
};

}  // namespace PluginHubOffline
