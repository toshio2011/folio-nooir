#pragma once

#include <AuthenticatedCatalog.h>

#include <memory>
#include <string_view>

#include "AuthenticatedPluginInventory.h"

namespace PluginHubOffline {

// The caller supplies enrolled pins and immutable release URLs. For HTTPS
// intake, disable redirects and pass the actual catalog response URL to load().
// The sequence store must use a plugin-only namespace, separate per release channel.
class SignedPluginInventory final : public AuthenticatedPluginInventoryProvider {
 public:
  SignedPluginInventory(AssetCatalog::TrustAnchor anchor, AssetCatalog::Channel channel,
                        AssetCatalog::SequenceStore& sequences, const char* catalogUrl, const char* packageBaseUrl);
  ~SignedPluginInventory() override;

  // Takes ownership of the exact downloaded or imported payload. The envelope
  // is the publisher's inventory.envelope.json. Any failed load clears the snapshot.
  InventoryLookup load(std::unique_ptr<const char[]> payload, size_t bytes, std::string_view envelope,
                       std::string_view actualCatalogUrl);
  InventoryLookup resolve(const char* id, const char* deviceId, const char* firmwareId,
                          const AuthenticatedPluginInventoryView*& output) override;

  // Call only after the existing package transaction durably succeeds.
  AssetCatalog::SequenceStatus commitPublishedSequence();
  // Bounded enumeration of authenticated entries. resolve() still performs
  // compatibility and sequence checks before an entry can be used.
  std::string_view signedPayload() const;
  std::string_view candidateId(size_t index) const;
  std::string_view relativeFilePath(size_t index) const;

 private:
  struct Snapshot;
  AssetCatalog::TrustAnchor anchor_;
  AssetCatalog::Channel channel_;
  AssetCatalog::SequenceStore& sequences_;
  const char* catalogUrl_;
  const char* packageBaseUrl_;
  std::unique_ptr<Snapshot> snapshot_;
  InventoryLookup status_ = InventoryLookup::Unavailable;
};

}  // namespace PluginHubOffline
