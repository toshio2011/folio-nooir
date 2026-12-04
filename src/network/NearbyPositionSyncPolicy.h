#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace NearbyPositionSyncPolicy {
constexpr size_t DOCUMENT_ID_BYTES = 32;
constexpr size_t MAX_DEVICE_NAME_BYTES = 20;
constexpr size_t MAX_XPATH_BYTES = 120;
constexpr size_t HEADER_BYTES = 22;
constexpr size_t MAX_PAYLOAD_BYTES = HEADER_BYTES + DOCUMENT_ID_BYTES + MAX_DEVICE_NAME_BYTES + MAX_XPATH_BYTES;

struct Position {
  std::string document;
  std::string device;
  std::string xpath;
  uint32_t percentageQ = 0;
  uint16_t spine = 0;
  uint16_t page = 0;
  uint16_t pages = 1;
  uint16_t paragraph = 0;
  bool hasParagraph = false;
};

enum class Result : uint8_t { OK, INVALID, DIFFERENT_BOOK, IDENTICAL, REVIEW_REQUIRED };

bool valid(const Position& position);
// Encodes one fixed-schema, bounded NPS1 snapshot for an ESP-NOW payload.
// `written` and output bytes are left untouched if validation or capacity fails.
bool encode(const Position& position, uint8_t* output, size_t capacity, size_t& written);
// Decodes only complete, valid snapshots and leaves `output` unchanged on error.
bool decode(const uint8_t* payload, size_t length, Position& output);
// Both positions always require a user decision when they differ; timestamps
// are intentionally omitted so an unset or drifting device clock cannot cause
// an automatic overwrite.
Result compare(const Position& local, const Position& remote);
}  // namespace NearbyPositionSyncPolicy
