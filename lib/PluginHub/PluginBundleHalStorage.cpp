#include "PluginBundleHalStorage.h"

#include <HalStorage.h>
#include <stdio.h>
#include <string.h>

namespace PluginHubOffline {
namespace {
constexpr size_t kJournalBytes = 32;
constexpr size_t kCleanupPathCapacity = 256;
constexpr unsigned kMaxCleanupDepth = 6;
constexpr unsigned kMaxCleanupEntries = 128;

bool same(const char* a, const char* b) { return a && b && strcmp(a, b) == 0; }

bool safeComponent(const char* name, const size_t length) {
  if (length == 0 || length >= 128 || same(name, ".") || same(name, "..") ||
      name[length - 1] == '.' || name[length - 1] == ' ')
    return false;
  for (size_t i = 0; i < length; ++i) {
    const unsigned char c = static_cast<unsigned char>(name[i]);
    if (c < 0x20 || c == 0x7f || c == '/' || c == '\\' || c == ':') return false;
  }
  return true;
}
}  // namespace

PluginBundleHalStorage::PluginBundleHalStorage(HalStorage& storage, const char* id) : storage_(storage) {
  if (!BundleTransaction::pathsFor(id, live_, stage_, backup_, journal_)) return;
  const int n = snprintf(committed_, sizeof(committed_), "%s.done", journal_);
  valid_ = n > 0 && static_cast<size_t>(n) < sizeof(committed_);
}

bool PluginBundleHalStorage::isJournal(const char* path) const {
  return valid_ && (same(path, journal_) || same(path, committed_));
}

BundleEntry PluginBundleHalStorage::inspectKnown(const char* path) {
  if (!storage_.ready()) return BundleEntry::Error;
  auto file = storage_.open(path);
  if (file) {
    const bool dir = file.isDirectory();
    if (!file.close()) return BundleEntry::Error;
    return dir ? BundleEntry::Directory : BundleEntry::Other;
  }
  // A failed open or exists()==false alone is not proof of absence.
  String unused;
  const auto status = storage_.readFileChecked(path, unused, 0);
  return status == HalStorageReadStatus::NotFound ? BundleEntry::Missing : BundleEntry::Error;
}

BundleEntry PluginBundleHalStorage::inspect(const char* path) {
  if (!valid_ || (!same(path, live_) && !same(path, stage_) && !same(path, backup_) && !isJournal(path)))
    return BundleEntry::Error;
  return inspectKnown(path);
}

bool PluginBundleHalStorage::renameDirectory(const char* from, const char* to) {
  if (!valid_ || !((same(from, live_) && (same(to, backup_) || same(to, stage_))) ||
                  ((same(from, stage_) || same(from, backup_)) && same(to, live_))))
    return false;
  return inspect(from) == BundleEntry::Directory && inspect(to) == BundleEntry::Missing &&
         storage_.rename(from, to);
}

bool PluginBundleHalStorage::readExact(const char* path, uint8_t* bytes, const size_t size) {
  if (!bytes || size != kJournalBytes) return false;
  HalFile file;
  if (!storage_.openFileForRead("PLUG", path, file)) return false;
  const bool ok = !file.isDirectory() && file.fileSize64() == size &&
                  file.read(bytes, size) == static_cast<int>(size);
  const bool closed = file.close();
  return ok && closed;
}

bool PluginBundleHalStorage::createJournal(const char* path, const uint8_t* bytes, const size_t size) {
  if (!isJournal(path) || !bytes || size != kJournalBytes || inspect(path) != BundleEntry::Missing) return false;
  char temp[kPathCapacity];
  const int n = snprintf(temp, sizeof(temp), "%s.tmp", path);
  if (n <= 0 || static_cast<size_t>(n) >= sizeof(temp)) return false;
  // An interrupted pre-publication temp is never authoritative. Only a
  // regular file at the exact generated private name may be cleared.
  const auto prior = inspectKnown(temp);
  if (prior == BundleEntry::Other) {
    if (!storage_.remove(temp)) return false;
  } else if (prior != BundleEntry::Missing) {
    return false;
  }
  HalFile file;
  if (!storage_.openFileForWrite("PLUG", temp, file)) return false;
  const bool written = file.write(bytes, size) == size;
  const bool synced = written && file.sync();
  const bool closed = file.close();
  uint8_t checked[kJournalBytes];
  if (!synced || !closed || !readExact(temp, checked, sizeof(checked)) || memcmp(bytes, checked, size) != 0)
    return false;
  // Caller owns the exclusive writer; never overwrite a journal.
  return inspect(path) == BundleEntry::Missing && storage_.rename(temp, path);
}

bool PluginBundleHalStorage::readJournal(const char* path, uint8_t* bytes, const size_t size) {
  return isJournal(path) && inspect(path) == BundleEntry::Other && readExact(path, bytes, size);
}

bool PluginBundleHalStorage::removeJournal(const char* path) {
  return isJournal(path) && inspect(path) == BundleEntry::Other && storage_.remove(path);
}

bool PluginBundleHalStorage::removeTree(char* path, const size_t length, const unsigned depth, unsigned& entries) {
  if (depth > kMaxCleanupDepth || entries >= kMaxCleanupEntries) return false;
  // Reopen after each removal so FAT iteration cannot skip a moved entry.
  // Never recurse through the SDK's unbounded removeDir().
  while (true) {
    auto dir = storage_.open(path);
    if (!dir || !dir.isDirectory()) return false;
    auto child = dir.openNextFile();
    if (!child) {
      // rmdir is the final emptiness check, even on an iteration error.
      return dir.close() && storage_.rmdir(path);
    }
    char name[128]{};
    const size_t n = child.getName(name, sizeof(name));
    const bool isDir = child.isDirectory();
    const bool childClosed = child.close();
    const bool dirClosed = dir.close();
    if (!childClosed || !dirClosed || n >= sizeof(name) || !safeComponent(name, n) ||
        length + 1 + n >= kCleanupPathCapacity || entries >= kMaxCleanupEntries)
      return false;
    ++entries;
    path[length] = '/';
    memcpy(path + length + 1, name, n + 1);
    const bool ok = isDir ? removeTree(path, length + 1 + n, depth + 1, entries) : storage_.remove(path);
    path[length] = '\0';
    if (!ok) return false;
  }
}

bool PluginBundleHalStorage::removeDirectory(const char* path) {
  // The transaction's cleanup may never remove the live package or other
  // packages. A budget failure leaves the journal for an explicit retry.
  if (!valid_ || (!same(path, stage_) && !same(path, backup_)) || inspect(path) != BundleEntry::Directory)
    return false;
  char scratch[kCleanupPathCapacity];
  const size_t n = strlen(path);
  memcpy(scratch, path, n + 1);
  unsigned entries = 0;
  return removeTree(scratch, n, 0, entries);
}

}  // namespace PluginHubOffline
