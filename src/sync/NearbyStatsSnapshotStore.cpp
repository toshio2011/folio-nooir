#include "NearbyStatsSnapshotStore.h"

#include <Logging.h>

#include <algorithm>
#include <string>
#include <utility>

#include "SyncFiles.h"

namespace NearbyStatsSnapshotStore {
namespace {
constexpr uint8_t FILE_VERSION = 1;

bool readSnapshot(SyncFiles::Reader& reader, NearbyStatsSyncPolicy::Snapshot& snapshot) {
  return reader.string16(snapshot.sourceId, NearbyStatsSyncPolicy::MAX_SOURCE_ID_BYTES) &&
         reader.string16(snapshot.device, NearbyStatsSyncPolicy::MAX_DEVICE_NAME_BYTES) &&
         reader.string16(snapshot.counterId, NearbyStatsSyncPolicy::COUNTER_ID_BYTES) &&
         reader.pod(snapshot.sessions) && reader.pod(snapshot.seconds) && reader.pod(snapshot.pages) &&
         reader.pod(snapshot.currentStreak) && reader.pod(snapshot.longestStreak) &&
         NearbyStatsSyncPolicy::valid(snapshot);
}

bool writeSnapshot(SyncFiles::Writer& writer, const NearbyStatsSyncPolicy::Snapshot& snapshot) {
  return writer.string16(snapshot.sourceId) && writer.string16(snapshot.device) && writer.string16(snapshot.counterId) &&
         writer.pod(snapshot.sessions) && writer.pod(snapshot.seconds) && writer.pod(snapshot.pages) &&
         writer.pod(snapshot.currentStreak) && writer.pod(snapshot.longestStreak);
}

bool saveAll(const std::vector<NearbyStatsSyncPolicy::Snapshot>& snapshots) {
  if (snapshots.size() > MAX_SOURCES) return false;
  SyncFiles::Writer writer(PATH);
  const uint8_t version = FILE_VERSION;
  const uint8_t count = static_cast<uint8_t>(snapshots.size());
  if (!writer.open() || !writer.pod(version) || !writer.pod(count)) return false;
  for (const auto& snapshot : snapshots)
    if (!NearbyStatsSyncPolicy::valid(snapshot) || !writeSnapshot(writer, snapshot)) return false;
  return writer.commit();
}
}  // namespace

bool list(std::vector<NearbyStatsSyncPolicy::Snapshot>& out) {
  std::vector<NearbyStatsSyncPolicy::Snapshot> parsed;
  SyncFiles::Reader reader(PATH);
  bool missing = false;
  const auto source = reader.open(&missing);
  if (source == SyncFiles::Reader::Source::None) {
    if (!missing) {
      LOG_ERR("NSTAT", "Nearby stats snapshot store is corrupt; preserving it");
      return false;
    }
    out.clear();
    return true;
  }

  uint8_t version = 0;
  uint8_t count = 0;
  if (!reader.pod(version) || version != FILE_VERSION || !reader.pod(count) || count > MAX_SOURCES) {
    reader.close();
    return false;
  }
  parsed.reserve(count);
  for (uint8_t i = 0; i < count; ++i) {
    NearbyStatsSyncPolicy::Snapshot snapshot;
    if (!readSnapshot(reader, snapshot) ||
        std::any_of(parsed.begin(), parsed.end(), [&](const auto& saved) { return saved.sourceId == snapshot.sourceId; })) {
      reader.close();
      return false;
    }
    parsed.push_back(std::move(snapshot));
  }
  const bool complete = reader.atEnd();
  reader.close();
  if (!complete) return false;
  out = std::move(parsed);
  return true;
}

Result save(const NearbyStatsSyncPolicy::Snapshot& snapshot, const bool confirmedReplace) {
  if (!NearbyStatsSyncPolicy::valid(snapshot)) return Result::INVALID;
  std::vector<NearbyStatsSyncPolicy::Snapshot> snapshots;
  if (!list(snapshots)) return Result::STORAGE_ERROR;
  const auto existing = std::find_if(snapshots.begin(), snapshots.end(), [&](const auto& saved) {
    return saved.sourceId == snapshot.sourceId;
  });
  if (existing != snapshots.end()) {
    const auto comparison = NearbyStatsSyncPolicy::compare(*existing, snapshot);
    if (comparison == NearbyStatsSyncPolicy::Comparison::IDENTICAL) return Result::IDENTICAL;
    if (comparison == NearbyStatsSyncPolicy::Comparison::INVALID) return Result::INVALID;
    if (!confirmedReplace) {
      return comparison == NearbyStatsSyncPolicy::Comparison::COUNTER_RESET_REVIEW
                 ? Result::COUNTER_RESET_REVIEW_REQUIRED
                 : Result::UPDATE_REVIEW_REQUIRED;
    }
    *existing = snapshot;
  } else {
    if (snapshots.size() >= MAX_SOURCES) return Result::FULL;
    snapshots.push_back(snapshot);
  }
  return saveAll(snapshots) ? Result::SAVED : Result::STORAGE_ERROR;
}

bool remove(const std::string& sourceId) {
  std::vector<NearbyStatsSyncPolicy::Snapshot> snapshots;
  if (!list(snapshots)) return false;
  const auto found = std::find_if(snapshots.begin(), snapshots.end(), [&](const auto& snapshot) {
    return snapshot.sourceId == sourceId;
  });
  if (found == snapshots.end()) return true;
  snapshots.erase(found);
  return saveAll(snapshots);
}
}  // namespace NearbyStatsSnapshotStore
