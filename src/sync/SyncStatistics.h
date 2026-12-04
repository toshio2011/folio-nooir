#pragma once

#include "KOReaderSyncClient.h"

namespace SyncStatistics {
// Upload one global snapshot when the independent What to Sync switch is on.
// Per-book counters and measured-session records are separate follow-up slices.
KOReaderSyncClient::Error uploadGlobalSnapshot();
}  // namespace SyncStatistics
