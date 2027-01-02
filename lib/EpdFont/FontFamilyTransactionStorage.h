#pragma once

#include <HalStorage.h>

#include <array>

#include "FontFamilyTransaction.h"

namespace font_family_transaction {
class StorageOps {
 public:
  bool hasPending(const char* directory) const { return markerExists(directory, ".nooir-font-txn"); }
  bool hasCommitted(const char* directory) const { return markerExists(directory, ".nooir-font-commit"); }

  bool readPending(const char* directory, Journal& journal) const {
    char path[256];
    return buildMarkerPath(path, sizeof(path), directory, ".nooir-font-txn") && read(path, journal);
  }
  bool readCommitted(const char* directory, Journal& journal) const {
    char path[256];
    return buildMarkerPath(path, sizeof(path), directory, ".nooir-font-commit") && read(path, journal);
  }

  bool writePending(const char* directory, const Journal& journal) const {
    char tempPath[256], pendingPath[256];
    if (!buildMarkerPath(tempPath, sizeof(tempPath), directory, ".nooir-font-txn.tmp") ||
        !buildMarkerPath(pendingPath, sizeof(pendingPath), directory, ".nooir-font-txn"))
      return false;
    if ((Storage.exists(tempPath) && !Storage.remove(tempPath)) || Storage.exists(pendingPath) ||
        hasCommitted(directory))
      return false;
    std::array<char, kMaxJournalBytes> bytes{};
    size_t length = 0;
    if (!serialize(journal, bytes.data(), bytes.size(), length)) return false;
    HalFile file;
    if (!Storage.openFileForWrite("FONT", tempPath, file)) return false;
    const bool written = file.write(bytes.data(), length) == length;
    const bool synced = written && file.sync();
    file.close();
    if (!synced) {
      Storage.remove(tempPath);
      return false;
    }
    if (!Storage.rename(tempPath, pendingPath)) {
      Storage.remove(tempPath);
      return false;
    }
    return true;
  }

  bool markCommitted(const char* directory) const {
    char pendingPath[256], committedPath[256];
    return buildMarkerPath(pendingPath, sizeof(pendingPath), directory, ".nooir-font-txn") &&
           buildMarkerPath(committedPath, sizeof(committedPath), directory, ".nooir-font-commit") &&
           Storage.rename(pendingPath, committedPath);
  }

  bool removePending(const char* directory) const { return removeMarker(directory, ".nooir-font-txn"); }
  bool removeCommitted(const char* directory) const { return removeMarker(directory, ".nooir-font-commit"); }
  bool exists(const char* path) const { return Storage.exists(path); }
  bool remove(const char* path) const { return !Storage.exists(path) || Storage.remove(path); }
  bool rename(const char* source, const char* destination) const { return Storage.rename(source, destination); }

  // Backups left after a fully recovered legacy/update transaction are never
  // indexed as fonts. Restore an orphan if its destination is absent; otherwise
  // remove it only after confirming the installed destination is present.
  bool cleanupOrphanBackups(const char* directory) const {
    HalFile dir = Storage.open(directory);
    if (!dir || !dir.isDirectory()) return true;
    char name[128];
    while (true) {
      HalFile entry = dir.openNextFile();
      if (!entry) break;
      if (entry.isDirectory()) {
        entry.close();
        continue;
      }
      entry.getName(name, sizeof(name));
      entry.close();
      constexpr const char* suffixes[] = {".cpfont.bak", ".ttf.bak", ".otf.bak"};
      const size_t length = std::strlen(name);
      bool isFontBackup = false;
      for (const char* suffix : suffixes) {
        const size_t suffixLength = std::strlen(suffix);
        if (length > suffixLength && std::strcmp(name + length - suffixLength, suffix) == 0) {
          isFontBackup = true;
          break;
        }
      }
      if (!isFontBackup) continue;
      name[length - 4] = '\0';  // remove only the trailing ".bak"
      char backup[256], destination[256];
      if (!path(backup, sizeof(backup), directory, name, ".bak") ||
          !path(destination, sizeof(destination), directory, name))
        return false;
      if (Storage.exists(destination)) {
        // A stale backup without a journal can come from an older updater
        // which did not record its commit point. Remove it only if it is an
        // identical copy of the installed face; differing generations are
        // ambiguous and the registry must fail closed.
        if (!sameContents(backup, destination) || !Storage.remove(backup)) return false;
      } else if (!Storage.rename(backup, destination)) {
        return false;
      }
    }
    return true;
  }

  // Copy, rather than move, the backup so rollback remains retryable after a
  // power cut at any point before the pending marker is removed.
  bool restore(const char* backupPath, const char* destinationPath) const {
    char restorePath[288];
    const int size = std::snprintf(restorePath, sizeof(restorePath), "%s.restore", destinationPath);
    if (size <= 0 || static_cast<size_t>(size) >= sizeof(restorePath)) return false;
    if (Storage.exists(restorePath) && !Storage.remove(restorePath)) return false;
    HalFile input, output;
    if (!Storage.openFileForRead("FONT", backupPath, input)) {
      input.close();
      output.close();
      Storage.remove(restorePath);
      return false;
    }
    if (!Storage.openFileForWrite("FONT", restorePath, output)) {
      input.close();
      output.close();
      Storage.remove(restorePath);
      return false;
    }
    uint8_t buffer[128];
    bool ok = true;
    while (input.available()) {
      const int readBytes = input.read(buffer, sizeof(buffer));
      if (readBytes <= 0 || output.write(buffer, static_cast<size_t>(readBytes)) != static_cast<size_t>(readBytes)) {
        ok = false;
        break;
      }
    }
    input.close();
    ok = ok && output.sync();
    output.close();
    if (!ok || (Storage.exists(destinationPath) && !Storage.remove(destinationPath)) ||
        !Storage.rename(restorePath, destinationPath)) {
      Storage.remove(restorePath);
      return false;
    }
    return true;
  }

 private:
  static bool sameContents(const char* firstPath, const char* secondPath) {
    HalFile first, second;
    if (!Storage.openFileForRead("FONT", firstPath, first)) {
      first.close();
      second.close();
      return false;
    }
    if (!Storage.openFileForRead("FONT", secondPath, second)) {
      first.close();
      second.close();
      return false;
    }
    const uint64_t firstSize = first.fileSize64();
    const uint64_t secondSize = second.fileSize64();
    if (firstSize != secondSize) {
      first.close();
      second.close();
      return false;
    }
    uint64_t remaining = firstSize;
    uint8_t firstBuffer[128], secondBuffer[128];
    while (remaining != 0) {
      const size_t chunk = remaining < sizeof(firstBuffer) ? static_cast<size_t>(remaining) : sizeof(firstBuffer);
      const int firstRead = first.read(firstBuffer, chunk);
      const int secondRead = second.read(secondBuffer, chunk);
      if (firstRead != static_cast<int>(chunk) || secondRead != static_cast<int>(chunk) ||
          std::memcmp(firstBuffer, secondBuffer, chunk) != 0) {
        first.close();
        second.close();
        return false;
      }
      remaining -= chunk;
    }
    first.close();
    second.close();
    return true;
  }
  static bool buildMarkerPath(char* output, const size_t capacity, const char* directory, const char* name) {
    if (!output || !directory || !name) return false;
    const int size = std::snprintf(output, capacity, "%s/%s", directory, name);
    return size > 0 && static_cast<size_t>(size) < capacity;
  }
  static bool markerExists(const char* directory, const char* name) {
    char path[256];
    return buildMarkerPath(path, sizeof(path), directory, name) && Storage.exists(path);
  }
  static bool removeMarker(const char* directory, const char* name) {
    char path[256];
    if (!buildMarkerPath(path, sizeof(path), directory, name)) return false;
    return !Storage.exists(path) || Storage.remove(path);
  }
  static bool read(const char* path, Journal& journal) {
    HalFile file;
    if (!Storage.openFileForRead("FONT", path, file)) return false;
    const size_t size = file.fileSize();
    if (size == 0 || size > kMaxJournalBytes) {
      file.close();
      return false;
    }
    std::array<char, kMaxJournalBytes> bytes{};
    const int bytesRead = file.read(bytes.data(), size);
    file.close();
    return bytesRead == static_cast<int>(size) && parse(bytes.data(), size, journal);
  }
};
}  // namespace font_family_transaction
