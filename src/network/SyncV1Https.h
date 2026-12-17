#pragma once

#include <string>

#include "sync/SyncV1Outbox.h"

namespace SyncV1Https {
// A session issued by a paired peer. Base URL and host come from trusted
// enrollment and must match. This adapter never provisions credentials.
struct Session {
  std::string baseUrl;
  std::string allowedHost;
  std::string deviceId;
  std::string bearer;
  std::string accountId;
  uint64_t expiresAtMs = 0;
  bool mayPush = false;
  bool mayReadFiles = false;
};

// Bounded pairing exchange for the existing challenge/session routes.
bool postPairing(std::string_view origin, const char* allowedHost, std::string_view path, std::string_view body,
                 unsigned expectedStatus, std::string& response, std::string& authorization);

bool fetchFile(const Session& session, std::string_view fileId, const SyncV1Outbox::WriteResponse& receive,
               const bool* cancel = nullptr);

SyncV1Outbox::Result sendChanges(const Session& session, const SyncV1Outbox::Journal& journal,
                                 const bool* cancel = nullptr);
}  // namespace SyncV1Https
