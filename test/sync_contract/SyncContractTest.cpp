#include <cassert>
#include <cstring>

#include "SyncContract.h"
using namespace FolioNooirSyncV1;
static Batch validBatch() {
  Batch b{};
  b.requestId[0] = 1;
  b.sinceCursor = 4;
  b.hasRequestBodyDigest = true;
  b.requestBodySha256[0] = 0xA5;
  std::strcpy(b.deviceId, "x4:00:11:22:33:44");
  b.deviceIdLength = std::strlen(b.deviceId);
  b.changeCount = 2;
  b.changes[0].operationId[0] = 2;
  b.changes[0].entityId[0] = 'b';
  b.changes[0].entityIdLength = 1;
  b.changes[1].operationId[0] = 3;
  b.changes[1].entity = EntityKind::Annotation;
  b.changes[1].entityId[0] = 'a';
  b.changes[1].entityIdLength = 1;
  return b;
}
int main() {
  auto b = validBatch();
  assert(validateBatch(b));
  auto missingBodyDigest = b;
  missingBodyDigest.hasRequestBodyDigest = false;
  missingBodyDigest.requestBodySha256 = {};
  assert(!validateBatch(missingBodyDigest));
  b.changes[1].operationId = b.changes[0].operationId;
  assert(!validateBatch(b));
  b = validBatch();
  b.changes[1].mutation = Mutation::Append;
  assert(!validateBatch(b));
  b = validBatch();
  b.changes[1].mutation = Mutation::Tombstone;
  assert(validateBatch(b));
  BatchAck a{};
  a.requestId = b.requestId;
  a.requestBodySha256 = b.requestBodySha256;
  a.cursor = 9;
  a.ackCount = 2;
  a.acknowledgements[0].operationId = b.changes[1].operationId;
  a.acknowledgements[1].operationId = b.changes[0].operationId;
  assert(validateAcknowledgement(b, a) == Validation::Ok);
  a.ackCount = 1;
  assert(validateAcknowledgement(b, a) == Validation::AckCountMismatch);
  a.ackCount = 2;
  a.requestId[0] ^= 1;
  assert(validateAcknowledgement(b, a) == Validation::RequestIdMismatch);
  a.requestId = b.requestId;
  a.requestBodySha256[0] ^= 1;
  assert(validateAcknowledgement(b, a) == Validation::RequestBodyMismatch);
  a.requestBodySha256 = b.requestBodySha256;
  a.ackCount = 2;
  a.cursor = 0;
  assert(validateAcknowledgement(b, a) == Validation::CursorRollback);
  a.cursor = 9;
  a.acknowledgements[1].operationId = a.acknowledgements[0].operationId;
  assert(validateAcknowledgement(b, a) == Validation::DuplicateAcknowledgement);
  assert(conflictPolicy(EntityKind::Annotation) == ConflictPolicy::ReturnBoth);
  assert(conflictPolicy(EntityKind::Folder) == ConflictPolicy::Tombstone);
  assert(conflictPolicy(EntityKind::ReadingSession) == ConflictPolicy::AppendDeduplicateSession);
}
