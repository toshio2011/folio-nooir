#pragma once

#include "PluginBundleTransaction.h"

class HalStorage;

namespace PluginHubOffline {

// Concrete adapter for the existing HalStorage API. Only generated paths for
// one package may be mutated. The caller must serialize the whole transaction;
// individual HAL calls are locked, but that is not transaction exclusivity.
class PluginBundleHalStorage final : public BundleStorage {
 public:
  explicit PluginBundleHalStorage(HalStorage& storage, const char* id);
  bool valid() const { return valid_; }

  BundleEntry inspect(const char* path) override;
  bool renameDirectory(const char* from, const char* to) override;
  bool removeDirectory(const char* path) override;
  bool createJournal(const char* path, const uint8_t* bytes, size_t size) override;
  bool readJournal(const char* path, uint8_t* bytes, size_t size) override;
  bool removeJournal(const char* path) override;

 private:
  static constexpr size_t kPathCapacity = BundleTransaction::kPathCapacity;
  bool isJournal(const char* path) const;
  BundleEntry inspectKnown(const char* path);
  bool readExact(const char* path, uint8_t* bytes, size_t size);
  bool removeTree(char* path, size_t length, unsigned depth, unsigned& entries);

  HalStorage& storage_;
  char live_[kPathCapacity]{}, stage_[kPathCapacity]{}, backup_[kPathCapacity]{};
  char journal_[kPathCapacity]{}, committed_[kPathCapacity]{};
  bool valid_ = false;
};

}  // namespace PluginHubOffline
