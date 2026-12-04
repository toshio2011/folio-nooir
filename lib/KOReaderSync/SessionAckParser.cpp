#include "SessionAckParser.h"

#include <ArduinoJson.h>

#include <algorithm>
#include <utility>

namespace KOReaderSessionAckParser {
namespace {
bool validId(const char* id, std::string& output) {
  if (!id) return false;
  size_t length = 0;
  while (id[length] && length <= 64) ++length;
  if (!length || length > 64) return false;
  for (size_t i = 0; i < length; ++i) {
    const char ch = id[i];
    if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' ||
          ch == '-'))
      return false;
  }
  output.assign(id, length);
  return true;
}
}  // namespace

Result parse(const char* json, const size_t length, std::vector<std::string>& acknowledged,
             std::vector<KOReaderRejectedSession>& rejected) {
  if (!json || !length || length > MAX_RESPONSE_BYTES) return Result::INVALID_SCHEMA;
  JsonDocument document;
  if (deserializeJson(document, json, length)) return Result::INVALID_JSON;

  const JsonArrayConst ids = document["accepted_session_ids"].as<JsonArrayConst>();
  if (ids.isNull() || ids.size() > MAX_IDS) return Result::INVALID_SCHEMA;
  std::vector<std::string> parsedIds;
  parsedIds.reserve(ids.size());
  for (const JsonVariantConst value : ids) {
    if (!value.is<const char*>()) return Result::INVALID_SCHEMA;
    std::string id;
    if (!validId(value.as<const char*>(), id) || std::find(parsedIds.begin(), parsedIds.end(), id) != parsedIds.end())
      return Result::INVALID_SCHEMA;
    parsedIds.push_back(std::move(id));
  }

  std::vector<KOReaderRejectedSession> parsedRefused;
  const JsonVariantConst refusedValue = document["refused"];
  if (!refusedValue.isNull() && !refusedValue.is<JsonArrayConst>()) return Result::INVALID_SCHEMA;
  const JsonArrayConst refused = refusedValue.as<JsonArrayConst>();
  if (!refused.isNull()) {
    if (refused.size() > MAX_IDS) return Result::INVALID_SCHEMA;
    parsedRefused.reserve(refused.size());
    for (const JsonVariantConst value : refused) {
      if (!value.is<JsonObjectConst>()) return Result::INVALID_SCHEMA;
      const JsonObjectConst item = value.as<JsonObjectConst>();
      std::string id;
      if (!validId(item["id"].as<const char*>(), id) ||
          std::find(parsedIds.begin(), parsedIds.end(), id) == parsedIds.end())
        return Result::INVALID_SCHEMA;
      const char* reason = item["reason"].as<const char*>();
      if (!reason) return Result::INVALID_SCHEMA;
      const std::string reasonValue(reason);
      if (reasonValue != "invalid" && reasonValue != "future" && reasonValue != "conflict")
        return Result::INVALID_SCHEMA;
      const auto duplicate = std::find_if(parsedRefused.begin(), parsedRefused.end(), [&](const auto& prior) {
        return prior.id == id;
      });
      if (duplicate != parsedRefused.end()) return Result::INVALID_SCHEMA;
      parsedRefused.push_back({std::move(id), reasonValue});
    }
  }

  acknowledged.swap(parsedIds);
  rejected.swap(parsedRefused);
  return Result::OK;
}
}  // namespace KOReaderSessionAckParser
