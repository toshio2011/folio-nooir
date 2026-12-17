#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

#include "FixtureInstallCounters.h"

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
inline Result publish(const char* directory, const Journal& journal, Ops&) {
  if (!directory || !journal.count) return Result::Failed;
  for (size_t i = 0; i < journal.count; ++i) {
    char staged[320]{};
    char installed[320]{};
    std::snprintf(staged, sizeof(staged), "%s/%s.part", directory, journal.entries[i].filename);
    std::snprintf(installed, sizeof(installed), "%s/%s", directory, journal.entries[i].filename);
    if (std::rename(staged, installed) != 0) return Result::Failed;
  }
  ++schema2_fixture::fontFamilyCommits;
  return Result::Committed;
}
}  // namespace font_family_transaction
