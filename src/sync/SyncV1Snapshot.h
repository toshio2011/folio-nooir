#pragma once

#include <ArduinoJson.h>

#include "SyncV1Outbox.h"

namespace SyncV1Snapshot {
using namespace FolioNooirSyncV1;

enum class Result { Applied, More, Invalid, Conflict, StorageError, NetworkError };
struct Event {
  uint64_t sequence;
  EntityKind entity;
  Mutation mutation;
  std::string_view id;
  uint64_t revision;
  JsonObjectConst payload;
};

// The callback must be durable and idempotent for each revision. A conflict
// stops the cursor so neither the remote update nor a local edit is lost.
using Apply = std::function<bool(const Event&)>;
using Pull = std::function<bool(uint64_t cursor, const SyncV1Outbox::WriteResponse&)>;

Result syncPage(const char* checkpoint, const SyncV1Outbox::Identity& identity, const Pull& pull, const Apply& apply);
}  // namespace SyncV1Snapshot
