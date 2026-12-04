#include "NearbyPositionSyncPolicy.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace NearbyPositionSyncPolicy {
namespace {
constexpr uint8_t MAGIC[] = {'N', 'P', 'S', '1'};
constexpr uint8_t VERSION = 1;
constexpr size_t HASH_LENGTH_OFFSET = 6;
constexpr size_t DEVICE_LENGTH_OFFSET = 7;
constexpr size_t XPATH_LENGTH_OFFSET = 8;
constexpr size_t PERCENTAGE_OFFSET = 10;
constexpr size_t SPINE_OFFSET = 14;
constexpr size_t PAGE_OFFSET = 16;
constexpr size_t PAGES_OFFSET = 18;
constexpr size_t PARAGRAPH_OFFSET = 20;

bool validHexId(const std::string& value) {
  if (value.size() != DOCUMENT_ID_BYTES) return false;
  return std::all_of(value.begin(), value.end(), [](const char ch) {
    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
  });
}

bool safeText(const std::string& value, const size_t maximum, const bool allowEmpty) {
  if ((!allowEmpty && value.empty()) || value.size() > maximum) return false;
  for (const unsigned char ch : value)
    if (ch < 0x20 || ch > 0x7e) return false;
  return true;
}

uint16_t readU16(const uint8_t* data) {
  return static_cast<uint16_t>(data[0]) | static_cast<uint16_t>(static_cast<uint16_t>(data[1]) << 8);
}

uint32_t readU32(const uint8_t* data) {
  return static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) |
         (static_cast<uint32_t>(data[2]) << 16) | (static_cast<uint32_t>(data[3]) << 24);
}

void writeU16(uint8_t* data, const uint16_t value) {
  data[0] = static_cast<uint8_t>(value);
  data[1] = static_cast<uint8_t>(value >> 8);
}

void writeU32(uint8_t* data, const uint32_t value) {
  for (uint8_t i = 0; i < 4; ++i) data[i] = static_cast<uint8_t>(value >> (i * 8));
}
}  // namespace

bool valid(const Position& position) {
  return validHexId(position.document) && safeText(position.device, MAX_DEVICE_NAME_BYTES, false) &&
         safeText(position.xpath, MAX_XPATH_BYTES, true) && position.percentageQ <= 1000000 && position.pages > 0 &&
         position.page < position.pages;
}

bool encode(const Position& position, uint8_t* output, const size_t capacity, size_t& written) {
  if (!output || !valid(position)) return false;
  const size_t total = HEADER_BYTES + position.document.size() + position.device.size() + position.xpath.size();
  if (total > capacity || total > MAX_PAYLOAD_BYTES) return false;

  uint8_t staged[MAX_PAYLOAD_BYTES]{};
  memcpy(staged, MAGIC, sizeof(MAGIC));
  staged[4] = VERSION;
  staged[5] = position.hasParagraph ? 1 : 0;
  staged[HASH_LENGTH_OFFSET] = static_cast<uint8_t>(position.document.size());
  staged[DEVICE_LENGTH_OFFSET] = static_cast<uint8_t>(position.device.size());
  writeU16(staged + XPATH_LENGTH_OFFSET, static_cast<uint16_t>(position.xpath.size()));
  writeU32(staged + PERCENTAGE_OFFSET, position.percentageQ);
  writeU16(staged + SPINE_OFFSET, position.spine);
  writeU16(staged + PAGE_OFFSET, position.page);
  writeU16(staged + PAGES_OFFSET, position.pages);
  writeU16(staged + PARAGRAPH_OFFSET, position.hasParagraph ? position.paragraph : 0);
  size_t offset = HEADER_BYTES;
  memcpy(staged + offset, position.document.data(), position.document.size());
  offset += position.document.size();
  memcpy(staged + offset, position.device.data(), position.device.size());
  offset += position.device.size();
  if (!position.xpath.empty()) memcpy(staged + offset, position.xpath.data(), position.xpath.size());
  memcpy(output, staged, total);
  written = total;
  return true;
}

bool decode(const uint8_t* payload, const size_t length, Position& output) {
  if (!payload || length < HEADER_BYTES || length > MAX_PAYLOAD_BYTES || memcmp(payload, MAGIC, sizeof(MAGIC)) != 0 ||
      payload[4] != VERSION || (payload[5] & 0xfeu) != 0 || payload[HASH_LENGTH_OFFSET] != DOCUMENT_ID_BYTES)
    return false;
  const size_t deviceLength = payload[DEVICE_LENGTH_OFFSET];
  const size_t xpathLength = readU16(payload + XPATH_LENGTH_OFFSET);
  if (deviceLength == 0 || deviceLength > MAX_DEVICE_NAME_BYTES || xpathLength > MAX_XPATH_BYTES ||
      length != HEADER_BYTES + DOCUMENT_ID_BYTES + deviceLength + xpathLength)
    return false;

  Position parsed;
  size_t offset = HEADER_BYTES;
  parsed.document.assign(reinterpret_cast<const char*>(payload + offset), DOCUMENT_ID_BYTES);
  offset += DOCUMENT_ID_BYTES;
  parsed.device.assign(reinterpret_cast<const char*>(payload + offset), deviceLength);
  offset += deviceLength;
  parsed.xpath.assign(reinterpret_cast<const char*>(payload + offset), xpathLength);
  parsed.percentageQ = readU32(payload + PERCENTAGE_OFFSET);
  parsed.spine = readU16(payload + SPINE_OFFSET);
  parsed.page = readU16(payload + PAGE_OFFSET);
  parsed.pages = readU16(payload + PAGES_OFFSET);
  parsed.paragraph = readU16(payload + PARAGRAPH_OFFSET);
  parsed.hasParagraph = (payload[5] & 1u) != 0;
  if (!parsed.hasParagraph && parsed.paragraph != 0) return false;
  if (!valid(parsed)) return false;
  output = std::move(parsed);
  return true;
}

Result compare(const Position& local, const Position& remote) {
  if (!valid(local) || !valid(remote)) return Result::INVALID;
  if (local.document != remote.document) return Result::DIFFERENT_BOOK;
  const bool same = local.percentageQ == remote.percentageQ && local.spine == remote.spine && local.page == remote.page &&
                    local.pages == remote.pages && local.paragraph == remote.paragraph &&
                    local.hasParagraph == remote.hasParagraph && local.xpath == remote.xpath;
  return same ? Result::IDENTICAL : Result::REVIEW_REQUIRED;
}
}  // namespace NearbyPositionSyncPolicy
