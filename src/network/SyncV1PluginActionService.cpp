#include "SyncV1PluginActionService.h"

#include <cstring>

#include "PluginHubSession.h"

namespace SyncV1PluginActionService {
namespace {
bool sameDigest(const uint8_t* digest, const char* hex) {
  if (!digest || !hex || std::strlen(hex) != 64) return false;
  for (size_t i = 0; i < 32; ++i) {
    const auto nibble = [](const char value) -> uint8_t {
      return static_cast<uint8_t>(value <= '9' ? value - '0' : value - 'a' + 10);
    };
    if (digest[i] != static_cast<uint8_t>((nibble(hex[i * 2]) << 4) | nibble(hex[i * 2 + 1]))) return false;
  }
  return true;
}

PluginHubOffline::AuthenticatedPluginActionV1 mapAction(const SyncV1RemoteContract::PluginActionKind action) {
  using Remote = SyncV1RemoteContract::PluginActionKind;
  using Hub = PluginHubOffline::AuthenticatedPluginActionV1;
  switch (action) {
    case Remote::Install:
      return Hub::Install;
    case Remote::Update:
      return Hub::Update;
    case Remote::Remove:
      return Hub::Remove;
    case Remote::Enable:
      return Hub::Enable;
    case Remote::Disable:
      return Hub::Disable;
  }
  return Hub::Disable;
}

ApplyOutcome classify(const PluginHubOffline::LocalInstallResult result) {
  using Local = PluginHubOffline::LocalInstallResult;
  switch (result) {
    case Local::InstalledOrUpdated:
    case Local::Enabled:
    case Local::Disabled:
    case Local::Removed:
    case Local::Recovered:
      return {ApplyStatus::Completed, "ok"};
    case Local::Canceled:
    case Local::StorageError:
    case Local::SourceError:
    case Local::RecoveryRequired:
      return {ApplyStatus::Retry, "retryable-error"};
    case Local::NotFound:
      return {ApplyStatus::Rejected, "not-found"};
    case Local::Unauthorized:
      return {ApplyStatus::Rejected, "permission-denied"};
    case Local::InvalidInput:
      return {ApplyStatus::Rejected, "invalid-action"};
    case Local::VerificationFailed:
      return {ApplyStatus::Rejected, "package-verification-failed"};
  }
  return {ApplyStatus::Rejected, "action-rejected"};
}
}  // namespace

Result process(const SyncV1Https::Session& session, const uint64_t nowMs, PluginHubSession& hub, size_t& acknowledged,
               size_t& completed, const bool* cancel) {
  acknowledged = 0;
  completed = 0;
  if (!session.mayManagePlugins) return Result::Unauthorized;
  if (!hub.ownsDevice(session.deviceId.c_str())) return Result::Unauthorized;
  if (!PluginHubSession::configured() || hub.discover() != PluginHubOffline::InventoryLookup::Verified)
    return Result::InventoryUnavailable;

  return processWith(
      session, nowMs, acknowledged, completed, cancel,
      [](const SyncV1Https::Session& current, const uint64_t clock,
         std::array<SyncV1RemoteContract::PluginAction, SyncV1RemoteContract::kMaxPendingPluginActions>& actions,
         size_t& count, const bool* canceled) {
        return SyncV1Https::fetchPendingPluginActions(current, clock, actions, count, canceled);
      },
      [&hub](const SyncV1Https::Session& current, const SyncV1RemoteContract::PluginAction& action,
             SyncV1RemoteContract::PluginPermission& permission, const bool* canceled) {
        const auto* view = hub.lookup(action.pluginId);
        // A stale or mismatched signed catalog is a permanent action rejection;
        // the caller's apply check will make that decision and acknowledge it.
        if (!view || std::strcmp(view->version, action.version) != 0 ||
            !sameDigest(view->catalogSha256, action.catalogSha256))
          return true;
        return SyncV1Https::fetchPluginPermission(current, action.pluginId, action.version, action.catalogSha256,
                                                  view->declaredCapabilities, permission, canceled);
      },
      [&hub](const SyncV1Https::Session& current, const SyncV1RemoteContract::PluginAction& action,
             const PluginHubOffline::PermissionGrantV1* permission, const bool* canceled) {
        const auto* view = hub.lookup(action.pluginId);
        if (current.deviceId != action.deviceId || !view || std::strcmp(view->version, action.version) != 0 ||
            !sameDigest(view->catalogSha256, action.catalogSha256))
          return ApplyOutcome{ApplyStatus::Rejected, "catalog-mismatch"};

        using Remote = SyncV1RemoteContract::PluginActionKind;
        if (action.action == Remote::Install) {
          if (hub.actions.isManaged(action.pluginId)) return ApplyOutcome{ApplyStatus::Rejected, "already-installed"};
          return classify(hub.installOnline(action.pluginId, canceled));
        }
        if (action.action == Remote::Update && !hub.actions.isManaged(action.pluginId))
          return ApplyOutcome{ApplyStatus::Rejected, "not-found"};
        if (action.action == Remote::Update) return classify(hub.installOnline(action.pluginId, canceled));
        if (action.action == Remote::Enable && !permission)
          return ApplyOutcome{ApplyStatus::Retry, "permission-unavailable"};
        uint8_t digest[32]{};
        for (size_t i = 0; i < sizeof(digest); ++i) {
          const auto nibble = [](const char value) -> uint8_t {
            return static_cast<uint8_t>(value <= '9' ? value - '0' : value - 'a' + 10);
          };
          digest[i] = static_cast<uint8_t>((nibble(action.catalogSha256[i * 2]) << 4) |
                                           nibble(action.catalogSha256[i * 2 + 1]));
        }
        const auto outcome = hub.actions.applyAuthenticatedAction(
            action.deviceId, action.pluginId, action.version, digest, mapAction(action.action),
            permission ? *permission : PluginHubOffline::PermissionGrantV1{});
        return classify(outcome);
      },
      [](const SyncV1Https::Session& current, const SyncV1RemoteContract::PluginAction& action,
         const std::string_view result, const std::string_view resultCode, const bool* canceled) {
        return current.deviceId == action.deviceId &&
               SyncV1Https::acknowledgePluginAction(current, action.actionId, result, resultCode, canceled);
      });
}
}  // namespace SyncV1PluginActionService
