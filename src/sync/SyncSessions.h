#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "KOReaderSyncClient.h"

namespace SyncSessions {
constexpr const char* PATH = "/.crosspoint/sync_sessions.bin";
constexpr size_t MAX_PENDING = 64;
constexpr size_t MAX_BATCH = 20;

// Capture one measured reader interval at the existing shared BookStateStore
// exit/save point. A missing or untrusted wall clock keeps the legacy
// aggregate counters but does not manufacture a dated session.
bool recordBookSession(const std::string& path, uint32_t seconds);

// Upload at most the bounded outbox, clearing only session IDs explicitly
// acknowledged by CrossPoint. A retry after an interrupted clear is safe.
KOReaderSyncClient::Error uploadPending();
size_t pendingCount();
}  // namespace SyncSessions
