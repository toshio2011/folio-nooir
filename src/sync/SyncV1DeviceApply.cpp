#include "SyncV1DeviceApply.h"

#include <HalStorage.h>

#include "RecentBooksStore.h"
#include "SyncFiles.h"
#include "SyncIds.h"
#include "SyncPending.h"
#include "network/NearbyTransferPolicy.h"
#include "util/ClipFile.h"

namespace SyncV1DeviceApply {
namespace {
using namespace SyncV1Snapshot;
constexpr char kCheckpoint[] = "/.crosspoint/sync_v1_cursor";
constexpr char kFolders[] = "/.crosspoint/sync_v1_folders";

bool applyClippings(const std::string& path, const Event& event) {
  if (event.mutation == Mutation::Tombstone) return event.payload.size() == 0 && ClipFile::applySynced(path, {}, {});
  const auto items = event.payload["items"].as<JsonArrayConst>();
  if (event.payload.size() != 1 || items.isNull() || items.size() > ClipFile::MAX_CLIPPINGS_PER_BOOK) return false;
  std::vector<ClippingEntry> clippings;
  std::vector<std::string> notes;
  clippings.reserve(items.size());
  notes.reserve(items.size());
  for (auto item : items) {
    const bool range = item["firstWord"].is<uint16_t>() && item["lastWord"].is<uint16_t>();
    const auto text = item["text"].as<JsonString>(), note = item["note"].as<JsonString>();
    if (item.size() != (range ? 9u : 7u) || !item["dateKey"].is<uint32_t>() || !item["page"].is<uint16_t>() ||
        !item["spineIndex"].is<uint16_t>() || !item["progressBasisPoints"].is<uint16_t>() ||
        item["progressBasisPoints"].as<unsigned>() > 10000 || !item["isPageAnnotation"].is<bool>() || text.isNull() ||
        text.size() > ClipFile::MAX_CLIPPING_TEXT_BYTES || note.isNull() || note.size() > ClipFile::MAX_NOTE_BYTES)
      return false;
    ClippingEntry clipping;
    clipping.dateKey = item["dateKey"].as<uint32_t>();
    clipping.page = item["page"].as<uint16_t>();
    clipping.spineIndex = item["spineIndex"].as<uint16_t>();
    clipping.percentage = item["progressBasisPoints"].as<uint16_t>() / 10000.0f;
    clipping.isPageAnnotation = item["isPageAnnotation"].as<bool>();
    clipping.hasWordRange = range;
    if (range) {
      clipping.firstWord = item["firstWord"].as<uint16_t>();
      clipping.lastWord = item["lastWord"].as<uint16_t>();
      if (clipping.firstWord > clipping.lastWord) return false;
    }
    clipping.text.assign(text.c_str(), text.size());
    notes.emplace_back(note.c_str(), note.size());
    clippings.push_back(std::move(clipping));
  }
  return ClipFile::applySynced(path, clippings, notes);
}

bool applyFolder(const Event& event, const std::string& audience) {
  const bool tombstone = event.mutation == Mutation::Tombstone;
  std::string folder;
  if (tombstone) {
    if (event.payload.size()) return false;
  } else {
    const auto value = event.payload["folder"].as<JsonString>();
    if (event.payload.size() != 1 || value.isNull() ||
        !NearbyTransferPolicy::safeFolderPath(std::string_view(value.c_str(), value.size())))
      return false;
    folder.assign(value.c_str(), value.size());
  }
  // Membership is logical. A remote tombstone never deletes a local book.
  if (!Storage.ensureDirectoryExists(kFolders)) return false;
  const auto file = std::string(kFolders) + "/" + std::string(event.id);
  SyncFiles::Writer writer(file.c_str());
  return writer.open() && writer.pod(uint8_t{1}) && writer.string16(audience) && writer.pod(event.revision) &&
         writer.pod(tombstone) && writer.string16(folder) && writer.commit();
}

bool applyEvent(const Event& event, const std::string& audience) {
  if (event.id.size() != 32 || event.id.find_first_not_of("0123456789abcdef") != std::string_view::npos) return false;
  struct Match {
    std::string_view id;
    std::string path;
    bool ambiguous = false;
  } match{event.id};
  const auto visit = [](const uint8_t (&id)[16], const std::string& path, void* context) {
    constexpr char digits[] = "0123456789abcdef";
    char text[32];
    for (size_t i = 0; i < 16; ++i) {
      text[i * 2] = digits[id[i] >> 4];
      text[i * 2 + 1] = digits[id[i] & 15];
    }
    auto& match = *static_cast<Match*>(context);
    if (match.id == std::string_view(text, sizeof(text)) && Storage.exists(path.c_str())) {
      match.ambiguous = !match.path.empty();
      match.path = path;
    }
    return !match.ambiguous;
  };
  const bool index = SyncIds::forEach(visit, &match);
  if (match.ambiguous || (event.entity != EntityKind::Folder && (!index || match.path.empty()))) return false;

  const uint8_t relevant = event.entity == EntityKind::Progress ? SyncPending::PROGRESS_BIT
                           : event.entity == EntityKind::Annotation
                               ? SyncPending::CLIPPINGS_BIT
                               : SyncPending::FOLDER_BIT | SyncPending::FOLDER_REMOVED_BIT;
  SyncPending::Cursor cursor;
  if (!cursor.begin()) return false;
  for (std::string path;;) {
    uint8_t mask = 0;
    const auto step = cursor.next(path, mask);
    if (step == SyncPending::Cursor::Step::Error) return false;
    if (step == SyncPending::Cursor::Step::Done) break;
    if ((mask & relevant) &&
        ((!match.path.empty() && path == match.path) ||
         ((mask & SyncPending::FOLDER_REMOVED_BIT) && SyncPending::folderRemovalId(path) == event.id)))
      return false;
  }
  cursor.end();

  if (event.entity == EntityKind::Folder) return applyFolder(event, audience);
  if (event.entity == EntityKind::Annotation) return applyClippings(match.path, event);
  if (event.entity != EntityKind::Progress) return false;
  if (event.mutation == Mutation::Tombstone)
    return event.payload.size() == 0 && RECENT_BOOKS.applySyncedPercent(match.path, 0);
  return event.payload.size() == 1 && event.payload["percent"].is<uint8_t>() &&
         RECENT_BOOKS.applySyncedPercent(match.path, event.payload["percent"].as<uint8_t>());
}
}  // namespace

SyncV1Snapshot::Result pullOne(const SyncV1Https::Session& session, const bool* cancel) {
  if (!session.mayPull) return SyncV1Snapshot::Result::Invalid;
  const auto audience = session.baseUrl + "/" + session.accountId;
  return SyncV1Snapshot::syncPage(
      kCheckpoint, {session.deviceId, audience},
      [&](uint64_t cursor, const SyncV1Outbox::WriteResponse& receive) {
        return SyncV1Https::fetchSnapshot(session, cursor, receive, cancel);
      },
      [&](const Event& event) { return applyEvent(event, audience); });
}
}  // namespace SyncV1DeviceApply
