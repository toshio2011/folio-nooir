#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "PluginHubOffline.h"
#include "SyncV1Https.h"

class PluginHubSession;

namespace SyncV1PluginActionService {
enum class Result : uint8_t {
  NoPending,
  Completed,
  Unauthorized,
  InventoryUnavailable,
  TransferFailed,
  ApplyFailed,
  AckFailed
};
enum class ApplyStatus : uint8_t { Completed, Rejected, Retry };
struct ApplyOutcome {
  ApplyStatus status = ApplyStatus::Rejected;
  const char* resultCode = "action-rejected";
};

template <typename FetchPending, typename FetchPermission, typename Apply, typename Acknowledge>
Result processWith(const SyncV1Https::Session& session, const uint64_t nowMs, size_t& acknowledged, size_t& completed,
                   const bool* cancel, FetchPending&& fetchPending, FetchPermission&& fetchPermission, Apply&& apply,
                   Acknowledge&& acknowledge) {
  acknowledged = 0;
  completed = 0;
  if (!session.mayManagePlugins) return Result::Unauthorized;
  std::array<SyncV1RemoteContract::PluginAction, SyncV1RemoteContract::kMaxPendingPluginActions> actions{};
  size_t count = 0;
  if (!fetchPending(session, nowMs, actions, count, cancel) || count > actions.size()) return Result::TransferFailed;
  if (!count) return Result::NoPending;
  for (size_t i = 0; i < count; ++i) {
    if (cancel && *cancel) return Result::TransferFailed;
    const auto& action = actions[i];
    PluginHubOffline::PermissionGrantV1 permission{};
    const PluginHubOffline::PermissionGrantV1* permissionPtr = nullptr;
    if (action.action == SyncV1RemoteContract::PluginActionKind::Enable) {
      SyncV1RemoteContract::PluginPermission relayPermission{};
      if (!fetchPermission(session, action, relayPermission, cancel)) return Result::TransferFailed;
      permission.grantedCapabilities = relayPermission.grantedCapabilities;
      permission.digestBound = true;
      for (size_t byte = 0; byte < sizeof(permission.catalogSha256); ++byte) {
        const auto nibble = [](const char value) -> uint8_t {
          return static_cast<uint8_t>(value <= '9' ? value - '0' : value - 'a' + 10);
        };
        permission.catalogSha256[byte] = static_cast<uint8_t>((nibble(relayPermission.catalogSha256[byte * 2]) << 4) |
                                                              nibble(relayPermission.catalogSha256[byte * 2 + 1]));
      }
      permissionPtr = &permission;
    }
    const auto outcome = apply(session, action, permissionPtr, cancel);
    if (outcome.status == ApplyStatus::Retry) return Result::ApplyFailed;
    const char* result = outcome.status == ApplyStatus::Completed ? "completed" : "rejected";
    if (!outcome.resultCode || !acknowledge(session, action, result, outcome.resultCode, cancel))
      return Result::AckFailed;
    ++acknowledged;
    if (outcome.status == ApplyStatus::Completed) ++completed;
  }
  return Result::Completed;
}

Result process(const SyncV1Https::Session& session, uint64_t nowMs, PluginHubSession& hub, size_t& acknowledged,
               size_t& completed, const bool* cancel = nullptr);
}  // namespace SyncV1PluginActionService
