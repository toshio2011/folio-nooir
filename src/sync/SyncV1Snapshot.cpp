#include "SyncV1Snapshot.h"

#include <algorithm>
#include <limits>
#include <vector>

#include "SyncFiles.h"

namespace SyncV1Snapshot {
namespace {
constexpr uint8_t kCheckpointVersion = 1;
constexpr size_t kMaxResponse = 10 * 1024;

bool decimal(JsonVariantConst value, uint64_t& result) {
  if (!value.is<const char*>()) return false;
  const auto text = value.as<JsonString>();
  if (!text.size() || text.size() > 20 || (text.size() > 1 && text.c_str()[0] == '0')) return false;
  result = 0;
  for (const char c : std::string_view(text.c_str(), text.size())) {
    if (c < '0' || c > '9' || result > (std::numeric_limits<uint64_t>::max() - (c - '0')) / 10) return false;
    result = result * 10 + (c - '0');
  }
  return true;
}

// v1 entity schemas use ASCII member names and integer values. ArduinoJson
// emits strings in UTF-8; sort members before hashing the payload bytes.
struct JsonAppend {
  std::string& output;
  bool overflow = false;
  size_t write(uint8_t byte) { return write(&byte, 1); }
  size_t write(const uint8_t* bytes, size_t count) {
    if (output.size() > SyncV1Outbox::kMaxPayloadBytes || count > SyncV1Outbox::kMaxPayloadBytes - output.size()) {
      overflow = true;
      return 0;
    }
    output.append(reinterpret_cast<const char*>(bytes), count);
    return count;
  }
};

bool canonical(JsonVariantConst value, std::string& output) {
  if (value.is<JsonObjectConst>()) {
    std::vector<JsonPairConst> members;
    const auto object = value.as<JsonObjectConst>();
    members.reserve(object.size());
    for (auto pair : object) {
      const std::string_view key(pair.key().c_str(), pair.key().size());
      for (char c : key)
        if (c < ' ' || c > '~') return false;
      members.push_back(pair);
    }
    std::sort(members.begin(), members.end(), [](const auto& a, const auto& b) {
      return std::string_view(a.key().c_str()) < std::string_view(b.key().c_str());
    });
    output.push_back('{');
    bool first = true;
    for (const auto& member : members) {
      if (!first) output.push_back(',');
      first = false;
      JsonDocument key;
      key.set(member.key().c_str());
      JsonAppend append{output};
      serializeJson(key, append);
      if (append.overflow) return false;
      output.push_back(':');
      if (!canonical(member.value(), output)) return false;
    }
    output.push_back('}');
  } else if (value.is<JsonArrayConst>()) {
    output.push_back('[');
    bool first = true;
    for (auto item : value.as<JsonArrayConst>()) {
      if (!first) output.push_back(',');
      first = false;
      if (!canonical(item, output)) return false;
    }
    output.push_back(']');
  } else {
    constexpr int64_t kMaxSafeInteger = 9007199254740991;
    if (value.is<int64_t>()) {
      if (value.as<int64_t>() < -kMaxSafeInteger || value.as<int64_t>() > kMaxSafeInteger) return false;
    } else if (!value.is<const char*>() && !value.is<bool>() && !value.isNull()) {
      return false;
    }
    JsonAppend append{output};
    serializeJson(value, append);
    if (append.overflow) return false;
  }
  return output.size() <= SyncV1Outbox::kMaxPayloadBytes;
}

bool decodeEvent(JsonObjectConst input, Event& output) {
  if (input.size() != 7 || !decimal(input["sequence"], output.sequence) ||
      !decimal(input["entityRevision"], output.revision) || !output.revision || !input["entityId"].is<const char*>() ||
      !input["payloadSha256"].is<const char*>())
    return false;
  const auto id = input["entityId"].as<JsonString>();
  output.id = std::string_view(id.c_str(), id.size());
  if (output.id.empty() || output.id.size() > kMaxEntityIdBytes ||
      output.id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789._:-") !=
          std::string_view::npos)
    return false;
  const auto entity = input["entity"];
  if (entity == "progress")
    output.entity = EntityKind::Progress;
  else if (entity == "annotation")
    output.entity = EntityKind::Annotation;
  else if (entity == "folder")
    output.entity = EntityKind::Folder;
  else if (entity == "reading_session")
    output.entity = EntityKind::ReadingSession;
  else
    return false;

  const auto mutation = input["mutation"];
  if (output.entity == EntityKind::ReadingSession) {
    if (mutation != "append") return false;
    output.mutation = Mutation::Append;
  } else if (mutation == "upsert")
    output.mutation = Mutation::Upsert;
  else if (mutation == "tombstone")
    output.mutation = Mutation::Tombstone;
  else
    return false;
  output.payload = input["payload"].as<JsonObjectConst>();
  std::string sorted;
  return !output.payload.isNull() && canonical(input["payload"], sorted) &&
         SyncV1Outbox::matchesSha256(sorted, input["payloadSha256"].as<const char*>());
}
}  // namespace

Result syncPage(const char* checkpoint, const SyncV1Outbox::Identity& identity, const Pull& pull, const Apply& apply) {
  if (!checkpoint || identity.deviceId.empty() || identity.deviceId.size() > kMaxDeviceIdBytes ||
      identity.audience.empty() || identity.audience.size() > 256 || !pull || !apply)
    return Result::Invalid;
  SyncFiles::Reader reader(checkpoint);
  uint64_t cursor = 0;
  bool missing = false;
  if (reader.open(&missing) != SyncFiles::Reader::Source::None) {
    uint8_t version = 0;
    std::string audience, device;
    if (!reader.pod(version) || version != kCheckpointVersion || !reader.string16(audience, 256) ||
        !reader.string16(device, kMaxDeviceIdBytes) || !reader.pod(cursor) || !reader.atEnd())
      return Result::StorageError;
    if (audience != identity.audience || device != identity.deviceId) return Result::Invalid;
  } else if (!missing)
    return Result::StorageError;
  reader.close();

  std::string response;
  bool oversized = false;
  if (!pull(cursor,
            [&](const uint8_t* bytes, size_t size) {
              if (size > kMaxResponse - response.size()) {
                oversized = true;
                return false;
              }
              response.append(reinterpret_cast<const char*>(bytes), size);
              return true;
            }) ||
      oversized)
    return Result::NetworkError;
  JsonDocument page;
  uint64_t from = 0, to = 0;
  if (deserializeJson(page, response, DeserializationOption::NestingLimit(12)) || page.size() != 5 ||
      page["schema"] != "nooir.sync.snapshot.v1" || !decimal(page["fromCursor"], from) ||
      !decimal(page["cursor"], to) || from != cursor || to < from || !page["hasMore"].is<bool>())
    return Result::Invalid;
  const auto changes = page["changes"].as<JsonArrayConst>();
  const bool more = page["hasMore"].as<bool>();
  if (changes.isNull() || changes.size() > 1) return Result::Invalid;
  if (changes.size() == 0) return from == to && !more ? Result::Applied : Result::Invalid;
  Event event{};
  if (!decodeEvent(changes[0].as<JsonObjectConst>(), event) || event.sequence <= from || event.sequence != to)
    return Result::Invalid;
  if (!apply(event)) return Result::Conflict;

  SyncFiles::Writer writer(checkpoint);
  if (!writer.open() || !writer.pod(kCheckpointVersion) || !writer.string16(std::string(identity.audience)) ||
      !writer.string16(std::string(identity.deviceId)) || !writer.pod(to) || !writer.commit())
    return Result::StorageError;
  return more ? Result::More : Result::Applied;
}
}  // namespace SyncV1Snapshot
