#include "SyncV1Enrollment.h"

#include <ctime>

#include "PluginHubSession.h"

// An enrollment build can supply a header declaring
// 'const SyncV1Enrollment::Profile* nooirSyncV1ProvisionedProfile()'.
#ifdef NOOIR_SYNC_V1_PROFILE_HEADER
#include NOOIR_SYNC_V1_PROFILE_HEADER
#endif

namespace SyncV1Enrollment {
namespace {
SyncV1Https::Session active;

uint64_t nowMs() {
  const auto now = time(nullptr);
  // Reject an unset device clock before provisioning a session.
  return now >= 1577836800 ? static_cast<uint64_t>(now) * 1000 : 0;
}
}  // namespace

const Profile* profile() {
#ifdef NOOIR_SYNC_V1_PROFILE_HEADER
  return nooirSyncV1ProvisionedProfile();
#else
  return nullptr;
#endif
}

bool connect() {
  disconnect();
  const auto* approved = profile();
  return approved && approved->sign && nowMs() &&
         SyncV1Pairing::pairHttps(approved->device, approved->origin, approved->host, approved->accountId,
                                  approved->keyId, nowMs, approved->sign, active);
}

void disconnect() { active = {}; }

const SyncV1Https::Session* session() {
  const auto now = nowMs();
  if (!now || active.expiresAtMs <= now) disconnect();
  return active.bearer.empty() ? nullptr : &active;
}

SyncV1FileGrantService::Result processFileGrants(size_t& completed, const bool* cancel) {
  completed = 0;
  const auto* current = session();
  if (!current) return SyncV1FileGrantService::Result::Unauthorized;
  return SyncV1FileGrantService::process(*current, nowMs(), completed, cancel);
}

SyncV1PluginActionService::Result processPluginActions(size_t& acknowledged, size_t& completed, const bool* cancel) {
  acknowledged = 0;
  completed = 0;
  const auto* current = session();
  if (!current) return SyncV1PluginActionService::Result::Unauthorized;
  PluginHubSession hub;
  return SyncV1PluginActionService::process(*current, nowMs(), hub, acknowledged, completed, cancel);
}
}  // namespace SyncV1Enrollment
