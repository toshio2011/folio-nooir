#pragma once

#include "SyncV1Outbox.h"
#include "network/SyncV1Https.h"

namespace SyncV1Pending {
// Resolve before unlinking a book, then queue the ID only if unlink succeeds.
std::string bookRemovalIdentity(const std::string& path);
bool recordBookRemoval(const std::string& documentId);

// The revision source must be the last locally applied snapshot for this
// audience. Returning false leaves the dirty source pending.
using Revision = std::function<bool(SyncV1Outbox::EntityKind, std::string_view entityId, uint64_t&)>;
using OperationId = std::function<bool(std::array<uint8_t, SyncV1Outbox::kIdBytes>&)>;

// Prepare up to four bounded records from the existing dirty-book cursor.
// This never clears pending bits. A consumer must persist source-specific
// results and compare the captured value to the current store before clearing.
SyncV1Outbox::Result stage(const SyncV1Outbox::Journal& journal, const SyncV1Outbox::Identity& identity,
                           std::array<uint8_t, SyncV1Outbox::kIdBytes> requestId, uint64_t sinceCursor,
                           const Revision& revision, const OperationId& operationId);
// Uses the existing pending source to fill an empty journal, then sends the
// preserved bytes using the matching enrolled session.
SyncV1Outbox::Result send(const SyncV1Https::Session& session, const SyncV1Outbox::Journal& journal,
                          std::array<uint8_t, SyncV1Outbox::kIdBytes> requestId, uint64_t sinceCursor,
                          const Revision& revision, const OperationId& operationId, const bool* cancel = nullptr);
// Persist the exact receipt and its per-entity revisions before source
// mutations. Call while the local reader and folder writers are quiescent.
using PersistReceipt =
    std::function<bool(const SyncV1Outbox::Batch&, const SyncV1Outbox::BatchAck&, std::string_view response)>;
SyncV1Outbox::Result consume(const SyncV1Outbox::Journal& journal, const SyncV1Outbox::Identity& identity,
                             const PersistReceipt& persist);
}  // namespace SyncV1Pending
