#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace FolioNooirSyncV1 {
constexpr uint8_t kVersion = 1;
namespace Route {
constexpr char kDiscovery[] = "/.well-known/folio-nooir/device-v1";
constexpr char kPairChallenges[] = "/api/v1/pair/challenges";
constexpr char kPairSessions[] = "/api/v1/pair/sessions";
constexpr char kDevice[] = "/api/v1/device";
constexpr char kCapabilities[] = "/api/v1/capabilities";
constexpr char kFiles[] = "/api/v1/files";
constexpr char kPendingFileGrants[] = "/api/v1/file-grants/pending";
constexpr char kFileGrantAck[] = "/api/v1/file-grants/";
constexpr char kPendingPluginActions[] = "/api/v1/plugins/actions/pending";
constexpr char kPluginActionAck[] = "/api/v1/plugins/actions/";
constexpr char kPluginPermissions[] = "/api/v1/plugins/permissions";
constexpr char kSyncSnapshot[] = "/api/v1/sync/snapshot";
constexpr char kSyncChanges[] = "/api/v1/sync/changes";
}  // namespace Route
constexpr size_t kIdBytes = 16;
constexpr size_t kDigestBytes = 32;
constexpr size_t kMaxDeviceIdBytes = 32;
constexpr size_t kMaxEntityIdBytes = 64;
constexpr size_t kMaxChangesPerBatch = 16;

enum class EntityKind : uint8_t { Progress = 1, Annotation = 2, Folder = 3, ReadingSession = 4 };
enum class Mutation : uint8_t { Upsert = 1, Tombstone = 2, Append = 3 };
enum class Ack : uint8_t { Applied = 1, Replayed = 2, Conflict = 3, Rejected = 4 };
enum class ConflictPolicy : uint8_t { ReturnBoth = 1, Tombstone = 2, AppendDeduplicateSession = 3 };

struct Change {
  std::array<uint8_t, kIdBytes> operationId{};  // Durable and unchanged across retries.
  EntityKind entity = EntityKind::Progress;
  Mutation mutation = Mutation::Upsert;
  char entityId[kMaxEntityIdBytes + 1]{};
  uint8_t entityIdLength = 0;
  uint64_t baseRevision = 0;
  std::array<uint8_t, kDigestBytes> payloadSha256{};
};

struct Batch {
  uint8_t version = kVersion;
  std::array<uint8_t, kIdBytes> requestId{};  // Same bytes on retry; body hash is server-bound.
  char deviceId[kMaxDeviceIdBytes + 1]{};
  uint8_t deviceIdLength = 0;
  uint64_t sinceCursor = 0;
  // Set only after the bounded serializer hashes the exact UTF-8 request body.
  bool hasRequestBodyDigest = false;
  std::array<uint8_t, kDigestBytes> requestBodySha256{};
  uint8_t changeCount = 0;
  std::array<Change, kMaxChangesPerBatch> changes{};
};

struct OperationAck {
  std::array<uint8_t, kIdBytes> operationId{};
  Ack result = Ack::Rejected;
  uint64_t entityRevision = 0;
};

struct BatchAck {
  std::array<uint8_t, kIdBytes> requestId{};
  std::array<uint8_t, kDigestBytes> requestBodySha256{};
  uint64_t cursor = 0;
  uint8_t ackCount = 0;
  std::array<OperationAck, kMaxChangesPerBatch> acknowledgements{};
};

enum class Validation : uint8_t {
  Ok,
  InvalidDeviceId,
  InvalidBatchId,
  InvalidCount,
  InvalidOperationId,
  InvalidEntity,
  InvalidMutation,
  DuplicateOperationId,
  CursorRollback,
  AckCountMismatch,
  UnknownAcknowledgement,
  DuplicateAcknowledgement,
  InvalidAcknowledgement,
  RequestIdMismatch,
  RequestBodyMismatch
};

bool validateBatch(const Batch& batch);
Validation validateAcknowledgement(const Batch& batch, const BatchAck& ack);
ConflictPolicy conflictPolicy(EntityKind entity);
bool sameId(const std::array<uint8_t, kIdBytes>& left, const std::array<uint8_t, kIdBytes>& right);
}  // namespace FolioNooirSyncV1
