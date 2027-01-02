#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

// Crash-recoverable publication for one bounded bitmap or native font family.
// Storage adapters persist the pending/committed journal; this policy is host-testable.
namespace font_family_transaction {
inline constexpr size_t kMaxFiles = 16;  // supports 8–22 pt bitmap sizes and four native style faces
inline constexpr size_t kMaxFilenameBytes = 63;
inline constexpr size_t kMaxDirectoryBytes = 128;
// V3 adds a remove-only bit to every row while preserving room to parse the
// V2 replacement journals written by already-installed firmware.
inline constexpr size_t kMaxJournalBytes = 32 + kMaxFiles * (kMaxFilenameBytes + 4);

struct Entry {
  char filename[kMaxFilenameBytes + 1] = {};
  bool hadOriginal = false;
  bool removeOnly = false;
};

struct Journal {
  uint8_t count = 0;
  Entry entries[kMaxFiles] = {};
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
  if (!name) return false;
  const size_t length = std::strlen(name);
  constexpr const char* suffixes[] = {".cpfont", ".ttf", ".otf"};
  size_t suffixLength = 0;
  for (const char* suffix : suffixes) {
    const size_t candidateLength = std::strlen(suffix);
    if (length > candidateLength && std::strcmp(name + length - candidateLength, suffix) == 0) {
      suffixLength = candidateLength;
      break;
    }
  }
  if (!suffixLength || length > kMaxFilenameBytes || std::strstr(name, "..")) return false;
  for (size_t i = 0; i < length; ++i) {
    const char ch = name[i];
    const bool asciiAlpha = (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
    const bool asciiDigit = ch >= '0' && ch <= '9';
    const bool suffixPeriod = i >= length - suffixLength && ch == '.';
    if (!(asciiAlpha || asciiDigit || ch == '_' || ch == '-' || suffixPeriod)) return false;
  }
  return true;
}

inline bool validJournal(const Journal& journal) {
  if (journal.count == 0 || journal.count > kMaxFiles) return false;
  for (size_t i = 0; i < journal.count; ++i) {
    if (!validFilename(journal.entries[i].filename) ||
        (journal.entries[i].removeOnly && !journal.entries[i].hadOriginal))
      return false;
    for (size_t prior = 0; prior < i; ++prior)
      if (std::strcmp(journal.entries[i].filename, journal.entries[prior].filename) == 0) return false;
  }
  return true;
}

inline bool append(char* output, const size_t capacity, size_t& used, const char* value, const size_t length) {
  if (length > capacity - used) return false;
  std::memcpy(output + used, value, length);
  used += length;
  return true;
}

inline uint32_t checksum(const char* bytes, const size_t length) {
  uint32_t value = 0xFFFFFFFFu;
  for (size_t i = 0; i < length; ++i) {
    value ^= static_cast<uint8_t>(bytes[i]);
    for (uint8_t bit = 0; bit < 8; ++bit) value = (value >> 1) ^ ((value & 1u) != 0 ? 0xEDB88320u : 0u);
  }
  return value ^ 0xFFFFFFFFu;
}

inline bool serialize(const Journal& journal, char* output, const size_t capacity, size_t& length) {
  length = 0;
  if (!output || !validJournal(journal)) return false;
  static constexpr char header[] = "NOOIR_FONT_TXN_V3\n";
  if (!append(output, capacity, length, header, sizeof(header) - 1)) return false;
  const char count = static_cast<char>('0' + journal.count / 10);
  const char ones = static_cast<char>('0' + journal.count % 10);
  const char countLine[] = {count, ones, '\n'};
  if (!append(output, capacity, length, countLine, sizeof(countLine))) return false;
  for (size_t i = 0; i < journal.count; ++i) {
    const char row[] = {journal.entries[i].hadOriginal ? '1' : '0', journal.entries[i].removeOnly ? '1' : '0', '\t'};
    if (!append(output, capacity, length, row, sizeof(row)) ||
        !append(output, capacity, length, journal.entries[i].filename, std::strlen(journal.entries[i].filename)) ||
        !append(output, capacity, length, "\n", 1))
      return false;
  }
  char checksumLine[11];
  const int checksumLength = std::snprintf(checksumLine, sizeof(checksumLine), "#%08X\n", checksum(output, length));
  if (checksumLength != 10 || !append(output, capacity, length, checksumLine, static_cast<size_t>(checksumLength)))
    return false;
  return true;
}

inline bool parse(const char* input, const size_t length, Journal& output) {
  if (!input || length < 10 || length > kMaxJournalBytes) return false;
  static constexpr char v2Header[] = "NOOIR_FONT_TXN_V2\n";
  static constexpr char v3Header[] = "NOOIR_FONT_TXN_V3\n";
  const bool v3 = length >= sizeof(v3Header) - 1 && std::memcmp(input, v3Header, sizeof(v3Header) - 1) == 0;
  const bool v2 = length >= sizeof(v2Header) - 1 && std::memcmp(input, v2Header, sizeof(v2Header) - 1) == 0;
  if ((!v2 && !v3) || length < sizeof(v2Header) + 3) return false;
  size_t cursor = v3 ? sizeof(v3Header) - 1 : sizeof(v2Header) - 1;
  if (input[cursor] < '0' || input[cursor] > '1' || input[cursor + 1] < '0' || input[cursor + 1] > '9' ||
      input[cursor + 2] != '\n')
    return false;
  Journal candidate;
  candidate.count = static_cast<uint8_t>((input[cursor] - '0') * 10 + input[cursor + 1] - '0');
  cursor += 3;
  if (candidate.count == 0 || candidate.count > kMaxFiles) return false;
  for (size_t i = 0; i < candidate.count; ++i) {
    if (cursor + (v3 ? 3 : 2) > length || (input[cursor] != '0' && input[cursor] != '1')) return false;
    candidate.entries[i].hadOriginal = input[cursor] == '1';
    if (v3) {
      if ((input[cursor + 1] != '0' && input[cursor + 1] != '1') || input[cursor + 2] != '\t') return false;
      candidate.entries[i].removeOnly = input[cursor + 1] == '1';
      cursor += 3;
    } else {
      if (input[cursor + 1] != '\t') return false;
      cursor += 2;
    }
    const size_t first = cursor;
    while (cursor < length && input[cursor] != '\n') ++cursor;
    const size_t nameLength = cursor - first;
    if (cursor >= length || nameLength == 0 || nameLength > kMaxFilenameBytes) return false;
    std::memcpy(candidate.entries[i].filename, input + first, nameLength);
    candidate.entries[i].filename[nameLength] = '\0';
    ++cursor;
  }
  if (cursor + 10 != length || input[cursor] != '#') return false;
  uint32_t storedChecksum = 0;
  for (size_t i = cursor + 1; i < cursor + 9; ++i) {
    const char digit = input[i];
    uint8_t value = 0xFF;
    if (digit >= '0' && digit <= '9') {
      value = static_cast<uint8_t>(digit - '0');
    } else if (digit >= 'A' && digit <= 'F') {
      value = static_cast<uint8_t>(digit - 'A' + 10);
    } else if (digit >= 'a' && digit <= 'f') {
      value = static_cast<uint8_t>(digit - 'a' + 10);
    }
    if (value == 0xFF) return false;
    storedChecksum = (storedChecksum << 4) | value;
  }
  if (input[cursor + 9] != '\n' || checksum(input, cursor) != storedChecksum || !validJournal(candidate)) return false;
  output = candidate;
  return true;
}

inline bool path(char* output, const size_t capacity, const char* directory, const char* filename,
                 const char* suffix = nullptr) {
  if (!output || !directory || !filename) return false;
  const int written = std::snprintf(output, capacity, "%s/%s%s", directory, filename, suffix ? suffix : "");
  return written > 0 && static_cast<size_t>(written) < capacity;
}

template <typename Ops>
bool rollback(const char* directory, const Journal& journal, Ops& ops) {
  if (!validJournal(journal)) return false;
  for (size_t i = 0; i < journal.count; ++i) {
    char destination[256], staged[256], backup[256];
    const char* filename = journal.entries[i].filename;
    if (!path(destination, sizeof(destination), directory, filename) ||
        !path(staged, sizeof(staged), directory, filename, ".part") ||
        !path(backup, sizeof(backup), directory, filename, ".bak"))
      return false;
    const bool hasBackup = ops.exists(backup);
    const bool hasStage = ops.exists(staged);
    const bool hasDestination = ops.exists(destination);
    if (journal.entries[i].hadOriginal) {
      if (hasBackup) {
        if (!ops.restore(backup, destination)) return false;
      } else if (!hasDestination) {
        // A backup is retained until the pending marker is removed. Without
        // one, the original never left this destination.
        return false;
      }
    } else {
      if (hasStage && hasDestination) return false;
      if (hasDestination && !ops.remove(destination)) return false;
    }
    if (hasStage && !ops.remove(staged)) return false;
  }
  return true;
}

template <typename Ops>
Result recover(const char* directory, Ops& ops) {
  const bool pending = ops.hasPending(directory);
  const bool committed = ops.hasCommitted(directory);
  if (!pending && !committed) return Result::NothingToRecover;
  if (pending && committed) return Result::Failed;
  Journal journal;
  const bool readOk = committed ? ops.readCommitted(directory, journal) : ops.readPending(directory, journal);
  if (!readOk || !validJournal(journal)) return Result::Failed;
  if (pending) {
    if (!rollback(directory, journal, ops) || !ops.removePending(directory)) return Result::Failed;
    bool cleanupOk = true;
    for (size_t i = 0; i < journal.count; ++i) {
      char destination[256], backup[256];
      if (!path(destination, sizeof(destination), directory, journal.entries[i].filename) ||
          !path(backup, sizeof(backup), directory, journal.entries[i].filename, ".bak"))
        return Result::RolledBackCleanupPending;
      if (ops.exists(backup) && !ops.remove(backup)) cleanupOk = false;
    }
    return cleanupOk ? Result::RolledBack : Result::RolledBackCleanupPending;
  }
  for (size_t i = 0; i < journal.count; ++i) {
    char destination[256], staged[256], backup[256];
    const char* filename = journal.entries[i].filename;
    if (!path(destination, sizeof(destination), directory, filename) ||
        !path(staged, sizeof(staged), directory, filename, ".part") ||
        !path(backup, sizeof(backup), directory, filename, ".bak") ||
        (!journal.entries[i].removeOnly && !ops.exists(destination)) ||
        (journal.entries[i].removeOnly && ops.exists(destination)))
      return Result::Failed;
    if (ops.exists(backup) && !ops.remove(backup)) return Result::CommittedCleanupPending;
    if (ops.exists(staged) && !ops.remove(staged)) return Result::CommittedCleanupPending;
  }
  if (!ops.removeCommitted(directory)) return Result::CommittedCleanupPending;
  return Result::Committed;
}

template <typename Ops>
Result publish(const char* directory, const Journal& journal, Ops& ops) {
  if (!directory || !validJournal(journal) || !ops.writePending(directory, journal)) return Result::Failed;
  for (size_t i = 0; i < journal.count; ++i) {
    if (!journal.entries[i].hadOriginal) continue;
    char destination[256], backup[256];
    const char* filename = journal.entries[i].filename;
    if (!path(destination, sizeof(destination), directory, filename) ||
        !path(backup, sizeof(backup), directory, filename, ".bak") || !ops.rename(destination, backup)) {
      const Result recovered = recover(directory, ops);
      if (recovered == Result::RolledBack || recovered == Result::RolledBackCleanupPending) return Result::Failed;
      return Result::RecoveryRequired;
    }
  }
  for (size_t i = 0; i < journal.count; ++i) {
    if (journal.entries[i].removeOnly) continue;
    char staged[256], destination[256];
    const char* filename = journal.entries[i].filename;
    if (!path(staged, sizeof(staged), directory, filename, ".part") ||
        !path(destination, sizeof(destination), directory, filename) || !ops.rename(staged, destination)) {
      const Result recovered = recover(directory, ops);
      return recovered == Result::RolledBack || recovered == Result::RolledBackCleanupPending
                 ? Result::Failed
                 : Result::RecoveryRequired;
    }
  }
  if (!ops.markCommitted(directory)) {
    const Result recovered = recover(directory, ops);
    if (recovered == Result::Committed || recovered == Result::CommittedCleanupPending) return recovered;
    return recovered == Result::RolledBack || recovered == Result::RolledBackCleanupPending ? Result::Failed
                                                                                            : Result::RecoveryRequired;
  }
  const Result finalized = recover(directory, ops);
  if (finalized == Result::CommittedCleanupPending || finalized == Result::Committed) return finalized;
  return Result::RecoveryRequired;
}
}  // namespace font_family_transaction
