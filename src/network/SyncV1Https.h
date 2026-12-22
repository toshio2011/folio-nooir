#pragma once

#include <string>

#include "SyncV1RemoteContract.h"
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
  bool mayWriteFiles = false;
  bool mayReceiveFileGrants = false;
  bool mayManagePlugins = false;
  bool mayPull = false;
};

// Bounded pairing exchange for the existing challenge/session routes.
bool postPairing(std::string_view origin, const char* allowedHost, std::string_view path, std::string_view body,
                 unsigned expectedStatus, std::string& response, std::string& authorization);

bool fetchFile(const Session& session, std::string_view fileId, const SyncV1Outbox::WriteResponse& receive,
               const bool* cancel = nullptr);

bool fetchSnapshot(const Session& session, uint64_t cursor, const SyncV1Outbox::WriteResponse& receive,
                   const bool* cancel = nullptr);
bool putFile(const Session& session, std::string_view fileId, size_t bytes, std::string_view sha256,
             const SyncV1Outbox::ReadBody& read, const bool* cancel = nullptr);

// Relay grants are a queue on the paired service. The caller must complete and
// acknowledge each grant only after the existing verified storage transaction
// succeeds. Re-reading an unacknowledged grant is expected and idempotent.
bool fetchPendingFileGrants(
    const Session& session, uint64_t nowMs,
    std::array<SyncV1RemoteContract::FileGrant, SyncV1RemoteContract::kMaxPendingFileGrants>& grants, size_t& count,
    const bool* cancel = nullptr);
bool acknowledgeFileGrant(const Session& session, std::string_view grantId, std::string_view result,
                          std::string_view resultCode, const bool* cancel = nullptr);

bool fetchPendingPluginActions(const Session& session, uint64_t nowMs,
                               std::array<SyncV1RemoteContract::PluginAction,
                                          SyncV1RemoteContract::kMaxPendingPluginActions>& actions,
                               size_t& count, const bool* cancel = nullptr);
bool fetchPluginPermission(const Session& session, std::string_view pluginId, std::string_view version,
                           std::string_view catalogSha256, uint32_t declaredCapabilities,
                           SyncV1RemoteContract::PluginPermission& permission, const bool* cancel = nullptr);
bool acknowledgePluginAction(const Session& session, std::string_view actionId, std::string_view result,
                             std::string_view resultCode, const bool* cancel = nullptr);

SyncV1Outbox::Result sendChanges(const Session& session, const SyncV1Outbox::Journal& journal,
                                 const bool* cancel = nullptr);
}  // namespace SyncV1Https
