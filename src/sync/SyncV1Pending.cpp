#include "SyncV1Pending.h"

#include <ArduinoJson.h>
#include <KOReaderCredentialStore.h>
#include <KOReaderDocumentId.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <new>

#include "RecentBooksStore.h"
#include "SyncPending.h"
#include "network/NearbyTransferPolicy.h"
#include "util/ClipFile.h"

namespace SyncV1Pending {
namespace {
using namespace SyncV1Outbox;

constexpr size_t kStageLimit = 4;
constexpr size_t kMaxCollectedBytes = 16 * 1024;

bool makeProgress(const std::string& path, JsonObject output) {
  const auto recent = RECENT_BOOKS.getDataFromBook(path);
  if (recent.path != path || recent.progressPercent > 100) return false;
  output["percent"] = recent.progressPercent;
  return true;
}

bool makeAnnotations(const std::string& path, JsonObject output) {
  // Bound the total before retaining a full batch of JSON. Oversized books
  // stay dirty for manual handoff rather than losing annotations.
  JsonArray rows = output["items"].to<JsonArray>();
  for (size_t index = 0; index < ClipFile::MAX_CLIPPINGS_PER_BOOK; ++index) {
    std::vector<ClippingEntry> clippings;
    std::vector<std::string> notes;
    size_t count = 0;
    if (!ClipFile::loadPage(path, index, 1, clippings, notes, count)) return false;
    if (index >= count) break;
    if (clippings.size() != 1 || notes.size() != 1) return false;
    const auto& entry = clippings.front();
    if (!std::isfinite(entry.percentage)) return false;
    JsonObject row = rows.add<JsonObject>();
    row["dateKey"] = entry.dateKey;
    if (entry.hasWordRange) row["firstWord"] = entry.firstWord;
    row["isPageAnnotation"] = entry.isPageAnnotation;
    if (entry.hasWordRange) row["lastWord"] = entry.lastWord;
    row["note"] = notes.front();
    row["page"] = entry.page;
    row["progressBasisPoints"] = static_cast<uint32_t>(std::lround(std::clamp(entry.percentage, 0.0f, 1.0f) * 10000));
    row["spineIndex"] = entry.spineIndex;
    row["text"] = entry.text;
    if (measureJson(output) > kMaxPayloadBytes) return false;
  }
  return true;
}

bool makeMembership(const std::string& path, JsonObject output) {
  const auto slash = path.find_last_of('/');
  if (slash == std::string::npos) return false;
  const auto folder = slash ? path.substr(0, slash) : "/";
  if (!NearbyTransferPolicy::safeFolderPath(folder)) return false;
  output["folder"] = folder;
  return true;
}

bool capture(EntityKind kind, const std::string& path, std::string& payload) {
  JsonDocument document;
  JsonObject row = document.to<JsonObject>();
  bool valid = false;
  switch (kind) {
    case EntityKind::Progress:
      valid = makeProgress(path, row);
      break;
    case EntityKind::Annotation:
      valid = makeAnnotations(path, row);
      break;
    case EntityKind::Folder:
      valid = makeMembership(path, row);
      break;
    default:
      return false;
  }
  if (!valid || document.overflowed() || measureJson(document) > kMaxPayloadBytes) return false;
  serializeJson(document, payload);
  return !payload.empty();
}
std::string documentId(const std::string& path) {
  return KOREADER_STORE.getMatchMethod() == DocumentMatchMethod::FILENAME
             ? KOReaderDocumentId::calculateFromFilename(path)
             : KOReaderDocumentId::calculate(path);
}

uint8_t bitFor(EntityKind kind, Mutation mutation = Mutation::Upsert) {
  switch (kind) {
    case EntityKind::Progress:
      return SyncPending::PROGRESS_BIT;
    case EntityKind::Annotation:
      return SyncPending::CLIPPINGS_BIT;
    case EntityKind::Folder:
      return mutation == Mutation::Tombstone ? SyncPending::FOLDER_REMOVED_BIT : SyncPending::FOLDER_BIT;
    default:
      return 0;
  }
}
}  // namespace

std::string bookRemovalIdentity(const std::string& path) {
  if (!KOREADER_STORE.hasCredentials() || !NearbyTransferPolicy::supportedBookName(path)) return {};
  return documentId(path);
}

bool recordBookRemoval(const std::string& id) { return id.empty() || SyncPending::markFolderRemoval(id); }

Result stage(const Journal& journal, const Identity& identity, std::array<uint8_t, kIdBytes> requestId,
             uint64_t sinceCursor, const Revision& revision, const OperationId& operationId) {
  if (identity.deviceId.empty() || identity.deviceId.size() > kMaxDeviceIdBytes || !revision || !operationId)
    return Result::Invalid;
  auto batch = std::unique_ptr<Batch>(new (std::nothrow) Batch);
  if (!batch) return Result::StorageError;
  batch->requestId = requestId;
  batch->sinceCursor = sinceCursor;
  batch->deviceIdLength = identity.deviceId.size();
  std::memcpy(batch->deviceId, identity.deviceId.data(), identity.deviceId.size());

  std::array<std::string, kStageLimit> payloads;
  size_t total = 0;
  SyncPending::Cursor cursor;
  if (!cursor.begin()) return Result::StorageError;
  for (std::string path; batch->changeCount < kStageLimit;) {
    uint8_t mask = 0;
    const auto step = cursor.next(path, mask);
    if (step == SyncPending::Cursor::Step::Error) return Result::StorageError;
    if (step == SyncPending::Cursor::Step::Done) break;
    const bool removed = mask & SyncPending::FOLDER_REMOVED_BIT;
    const auto id = removed ? SyncPending::folderRemovalId(path) : documentId(path);
    if (id.size() != 32) continue;
    const auto add = [&](EntityKind kind) {
      if (batch->changeCount == kStageLimit) return;
      auto& change = batch->changes[batch->changeCount];
      if (!revision(kind, id, change.baseRevision)) return;
      auto& payload = payloads[batch->changeCount];
      payload.clear();
      if (removed) payload = "{}";
      if ((!removed && !capture(kind, path, payload)) || payload.size() > kMaxCollectedBytes - total ||
          !operationId(change.operationId))
        return;
      change.entity = kind;
      change.mutation = removed ? Mutation::Tombstone : Mutation::Upsert;
      change.entityIdLength = id.size();
      std::memcpy(change.entityId, id.c_str(), id.size() + 1);
      total += payload.size();
      ++batch->changeCount;
    };
    if (mask & SyncPending::PROGRESS_BIT) add(EntityKind::Progress);
    if (mask & SyncPending::CLIPPINGS_BIT) add(EntityKind::Annotation);
    if (mask & (SyncPending::FOLDER_BIT | SyncPending::FOLDER_REMOVED_BIT)) add(EntityKind::Folder);
  }
  cursor.end();
  if (!batch->changeCount) return Result::Empty;
  return journal.prepare(identity, *batch, [&](size_t index) { return std::string_view(payloads[index]); });
}
Result send(const SyncV1Https::Session& session, const Journal& journal, std::array<uint8_t, kIdBytes> requestId,
            uint64_t sinceCursor, const Revision& revision, const OperationId& operationId, const bool* cancel) {
  if (!session.mayPush || (cancel && *cancel)) return Result::Invalid;
  const auto attempted = SyncV1Https::sendChanges(session, journal, cancel);
  if (attempted != Result::Empty) return attempted;
  const auto audience = session.baseUrl + "/" + session.accountId;
  const auto staged = stage(journal, {session.deviceId, audience}, requestId, sinceCursor, revision, operationId);
  if (staged != Result::Ready && staged != Result::Pending) return staged;
  return SyncV1Https::sendChanges(session, journal, cancel);
}
Result consume(const Journal& journal, const Identity& identity, const PersistReceipt& persist) {
  if (!persist) return Result::Invalid;
  auto batch = std::unique_ptr<Batch>(new (std::nothrow) Batch);
  auto ack = std::unique_ptr<BatchAck>(new (std::nothrow) BatchAck);
  if (!batch || !ack) return Result::StorageError;
  std::string response;
  const auto loaded = journal.results(identity, *batch, *ack, response);
  if (loaded != Result::Recorded) return loaded;
  if (batch->changeCount > kStageLimit) return Result::Invalid;

  std::string sent;
  const auto captured = journal.readRequest(identity, [&](const uint8_t* data, size_t size) {
    constexpr size_t kOverhead = 2048;
    if (size > kMaxCollectedBytes + kOverhead - sent.size()) return false;
    sent.append(reinterpret_cast<const char*>(data), size);
    return true;
  });
  if (captured != Result::Ready) return captured;
  JsonDocument request;
  if (deserializeJson(request, sent, DeserializationOption::NestingLimit(12))) return Result::Invalid;
  const auto operations = request["changes"].as<JsonArrayConst>();
  if (operations.size() != batch->changeCount) return Result::Invalid;
  if (!persist(*batch, *ack, response)) return Result::StorageError;

  bool retained = false;
  std::array<std::string, kStageLimit> paths;
  std::array<bool, kStageLimit> ambiguous{};
  SyncPending::Cursor cursor;
  if (!cursor.begin()) return Result::StorageError;
  for (std::string path;;) {
    uint8_t mask = 0;
    const auto step = cursor.next(path, mask);
    if (step == SyncPending::Cursor::Step::Error) return Result::StorageError;
    if (step == SyncPending::Cursor::Step::Done) break;
    const auto id = (mask & SyncPending::FOLDER_REMOVED_BIT) ? SyncPending::folderRemovalId(path) : documentId(path);
    for (size_t i = 0; i < batch->changeCount; ++i) {
      const auto& change = batch->changes[i];
      if (id != change.entityId || !(mask & bitFor(change.entity, change.mutation))) continue;
      if (!paths[i].empty()) ambiguous[i] = true;
      paths[i] = path;
    }
  }
  cursor.end();
  for (size_t i = 0; i < batch->changeCount; ++i) {
    const auto outcome = ack->acknowledgements[i].result;
    if (outcome != Ack::Applied && outcome != Ack::Replayed) {
      // Keep both the transmitted value and peer's current value until the
      // caller resolves or durably archives this conflict or rejection.
      retained = true;
      continue;
    }
    const auto& change = batch->changes[i];
    if (ambiguous[i] || paths[i].empty()) continue;
    std::string current, previous;
    if (change.mutation == Mutation::Tombstone)
      current = "{}";
    else if (!capture(change.entity, paths[i], current))
      continue;
    serializeJson(operations[i]["payload"], previous);
    if (current != previous) continue;
    if (!SyncPending::clearExisting(paths[i], bitFor(change.entity, change.mutation))) return Result::StorageError;
  }
  return retained ? Result::Recorded : journal.retire(identity, *ack);
}
}  // namespace SyncV1Pending
