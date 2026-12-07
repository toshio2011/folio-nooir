#pragma once

#include <HalStorage.h>

#include <cstddef>
#include <cstdint>

#include "PluginHubManifestReader.h"

namespace PluginHubOffline {

// Settings-only, bounded, read-only discovery of local display metadata.
// The provider never reads package payloads or writes to storage.
class LocalCatalogProvider {
 public:
  enum class State : uint8_t { Idle, Scanning, Complete, LimitReached, Unavailable };

  LocalCatalogProvider();
  bool begin();
  // Performs at most one directory step or one 128-byte manifest read.
  // Returns true only when the visible catalog or status changes.
  bool step();

  State state() const { return state_; }
  const Catalog& catalog() const { return catalog_; }

 private:
  static constexpr const char* kRootPath = "/plugins";
  static constexpr size_t kMaxRootEntries = 64;
  static constexpr size_t kMaxPackageDirectories = 32;
  static constexpr size_t kReadChunkBytes = 128;

  bool openNextManifest();
  void closeManifest();

  Catalog catalog_;
  ManifestReader reader_;
  HalFile root_;
  HalFile manifest_;
  State state_;
  char candidateName_[64];
  char packageId_[kIdCapacity];
  char manifestPath_[64];
  char readBuffer_[kReadChunkBytes];
  size_t rootEntries_;
  size_t packageDirectories_;
  size_t manifestRemaining_;
};

}  // namespace PluginHubOffline
