#pragma once

#include <stddef.h>
#include <stdint.h>

namespace PluginHubOffline {

// Publication core for an already fully staged and authenticated bundle.
// No downloader, script execution, or permission grant is implied.
// A caller must hold the exclusive SD writer and supply an actual verifier.
enum class BundleResult : uint8_t {
  Ok,
  Removed,
  InvalidId,
  StorageError,
  RecoveryRequired,
  VerificationFailed,
  NothingToRecover,
  RolledBack,
};

enum class BundleEntry : uint8_t { Missing, Directory, Other, Error };

class BundleStorage {
 public:
  virtual ~BundleStorage() = default;
  virtual BundleEntry inspect(const char* path) = 0;
  // A successful rename must not replace an existing destination.
  virtual bool renameDirectory(const char* from, const char* to) = 0;
  // Only called for generated private stage/backup paths, never the live path.
  virtual bool removeDirectory(const char* path) = 0;
  // Atomically create a durable journal without replacing an existing record.
  virtual bool createJournal(const char* path, const uint8_t* bytes, size_t size) = 0;
  // Exact-size reads only; missing/corrupt journals must not be interpreted.
  virtual bool readJournal(const char* path, uint8_t* bytes, size_t size) = 0;
  virtual bool removeJournal(const char* path) = 0;
};

using BundleVerifier = bool (*)(void* context, const char* directory);

// Only the canonical hidden plugin root is mutable by this transaction.
// Existing legacy roots remain discoverable; migration is separate.
class BundleTransaction {
 public:
  static constexpr size_t kPathCapacity = 80;
  explicit BundleTransaction(BundleStorage& storage) : storage_(storage) {}

  static bool pathsFor(const char* id, char (&live)[kPathCapacity], char (&stage)[kPathCapacity],
                       char (&backup)[kPathCapacity], char (&journal)[kPathCapacity]);
  BundleResult publish(const char* id, BundleVerifier verifier, void* context);
  BundleResult remove(const char* id);
  // RolledBack leaves the rejected or interrupted stage private for explicit disposal.
  BundleResult recover(const char* id, BundleVerifier verifier, void* context);

 private:
  BundleStorage& storage_;
};

}  // namespace PluginHubOffline
