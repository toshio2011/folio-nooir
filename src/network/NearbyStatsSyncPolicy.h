#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace NearbyStatsSyncPolicy {
constexpr size_t MAX_SOURCE_ID_BYTES = 20;
constexpr size_t MAX_DEVICE_NAME_BYTES = 20;
constexpr size_t COUNTER_ID_BYTES = 32;
constexpr size_t HEADER_BYTES = 26;
constexpr size_t MAX_PAYLOAD_BYTES = HEADER_BYTES + MAX_SOURCE_ID_BYTES + MAX_DEVICE_NAME_BYTES +
                                     COUNTER_ID_BYTES + sizeof(uint32_t);

// A bounded lifetime-summary snapshot. It is kept under the source device's
// identity and never added to the local ReadingStatsStore totals.
struct Snapshot {
  std::string sourceId;
  std::string device;
  std::string counterId;
  uint32_t sessions = 0;
  uint32_t seconds = 0;
  uint32_t pages = 0;
  uint16_t currentStreak = 0;
  uint16_t longestStreak = 0;
};

enum class Comparison : uint8_t { INVALID, NEW_SOURCE, IDENTICAL, UPDATE_REVIEW, COUNTER_RESET_REVIEW };

bool valid(const Snapshot& snapshot);
bool encode(const Snapshot& snapshot, uint8_t* output, size_t capacity, size_t& written);
bool decode(const uint8_t* payload, size_t length, Snapshot& output);
Comparison compare(const Snapshot& saved, const Snapshot& incoming);
}  // namespace NearbyStatsSyncPolicy
