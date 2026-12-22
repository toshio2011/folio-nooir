#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <string_view>

#include "SyncV1Https.h"

namespace NearbyVerifiedReceive {
enum class Result : uint8_t { Ok, Invalid, Exists, Canceled, TransferFailed, StorageError, DigestMismatch };

// The paired peer supplies this metadata over its authenticated transport.
// Destination remains an explicit local user choice.
struct Artifact {
  std::string_view fileName;
  uint64_t bytes;
  std::array<uint8_t, 32> sha256;
};
using Fetch = std::function<bool(const SyncV1Outbox::WriteResponse&)>;

Result receive(std::string_view destinationFolder, const Artifact& artifact, const Fetch& fetch,
               const bool* cancel = nullptr, bool overwrite = false);
Result receiveFromRelay(const SyncV1Https::Session& session, std::string_view fileId, std::string_view folder,
                        const Artifact& artifact, const bool* cancel = nullptr, bool overwrite = false);
using Upload = std::function<bool(size_t bytes, std::string_view sha256, const SyncV1Outbox::ReadBody&)>;
Result send(std::string_view folder, std::string_view name, const Upload& upload, const bool* cancel = nullptr);
Result sendToRelay(const SyncV1Https::Session& session, std::string_view fileId, std::string_view folder,
                   std::string_view name, const bool* cancel = nullptr);
}  // namespace NearbyVerifiedReceive
