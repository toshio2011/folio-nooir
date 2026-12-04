#include "NearbyStatsSyncPolicy.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace NearbyStatsSyncPolicy {
namespace {
constexpr uint8_t MAGIC[] = {'N', 'S', 'S', '1'};
constexpr uint8_t VERSION = 1;
constexpr size_t SOURCE_LENGTH = 6;
constexpr size_t DEVICE_LENGTH = 7;
constexpr size_t COUNTER_LENGTH = 8;
constexpr size_t RESERVED = 9;
constexpr size_t SESSIONS = 10;
constexpr size_t SECONDS = 14;
constexpr size_t PAGES = 18;
constexpr size_t CURRENT_STREAK = 22;
constexpr size_t LONGEST_STREAK = 24;
constexpr size_t DATA = HEADER_BYTES;

bool safeText(const std::string& text, const size_t maximum) {
  if (text.empty() || text.size() > maximum) return false;
  for (const unsigned char ch : text)
    if (ch < 0x20 || ch > 0x7e) return false;
  return true;
}

bool safeSourceId(const std::string& text) {
  return safeText(text, MAX_SOURCE_ID_BYTES) &&
         std::all_of(text.begin(), text.end(), [](const unsigned char ch) {
           return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '-' ||
                  ch == '_';
         });
}

bool validCounterId(const std::string& value) {
  return value.size() == COUNTER_ID_BYTES &&
         std::all_of(value.begin(), value.end(), [](const char ch) {
           return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
         });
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

uint32_t crc32(const uint8_t* data, const size_t length) {
  uint32_t crc = 0xffffffffu;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return crc ^ 0xffffffffu;
}

bool equal(const Snapshot& lhs, const Snapshot& rhs) {
  return lhs.sourceId == rhs.sourceId && lhs.device == rhs.device && lhs.counterId == rhs.counterId &&
         lhs.sessions == rhs.sessions && lhs.seconds == rhs.seconds && lhs.pages == rhs.pages &&
         lhs.currentStreak == rhs.currentStreak && lhs.longestStreak == rhs.longestStreak;
}
}  // namespace

bool ackRetryDue(const uint32_t now, const uint32_t lastAckAt) {
  return now - lastAckAt >= ACK_RETRY_INTERVAL_MS;
}

bool ackListenWindowExpired(const uint32_t now, const uint32_t stopAt) {
  return static_cast<int32_t>(now - stopAt) >= 0;
}

bool valid(const Snapshot& snapshot) {
  return safeSourceId(snapshot.sourceId) &&
         safeText(snapshot.device, MAX_DEVICE_NAME_BYTES) && validCounterId(snapshot.counterId) &&
         snapshot.currentStreak <= snapshot.longestStreak && snapshot.longestStreak <= 730;
}

bool encode(const Snapshot& snapshot, uint8_t* output, const size_t capacity, size_t& written) {
  if (!output || !valid(snapshot)) return false;
  const size_t total = HEADER_BYTES + snapshot.sourceId.size() + snapshot.device.size() + snapshot.counterId.size() +
                       sizeof(uint32_t);
  if (total > capacity || total > MAX_PAYLOAD_BYTES) return false;

  uint8_t staged[MAX_PAYLOAD_BYTES]{};
  memcpy(staged, MAGIC, sizeof(MAGIC));
  staged[4] = VERSION;
  staged[5] = 0;
  staged[SOURCE_LENGTH] = static_cast<uint8_t>(snapshot.sourceId.size());
  staged[DEVICE_LENGTH] = static_cast<uint8_t>(snapshot.device.size());
  staged[COUNTER_LENGTH] = static_cast<uint8_t>(snapshot.counterId.size());
  staged[RESERVED] = 0;
  writeU32(staged + SESSIONS, snapshot.sessions);
  writeU32(staged + SECONDS, snapshot.seconds);
  writeU32(staged + PAGES, snapshot.pages);
  writeU16(staged + CURRENT_STREAK, snapshot.currentStreak);
  writeU16(staged + LONGEST_STREAK, snapshot.longestStreak);

  size_t offset = DATA;
  memcpy(staged + offset, snapshot.sourceId.data(), snapshot.sourceId.size());
  offset += snapshot.sourceId.size();
  memcpy(staged + offset, snapshot.device.data(), snapshot.device.size());
  offset += snapshot.device.size();
  memcpy(staged + offset, snapshot.counterId.data(), snapshot.counterId.size());
  offset += snapshot.counterId.size();
  writeU32(staged + offset, crc32(staged, offset));
  offset += sizeof(uint32_t);
  memcpy(output, staged, offset);
  written = offset;
  return true;
}

bool decode(const uint8_t* payload, const size_t length, Snapshot& output) {
  if (!payload || length < HEADER_BYTES + sizeof(uint32_t) || length > MAX_PAYLOAD_BYTES ||
      memcmp(payload, MAGIC, sizeof(MAGIC)) != 0 || payload[4] != VERSION || payload[5] != 0 ||
      payload[RESERVED] != 0 || payload[COUNTER_LENGTH] != COUNTER_ID_BYTES)
    return false;
  const size_t sourceLength = payload[SOURCE_LENGTH];
  const size_t deviceLength = payload[DEVICE_LENGTH];
  const size_t counterLength = payload[COUNTER_LENGTH];
  const size_t expected = HEADER_BYTES + sourceLength + deviceLength + counterLength + sizeof(uint32_t);
  if (!sourceLength || sourceLength > MAX_SOURCE_ID_BYTES || !deviceLength || deviceLength > MAX_DEVICE_NAME_BYTES ||
      expected != length || readU32(payload + length - sizeof(uint32_t)) != crc32(payload, length - sizeof(uint32_t)))
    return false;

  Snapshot parsed;
  size_t offset = DATA;
  parsed.sourceId.assign(reinterpret_cast<const char*>(payload + offset), sourceLength);
  offset += sourceLength;
  parsed.device.assign(reinterpret_cast<const char*>(payload + offset), deviceLength);
  offset += deviceLength;
  parsed.counterId.assign(reinterpret_cast<const char*>(payload + offset), counterLength);
  parsed.sessions = readU32(payload + SESSIONS);
  parsed.seconds = readU32(payload + SECONDS);
  parsed.pages = readU32(payload + PAGES);
  parsed.currentStreak = readU16(payload + CURRENT_STREAK);
  parsed.longestStreak = readU16(payload + LONGEST_STREAK);
  if (!valid(parsed)) return false;
  output = std::move(parsed);
  return true;
}

Comparison compare(const Snapshot& saved, const Snapshot& incoming) {
  if (!valid(saved) || !valid(incoming)) return Comparison::INVALID;
  if (saved.sourceId != incoming.sourceId) return Comparison::NEW_SOURCE;
  if (equal(saved, incoming)) return Comparison::IDENTICAL;
  if (saved.counterId != incoming.counterId) return Comparison::COUNTER_RESET_REVIEW;
  return Comparison::UPDATE_REVIEW;
}
}  // namespace NearbyStatsSyncPolicy
