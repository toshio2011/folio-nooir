#include "ProgressChangeFeed.h"

#include <ArduinoJson.h>
#include <Memory.h>

#include <cmath>
#include <cstring>

namespace KOReaderProgressChangeFeed {
namespace {
bool identifierByte(const unsigned char value) {
  return (value >= 'a' && value <= 'z') || (value >= 'A' && value <= 'Z') || (value >= '0' && value <= '9') ||
         value == '.' || value == '_' || value == '-';
}

bool readIdentifier(const JsonVariantConst value, std::string_view& output, const size_t maximum, const bool allowEmpty) {
  const JsonString text = value.as<JsonString>();
  if (text.isNull() || text.size() > maximum || (!allowEmpty && text.size() == 0)) return false;
  for (size_t i = 0; i < text.size(); ++i) {
    const auto byte = static_cast<unsigned char>(text.c_str()[i]);
    if (!identifierByte(byte)) return false;
  }
  output = std::string_view(text.c_str(), text.size());
  return true;
}

bool readText(const JsonVariantConst value, std::string_view& output, const size_t maximum, const bool allowEmpty) {
  const JsonString text = value.as<JsonString>();
  if (text.isNull() || text.size() > maximum || (!allowEmpty && text.size() == 0)) return false;
  // JSON strings used as reader positions may not contain embedded NUL bytes.
  if (text.size() && std::memchr(text.c_str(), '\0', text.size())) return false;
  output = std::string_view(text.c_str(), text.size());
  return true;
}

bool readPosition(const JsonVariantConst value, KOReaderProgressChangeView& output) {
  if (value.isNull()) {
    output.position.reset();
    return true;
  }
  if (!value.is<JsonObjectConst>()) return false;

  const JsonObjectConst object = value.as<JsonObjectConst>();
  if (!object["pctQ"].is<uint32_t>() || !object["spine"].is<uint16_t>() || !object["page"].is<uint16_t>() ||
      !object["pages"].is<uint16_t>())
    return false;

  if (!output.position) output.position.emplace();
  KOReaderRichPositionView& position = *output.position;
  position.pctQ = object["pctQ"].as<uint32_t>();
  if (position.pctQ > 1000000) return false;
  position.spineIndex = object["spine"].as<uint16_t>();
  position.pageNumber = object["page"].as<uint16_t>();
  const uint16_t pages = object["pages"].as<uint16_t>();
  position.totalPages = pages ? pages : 1;

  position.paragraphIndex.reset();
  const JsonVariantConst paragraph = object["para"];
  if (!paragraph.isNull()) {
    if (!paragraph.is<uint16_t>()) return false;
    const uint16_t value = paragraph.as<uint16_t>();
    if (value) position.paragraphIndex = value;
  }

  const JsonVariantConst xpath = object["xpath"];
  if (xpath.isNull()) {
    position.xpath = {};
    return true;
  }
  return readText(xpath, position.xpath, 120, true);
}

bool decodeChange(const JsonObjectConst object, KOReaderProgressChangeView& output) {
  output = {};

  if (!readIdentifier(object["document"], output.document, MAX_DOCUMENT_BYTES, false)) return false;

  const JsonVariantConst aliasValue = object["aliases"];
  if (!aliasValue.isNull()) {
    if (!aliasValue.is<JsonArrayConst>()) return false;
    const JsonArrayConst aliases = aliasValue.as<JsonArrayConst>();
    if (aliases.size() > KOReaderProgressChange::MAX_ALIASES) return false;
    for (const JsonVariantConst aliasValue : aliases) {
      if (output.aliasCount >= KOReaderProgressChange::MAX_ALIASES) return false;
      std::string_view& alias = output.aliases[output.aliasCount];
      if (!readIdentifier(aliasValue, alias, MAX_DOCUMENT_BYTES, false) || alias == output.document) return false;
      for (uint8_t i = 0; i < output.aliasCount; ++i)
      if (output.aliases[i] == alias) return false;
      ++output.aliasCount;
    }
  }

  const JsonVariantConst percentage = object["percentage"];
  if (!percentage.is<float>()) return false;
  output.percentage = percentage.as<float>();
  if (!std::isfinite(output.percentage) || output.percentage < 0.0f || output.percentage > 1.0f) return false;
  if (!readText(object["progress"], output.progress, MAX_PROGRESS_BYTES, false)) return false;
  if (!readText(object["device"], output.device, MAX_DEVICE_BYTES, true)) return false;
  if (!object["timestamp"].is<int64_t>()) return false;
  output.timestamp = object["timestamp"].as<int64_t>();
  if (output.timestamp <= 0) return false;

  return readPosition(object["position"], output);
}
}  // namespace

ParseResult parse(char* json, const size_t length, const uint32_t since, KOReaderProgressChangeVisitor visitor,
                  void* context, KOReaderProgressChangesPage& outPage) {
  if (!json || !length || length > MAX_RESPONSE_BYTES || !visitor) return ParseResult::INVALID_SCHEMA;

  JsonDocument document;
  const DeserializationError error = deserializeJson(document, json, length);
  if (error) return error == DeserializationError::NoMemory ? ParseResult::LOW_MEMORY : ParseResult::INVALID_JSON;

  const JsonObjectConst root = document.as<JsonObjectConst>();
  if (root.isNull() || !root["cursor"].is<uint32_t>() || !root["more"].is<bool>() ||
      !root["changes"].is<JsonArrayConst>())
    return ParseResult::INVALID_SCHEMA;

  const uint32_t cursor = root["cursor"].as<uint32_t>();
  const bool more = root["more"].as<bool>();
  const JsonArrayConst changes = root["changes"].as<JsonArrayConst>();
  if (cursor < since || changes.size() > MAX_CHANGES_PER_PAGE ||
      ((changes.size() || more) && cursor == since))
    return ParseResult::INVALID_SCHEMA;

  auto change = makeUniqueNoThrow<KOReaderProgressChangeView>();
  if (!change) return ParseResult::LOW_MEMORY;

  // Validate every record before calling user code, so malformed trailing
  // entries cannot make an earlier update appear to have completed a page.
  for (const JsonVariantConst value : changes) {
    if (!value.is<JsonObjectConst>() || !decodeChange(value.as<JsonObjectConst>(), *change))
      return ParseResult::INVALID_SCHEMA;
  }

  size_t visited = 0;
  for (const JsonVariantConst value : changes) {
    if (!decodeChange(value.as<JsonObjectConst>(), *change)) return ParseResult::INVALID_SCHEMA;
    if (!visitor(*change, context)) return ParseResult::VISITOR_STOPPED;
    ++visited;
  }

  KOReaderProgressChangesPage page;
  page.cursor = cursor;
  page.more = more;
  page.count = static_cast<uint8_t>(visited);
  outPage = page;
  return ParseResult::OK;
}
}  // namespace KOReaderProgressChangeFeed
