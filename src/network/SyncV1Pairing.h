#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "SyncV1Https.h"

namespace SyncV1Pairing {
struct Device {
  const char* boardRevision;
  const char* buildId;
  const char* deviceId;
  const char* firmwareVersion;
  const char* model;
};

// The signer is the enrolled device key owner. Its result is a DER P-256
// signature of SHA-256(proof), encoded as unpadded base64url.
using Sign = std::function<bool(std::string_view proof, std::string& signature)>;
using Clock = std::function<uint64_t()>;
using Post = std::function<bool(std::string_view path, std::string_view json, unsigned expectedStatus,
                                std::string& response, std::string& authorization)>;

// Transport must verify HTTPS origin and reject redirects. A failed exchange
// clears the output session and never keeps a previously issued bearer.
bool pair(const Device& device, const char* origin, const char* host, const char* accountId, const char* keyId,
          const Clock& nowMs, const Sign& sign, const Post& post, SyncV1Https::Session& session);
bool pairHttps(const Device& device, const char* origin, const char* host, const char* accountId, const char* keyId,
               const Clock& nowMs, const Sign& sign, SyncV1Https::Session& session);
}  // namespace SyncV1Pairing
