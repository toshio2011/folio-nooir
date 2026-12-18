#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace font_family_transaction {
constexpr size_t kMaxFiles = 16;
constexpr size_t kMaxFilenameBytes = 80;
struct Entry {
  char filename[kMaxFilenameBytes + 1]{};
  bool hadOriginal = false;
};
struct Journal {
  uint8_t count = 0;
  Entry entries[kMaxFiles]{};
};
enum class Result : uint8_t {
  NothingToRecover,
  RolledBack,
  RolledBackCleanupPending,
  Committed,
  CommittedCleanupPending,
  Failed,
  RecoveryRequired,
};
inline bool validFilename(const char* name) {
  return name && *name && std::strstr(name, ".cpfont") != nullptr && std::strchr(name, '/') == nullptr;
}
class StorageOps {
 public:
  bool cleanupOrphanBackups(const char*) const { return true; }
};
inline Result recover(const char*, StorageOps&) { return Result::NothingToRecover; }
template <typename Ops>
inline Result publish(const char*, const Journal&, Ops&) {
  return Result::Failed;
}
}  // namespace font_family_transaction
