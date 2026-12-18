#pragma once

#include <stddef.h>
#include <stdint.h>

#include "PluginBundleTransaction.h"
#include "PluginHubOffline.h"

class HalStorage;

namespace PluginHubOffline {

// These expected hashes and sizes must be obtained from authenticated
// metadata outside the package. Never accept a package's own self-declared
// hashes as proof of publisher trust. Inventory memory remains caller-owned.
struct VerifiedFileSpec {
  const char* name;
  uint32_t bytes;
  uint8_t sha256[32];
};

// Initial bounded flat-package verifier. Upstream nested assets and mutable
// settings need a separately reviewed path/configuration policy.
class PluginPackageVerifier {
 public:
  static constexpr size_t kMaxFiles = 64;
  static constexpr size_t kMaxNameBytes = 127;
  static constexpr uint32_t kMaxPackageBytes = 4u * 1024u * 1024u;

  // Expected version is bound to the external inventory, not inferred from the package.
  PluginPackageVerifier(HalStorage& storage, const char* id, const char* expectedVersion, const VerifiedFileSpec* files,
                        size_t count);
  bool valid() const { return valid_; }
  bool verify(const char* directory);
  static bool matchesBytes(const VerifiedFileSpec& spec, const uint8_t* bytes, size_t size);
  static bool callback(void* context, const char* directory);

 private:
  bool validateInventory() const;
  HalStorage& storage_;
  const VerifiedFileSpec* files_;
  size_t count_;
  char live_[BundleTransaction::kPathCapacity]{}, stage_[BundleTransaction::kPathCapacity]{};
  char id_[kIdCapacity]{}, version_[kVersionCapacity]{};
  bool valid_ = false;
};

}  // namespace PluginHubOffline
