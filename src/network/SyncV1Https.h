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
};

SyncV1Outbox::Result sendChanges(const Session& session, const SyncV1Outbox::Journal& journal,
                                 const bool* cancel = nullptr);
}  // namespace SyncV1Https
