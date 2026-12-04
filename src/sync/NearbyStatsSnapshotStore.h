#pragma once

#include <cstddef>
#include <vector>

#include "network/NearbyStatsSyncPolicy.h"

namespace NearbyStatsSnapshotStore {
constexpr const char* PATH = "/.crosspoint/nearby_stats.bin";
constexpr size_t MAX_SOURCES = 8;

enum class Result : uint8_t {
  SAVED,
  IDENTICAL,
  UPDATE_REVIEW_REQUIRED,
  COUNTER_RESET_REVIEW_REQUIRED,
  FULL,
  INVALID,
  STORAGE_ERROR,
};

// Loads a bounded list of snapshots by source identity. `out` remains intact
// if the primary and recovery copy are both invalid.
bool list(std::vector<NearbyStatsSyncPolicy::Snapshot>& out);

// New sources are stored separately from local stats. Updating one source is
// rejected until the caller passes the user's explicit Replace decision.
Result save(const NearbyStatsSyncPolicy::Snapshot& snapshot, bool confirmedReplace = false);
// Removes one explicitly selected source snapshot through the same atomic
// replacement path. This lets the user reclaim a bounded slot without
// touching local ReadingStatsStore data.
bool remove(const std::string& sourceId);
}  // namespace NearbyStatsSnapshotStore
