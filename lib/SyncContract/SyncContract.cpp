#include "SyncContract.h"

namespace FolioNooirSyncV1 {
namespace {
bool nonzero(const std::array<uint8_t, kIdBytes>& id) {
  for (const auto byte : id) {
    if (byte != 0) return true;
  }
  return false;
}
bool nonzeroDigest(const std::array<uint8_t, kDigestBytes>& digest) {
  for (const auto byte : digest) {
    if (byte != 0) return true;
  }
  return false;
}
bool validToken(const char* value, const size_t length, const size_t maximum) {
  if (length == 0 || length > maximum || value[length] != '\0') return false;
  for (size_t i = 0; i < length; ++i) {
    const unsigned char ch = static_cast<unsigned char>(value[i]);
    const bool isUppercase = ch >= 'A' && ch <= 'Z';
    const bool isLowercase = ch >= 'a' && ch <= 'z';
    const bool isDigit = ch >= '0' && ch <= '9';
    const bool isAllowedPunctuation = ch == '-' || ch == '_' || ch == '.' || ch == ':';
    if (!(isUppercase || isLowercase || isDigit || isAllowedPunctuation)) {
      return false;
    }
  }
  return true;
}
bool validEntity(EntityKind entity) {
  return entity == EntityKind::Progress || entity == EntityKind::Annotation || entity == EntityKind::Folder ||
         entity == EntityKind::ReadingSession;
}
bool validMutation(EntityKind entity, Mutation mutation) {
  if (entity == EntityKind::ReadingSession) return mutation == Mutation::Append;
  return mutation == Mutation::Upsert || mutation == Mutation::Tombstone;
}
}  // namespace

bool sameId(const std::array<uint8_t, kIdBytes>& left, const std::array<uint8_t, kIdBytes>& right) {
  uint8_t difference = 0;
  for (size_t i = 0; i < left.size(); ++i) difference |= left[i] ^ right[i];
  return difference == 0;
}

bool validateBatch(const Batch& batch) {
  if (batch.version != kVersion || !validToken(batch.deviceId, batch.deviceIdLength, kMaxDeviceIdBytes)) return false;
  if (!nonzero(batch.requestId) || !nonzeroDigest(batch.requestBodySha256) || batch.changeCount == 0 ||
      batch.changeCount > kMaxChangesPerBatch)
    return false;
  for (size_t i = 0; i < batch.changeCount; ++i) {
    const auto& change = batch.changes[i];
    if (!nonzero(change.operationId) || !validToken(change.entityId, change.entityIdLength, kMaxEntityIdBytes) ||
        !validEntity(change.entity) || !validMutation(change.entity, change.mutation)) {
      return false;
    }
    for (size_t j = 0; j < i; ++j) {
      if (sameId(change.operationId, batch.changes[j].operationId)) return false;
    }
  }
  return true;
}

Validation validateAcknowledgement(const Batch& batch, const BatchAck& ack) {
  if (!validateBatch(batch)) return Validation::InvalidAcknowledgement;
  if (!sameId(batch.requestId, ack.requestId)) return Validation::RequestIdMismatch;
  if (batch.requestBodySha256 != ack.requestBodySha256) return Validation::RequestBodyMismatch;
  if (ack.cursor < batch.sinceCursor) return Validation::CursorRollback;
  if (ack.ackCount != batch.changeCount || ack.ackCount > kMaxChangesPerBatch) return Validation::AckCountMismatch;
  std::array<bool, kMaxChangesPerBatch> matched{};
  for (size_t i = 0; i < ack.ackCount; ++i) {
    const auto& response = ack.acknowledgements[i];
    if (response.result != Ack::Applied && response.result != Ack::Replayed && response.result != Ack::Conflict &&
        response.result != Ack::Rejected) {
      return Validation::InvalidAcknowledgement;
    }
    bool found = false;
    for (size_t j = 0; j < batch.changeCount; ++j) {
      if (sameId(response.operationId, batch.changes[j].operationId)) {
        if (matched[j]) return Validation::DuplicateAcknowledgement;
        matched[j] = true;
        found = true;
        break;
      }
    }
    if (!found) return Validation::UnknownAcknowledgement;
  }
  return Validation::Ok;
}

ConflictPolicy conflictPolicy(EntityKind entity) {
  switch (entity) {
    case EntityKind::Annotation:
      return ConflictPolicy::ReturnBoth;
    case EntityKind::Folder:
      return ConflictPolicy::Tombstone;
    case EntityKind::ReadingSession:
      return ConflictPolicy::AppendDeduplicateSession;
    case EntityKind::Progress:
      return ConflictPolicy::ReturnBoth;
  }
  return ConflictPolicy::ReturnBoth;
}
}  // namespace FolioNooirSyncV1
