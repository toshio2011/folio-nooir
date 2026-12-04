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
constexpr uint32_t ACK_RETRY_INTERVAL_MS = 900;
constexpr uint32_t ACK_LISTEN_WINDOW_MS = ACK_RETRY_INTERVAL_MS + 150;

// The receiver listens for one sender retry after its final ACK. Duplicate
// snapshots may trigger a rate-limited ACK resend, but must never extend this
// fixed shutdown deadline.
bool ackRetryDue(uint32_t now, uint32_t lastAckAt);
bool ackListenWindowExpired(uint32_t now, uint32_t stopAt);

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
