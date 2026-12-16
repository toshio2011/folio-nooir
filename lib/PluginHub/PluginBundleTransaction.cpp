#include "PluginBundleTransaction.h"

#include <stdio.h>
#include <string.h>

#include "PluginHubOffline.h"

namespace PluginHubOffline {
namespace {
constexpr char kRoot[] = "/.crosspoint/plugins";
constexpr size_t kRecordSize = 32;
constexpr uint8_t kMagic[] = {'N', 'P', 'B', '1'};

bool validId(const char* id) {
  if (!id || !*id) return false;
  size_t n = 0;
  for (; id[n]; ++n) {
    if (n + 1 >= kIdCapacity) return false;
    const char c = id[n];
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
  }
  return true;
}

bool validEntry(const BundleEntry entry) { return entry == BundleEntry::Missing || entry == BundleEntry::Directory; }

void recordFor(const char* id, const bool hadLive, uint8_t (&record)[kRecordSize], const bool removing = false) {
  memset(record, 0, sizeof(record));
  memcpy(record, kMagic, sizeof(kMagic));
  record[4] = removing ? 2 : hadLive ? 1 : 0;
  memcpy(record + 5, id, strlen(id));
  // Check the complete fixed-size record including padding. This is only a
  // corruption check, not authenticity; the bundle verifier is still needed.
  uint16_t sum = 0;
  for (size_t i = 0; i < kRecordSize - 2; ++i) sum = static_cast<uint16_t>((sum * 31u) + record[i]);
  record[kRecordSize - 2] = static_cast<uint8_t>(sum);
  record[kRecordSize - 1] = static_cast<uint8_t>(sum >> 8);
}
}  // namespace

bool BundleTransaction::pathsFor(const char* id, char (&live)[kPathCapacity], char (&stage)[kPathCapacity],
                                 char (&backup)[kPathCapacity], char (&journal)[kPathCapacity]) {
  if (!validId(id)) return false;
  const auto fits = [](int length) { return length > 0 && static_cast<size_t>(length) < kPathCapacity; };
  return fits(snprintf(live, sizeof(live), "%s/%s", kRoot, id)) &&
         fits(snprintf(stage, sizeof(stage), "%s/.%s.plugin-part", kRoot, id)) &&
         fits(snprintf(backup, sizeof(backup), "%s/.%s.plugin-old", kRoot, id)) &&
         fits(snprintf(journal, sizeof(journal), "%s/.%s.plugin-journal", kRoot, id));
}

BundleResult BundleTransaction::publish(const char* id, BundleVerifier verifier, void* context) {
  char live[kPathCapacity], stage[kPathCapacity], backup[kPathCapacity], journal[kPathCapacity];
  if (!pathsFor(id, live, stage, backup, journal)) return BundleResult::InvalidId;
  const auto old = storage_.inspect(live);
  if (!validEntry(old)) return BundleResult::StorageError;
  char committed[kPathCapacity];
  const int markerLength = snprintf(committed, sizeof(committed), "%s.done", journal);
  if (markerLength <= 0 || static_cast<size_t>(markerLength) >= sizeof(committed)) return BundleResult::InvalidId;
  if (storage_.inspect(backup) != BundleEntry::Missing || storage_.inspect(journal) != BundleEntry::Missing ||
      storage_.inspect(committed) != BundleEntry::Missing)
    return BundleResult::RecoveryRequired;
  if (storage_.inspect(stage) != BundleEntry::Directory) return BundleResult::StorageError;
  if (!verifier || !verifier(context, stage)) return BundleResult::VerificationFailed;

  const bool hadLive = old == BundleEntry::Directory;
  uint8_t record[kRecordSize];
  recordFor(id, hadLive, record);
  if (!storage_.createJournal(journal, record, sizeof(record))) return BundleResult::StorageError;

  if (hadLive && !storage_.renameDirectory(live, backup)) return BundleResult::RecoveryRequired;
  if (!storage_.renameDirectory(stage, live)) return BundleResult::RecoveryRequired;
  // Never discard a previous working directory until the new live path passes
  // the same verifier. Recovery handles failed verification and cleanup.
  return recover(id, verifier, context);
}

BundleResult BundleTransaction::remove(const char* id) {
  char live[kPathCapacity], stage[kPathCapacity], backup[kPathCapacity], journal[kPathCapacity];
  if (!pathsFor(id, live, stage, backup, journal)) return BundleResult::InvalidId;
  char committed[kPathCapacity];
  const int markerLength = snprintf(committed, sizeof(committed), "%s.done", journal);
  if (markerLength <= 0 || static_cast<size_t>(markerLength) >= sizeof(committed)) return BundleResult::InvalidId;

  const auto liveEntry = storage_.inspect(live);
  if (liveEntry == BundleEntry::Missing) return BundleResult::NothingToRecover;
  if (liveEntry != BundleEntry::Directory || storage_.inspect(stage) != BundleEntry::Missing ||
      storage_.inspect(backup) != BundleEntry::Missing || storage_.inspect(journal) != BundleEntry::Missing ||
      storage_.inspect(committed) != BundleEntry::Missing)
    return BundleResult::RecoveryRequired;

  uint8_t record[kRecordSize];
  recordFor(id, true, record, true);
  if (!storage_.createJournal(journal, record, sizeof(record))) return BundleResult::StorageError;
  if (!storage_.renameDirectory(live, backup)) {
    return recover(id, nullptr, nullptr) == BundleResult::RolledBack ? BundleResult::StorageError
                                                                     : BundleResult::RecoveryRequired;
  }
  if (!storage_.createJournal(committed, record, sizeof(record))) {
    return recover(id, nullptr, nullptr) == BundleResult::RolledBack ? BundleResult::StorageError
                                                                     : BundleResult::RecoveryRequired;
  }
  if (!storage_.removeDirectory(backup)) return BundleResult::RecoveryRequired;
  if (!storage_.removeJournal(journal) || !storage_.removeJournal(committed)) return BundleResult::RecoveryRequired;
  return BundleResult::Removed;
}

BundleResult BundleTransaction::recover(const char* id, BundleVerifier verifier, void* context) {
  char live[kPathCapacity], stage[kPathCapacity], backup[kPathCapacity], journal[kPathCapacity];
  if (!pathsFor(id, live, stage, backup, journal)) return BundleResult::InvalidId;
  char committed[kPathCapacity];
  const int markerLength = snprintf(committed, sizeof(committed), "%s.done", journal);
  if (markerLength <= 0 || static_cast<size_t>(markerLength) >= sizeof(committed)) return BundleResult::InvalidId;
  const auto j = storage_.inspect(journal);
  const auto m = storage_.inspect(committed);
  if (j == BundleEntry::Missing) {
    if (m == BundleEntry::Other) {
      uint8_t committedRecord[kRecordSize], expected[kRecordSize];
      if (!storage_.readJournal(committed, committedRecord, sizeof(committedRecord))) {
        return BundleResult::RecoveryRequired;
      }
      if (committedRecord[4] != 2) {
        return BundleResult::RecoveryRequired;
      }
      recordFor(id, true, expected, true);
      if (memcmp(committedRecord, expected, sizeof(expected)) != 0) {
        return BundleResult::RecoveryRequired;
      }
      if (storage_.inspect(live) != BundleEntry::Missing) {
        return BundleResult::RecoveryRequired;
      }
      if (storage_.inspect(stage) != BundleEntry::Missing) {
        return BundleResult::RecoveryRequired;
      }
      const auto backupEntry = storage_.inspect(backup);
      if (backupEntry != BundleEntry::Missing && backupEntry != BundleEntry::Directory)
        return BundleResult::RecoveryRequired;
      if (backupEntry == BundleEntry::Directory && !storage_.removeDirectory(backup))
        return BundleResult::RecoveryRequired;
      return storage_.removeJournal(committed) ? BundleResult::Removed : BundleResult::RecoveryRequired;
    }
    return storage_.inspect(backup) == BundleEntry::Missing && m == BundleEntry::Missing
               ? BundleResult::NothingToRecover
               : BundleResult::RecoveryRequired;
  }
  if (j != BundleEntry::Other || (m != BundleEntry::Missing && m != BundleEntry::Other))
    return BundleResult::RecoveryRequired;

  uint8_t record[kRecordSize], expected[kRecordSize];
  if (!storage_.readJournal(journal, record, sizeof(record)) || record[4] > 2) {
    return BundleResult::RecoveryRequired;
  }
  const bool removing = record[4] == 2;
  const bool hadLive = removing || record[4] == 1;
  recordFor(id, hadLive, expected, removing);
  if (memcmp(record, expected, sizeof(record)) != 0) return BundleResult::RecoveryRequired;

  const auto l = storage_.inspect(live);
  const auto s = storage_.inspect(stage);
  const auto b = storage_.inspect(backup);
  if (!validEntry(l) || !validEntry(s) || !validEntry(b)) return BundleResult::RecoveryRequired;
  const bool hasLive = l == BundleEntry::Directory;
  const bool hasStage = s == BundleEntry::Directory;
  const bool hasBackup = b == BundleEntry::Directory;
  if (hasBackup && !hadLive) return BundleResult::RecoveryRequired;

  if (m == BundleEntry::Other) {
    if (!storage_.readJournal(committed, record, sizeof(record)) || memcmp(record, expected, sizeof(record)) != 0)
      return BundleResult::RecoveryRequired;
    if (removing) {
      if (hasLive || hasStage) return BundleResult::RecoveryRequired;
      if (hasBackup && !storage_.removeDirectory(backup)) return BundleResult::RecoveryRequired;
      // Leave the commit marker until the pending journal is removed so boot
      // recovery remains possible if marker cleanup is interrupted.
      if (!storage_.removeJournal(journal) || !storage_.removeJournal(committed)) {
        return BundleResult::RecoveryRequired;
      }
      return BundleResult::Removed;
    }
    // A durable commit decision precedes backup cleanup. A partially removed
    // backup can never be restored, even if the new live tree later fails.
    if (!hasLive || hasStage || !verifier || !verifier(context, live)) return BundleResult::RecoveryRequired;
    if (hasBackup && !storage_.removeDirectory(backup)) return BundleResult::RecoveryRequired;
    if (!storage_.removeJournal(committed) || !storage_.removeJournal(journal)) {
      return BundleResult::RecoveryRequired;
    }
    return BundleResult::Ok;
  }

  if (removing) {
    if (!hadLive || hasStage) return BundleResult::RecoveryRequired;
    if (hasBackup && !hasLive) {
      if (!storage_.renameDirectory(backup, live)) return BundleResult::RecoveryRequired;
    } else if (hasBackup || !hasLive) {
      return BundleResult::RecoveryRequired;
    }
    return storage_.removeJournal(journal) ? BundleResult::RolledBack : BundleResult::RecoveryRequired;
  }

  // Before the durable commit decision, rollback must retain the entire old
  // tree. A private stage is deliberately preserved for explicit disposal or
  // re-verification, including when interrupted while clearing the journal.
  if (hasBackup && !hasLive) {
    if (!storage_.renameDirectory(backup, live)) return BundleResult::RecoveryRequired;
    return storage_.removeJournal(journal) ? BundleResult::RolledBack : BundleResult::RecoveryRequired;
  }
  if (hasStage) {
    if (hasBackup || hadLive != hasLive) return BundleResult::RecoveryRequired;
    return storage_.removeJournal(journal) ? BundleResult::RolledBack : BundleResult::RecoveryRequired;
  }
  if (!hasLive) return BundleResult::RecoveryRequired;
  if (!verifier) return BundleResult::RecoveryRequired;
  if (!verifier(context, live)) {
    if (hadLive && !hasBackup) return BundleResult::RecoveryRequired;
    if (!storage_.renameDirectory(live, stage)) return BundleResult::RecoveryRequired;
    if (hadLive && !storage_.renameDirectory(backup, live)) return BundleResult::RecoveryRequired;
    return storage_.removeJournal(journal) ? BundleResult::VerificationFailed : BundleResult::RecoveryRequired;
  }

  // Rechecking the new live tree is mandatory before deleting the previous
  // version. No further rollback after the marker has been created.
  if (!storage_.createJournal(committed, expected, sizeof(expected))) return BundleResult::RecoveryRequired;
  if (hasBackup && !storage_.removeDirectory(backup)) return BundleResult::RecoveryRequired;
  if (!storage_.removeJournal(committed) || !storage_.removeJournal(journal)) {
    return BundleResult::RecoveryRequired;
  }
  return BundleResult::Ok;
}

}  // namespace PluginHubOffline
