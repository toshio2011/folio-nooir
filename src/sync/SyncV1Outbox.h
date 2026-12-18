#pragma once

#include <SyncContract.h>

#include <functional>
#include <string>
#include <string_view>

namespace SyncV1Outbox {
using namespace FolioNooirSyncV1;

enum class Result : uint8_t { Ready, Empty, Pending, Recorded, Invalid, StorageError, NetworkError };

constexpr size_t kMaxBodyBytes = 64 * 1024;
constexpr size_t kMaxPayloadBytes = 8 * 1024;
constexpr size_t kMaxResponseBytes = 16 * 1024;

// One in-flight batch for the existing pending queues. The source supplies
// canonical entity JSON, a stable operation ID and the last applied revision.
// Keep source records pending until their durable results have been consumed.
using Payload = std::function<std::string_view(size_t)>;
using ReadBody = std::function<bool(uint8_t*, size_t)>;
using WriteResponse = std::function<bool(const uint8_t*, size_t)>;
using Transport = std::function<bool(size_t, const ReadBody&, const WriteResponse&)>;

// An enrolled audience identifies the relay origin and paired account even
// when the bearer rotates. Batches cannot cross an audience change.
struct Identity {
  std::string_view deviceId;
  std::string_view audience;
};

bool matchesSha256(std::string_view bytes, std::string_view expectedHex);

class Journal {
 public:
  explicit Journal(const char* path) : path_(path) {}

  Result prepare(const Identity& identity, const Batch& batch, const Payload& payloads) const;
  // Serializes no new data on retry. A validated reply is kept verbatim with
  // the body until the source has processed all outcomes (including conflicts).
  Result exchange(const Identity& identity, const Transport& send) const;
  // Stream the original request for conflict review or manual export.
  Result readRequest(const Identity& identity, const WriteResponse& output) const;
  Result results(const Identity& identity, Batch& batch, BatchAck& ack, std::string& response) const;
  // Call after all source queue updates are durable. Keeps a CRC-protected
  // empty marker, rather than deleting the primary before its backup.
  Result retire(const Identity& identity, const BatchAck& consumed) const;

 private:
  const char* path_;
};
}  // namespace SyncV1Outbox
