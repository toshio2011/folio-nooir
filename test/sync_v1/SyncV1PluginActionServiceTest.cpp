#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "SyncV1PluginActionService.h"

namespace {
using namespace SyncV1PluginActionService;

SyncV1Https::Session session() {
  SyncV1Https::Session value;
  value.deviceId = "device-1";
  value.mayManagePlugins = true;
  return value;
}

SyncV1RemoteContract::PluginAction action() {
  SyncV1RemoteContract::PluginAction value{};
  std::strcpy(value.actionId, "0123456789abcdef0123456789abcdef");
  std::strcpy(value.requestId, "11111111111111111111111111111111");
  std::strcpy(value.deviceId, "device-1");
  std::strcpy(value.pluginId, "reader-meta");
  std::strcpy(value.version, "1.2.0");
  std::strcpy(value.catalogSha256, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  value.action = SyncV1RemoteContract::PluginActionKind::Enable;
  value.expiresAtMs = 5000;
  return value;
}

TEST(SyncV1PluginActionService, AppliesPermissionBeforeAcknowledgingCompletedAction) {
  size_t acknowledged = 0, completed = 0;
  std::string ackResult, ackCode;
  const auto result = processWith(
      session(), 100, acknowledged, completed, nullptr,
      [](const SyncV1Https::Session&, uint64_t, auto& actions, size_t& count, const bool*) {
        actions[0] = action();
        count = 1;
        return true;
      },
      [](const SyncV1Https::Session&, const auto&, auto& permission, const bool*) {
        permission.grantedCapabilities = PluginHubOffline::ReaderMetadataRead;
        std::strcpy(permission.catalogSha256, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
        return true;
      },
      [](const SyncV1Https::Session&, const auto&, const auto* permission, const bool*) {
        EXPECT_NE(permission, nullptr);
        EXPECT_EQ(permission->grantedCapabilities, PluginHubOffline::ReaderMetadataRead);
        EXPECT_TRUE(permission->digestBound);
        return ApplyOutcome{ApplyStatus::Completed, "ok"};
      },
      [&](const SyncV1Https::Session&, const auto&, const std::string_view resultText, const std::string_view code,
          const bool*) {
        ackResult = resultText;
        ackCode = code;
        return true;
      });
  EXPECT_EQ(result, Result::Completed);
  EXPECT_EQ(acknowledged, 1U);
  EXPECT_EQ(completed, 1U);
  EXPECT_EQ(ackResult, "completed");
  EXPECT_EQ(ackCode, "ok");
}

TEST(SyncV1PluginActionService, RejectedActionIsAcknowledgedButTransientPermissionFailureIsRetried) {
  size_t acknowledged = 0, completed = 0;
  const auto reject = processWith(
      session(), 100, acknowledged, completed, nullptr,
      [](const SyncV1Https::Session&, uint64_t, auto& actions, size_t& count, const bool*) {
        actions[0] = action();
        count = 1;
        return true;
      },
      [](const SyncV1Https::Session&, const auto&, auto&, const bool*) { return true; },
      [](const SyncV1Https::Session&, const auto&, const auto*, const bool*) {
        return ApplyOutcome{ApplyStatus::Rejected, "permission-denied"};
      },
      [](const SyncV1Https::Session&, const auto&, const std::string_view resultText, const std::string_view code,
         const bool*) {
        EXPECT_EQ(resultText, "rejected");
        EXPECT_EQ(code, "permission-denied");
        return true;
      });
  EXPECT_EQ(reject, Result::Completed);
  EXPECT_EQ(acknowledged, 1U);
  EXPECT_EQ(completed, 0U);

  acknowledged = completed = 0;
  const auto retry = processWith(
      session(), 100, acknowledged, completed, nullptr,
      [](const SyncV1Https::Session&, uint64_t, auto& actions, size_t& count, const bool*) {
        actions[0] = action();
        count = 1;
        return true;
      },
      [](const SyncV1Https::Session&, const auto&, auto&, const bool*) { return false; },
      [](const SyncV1Https::Session&, const auto&, const auto*, const bool*) {
        ADD_FAILURE() << "must not apply when permission retrieval fails";
        return ApplyOutcome{};
      },
      [](const SyncV1Https::Session&, const auto&, const std::string_view, const std::string_view, const bool*) {
        ADD_FAILURE() << "must not acknowledge a transient permission failure";
        return false;
      });
  EXPECT_EQ(retry, Result::TransferFailed);
  EXPECT_EQ(acknowledged, 0U);
  EXPECT_EQ(completed, 0U);
}

TEST(SyncV1PluginActionService, RequiresScopedSessionAndKeepsFailedApplyPending) {
  auto unscoped = session();
  unscoped.mayManagePlugins = false;
  size_t acknowledged = 0, completed = 0;
  EXPECT_EQ(processWith(
                unscoped, 100, acknowledged, completed, nullptr,
                [](const auto&, auto, auto&, auto&, const bool*) {
                  ADD_FAILURE();
                  return false;
                },
                [](const auto&, const auto&, auto&, const bool*) {
                  ADD_FAILURE();
                  return false;
                },
                [](const auto&, const auto&, const auto*, const bool*) {
                  ADD_FAILURE();
                  return ApplyOutcome{};
                },
                [](const auto&, const auto&, auto, auto, const bool*) {
                  ADD_FAILURE();
                  return false;
                }),
            Result::Unauthorized);
  EXPECT_EQ(processWith(
                session(), 100, acknowledged, completed, nullptr,
                [](const SyncV1Https::Session&, uint64_t, auto& actions, size_t& count, const bool*) {
                  actions[0] = action();
                  count = 1;
                  return true;
                },
                [](const auto&, const auto&, auto&, const bool*) { return true; },
                [](const auto&, const auto&, const auto*, const bool*) {
                  return ApplyOutcome{ApplyStatus::Retry, "retryable-error"};
                },
                [](const auto&, const auto&, auto, auto, const bool*) {
                  ADD_FAILURE();
                  return false;
                }),
            Result::ApplyFailed);
  EXPECT_EQ(acknowledged, 0U);
}

TEST(SyncV1PluginActionService, AcknowledgesOnlyAfterEachSuccessfulOrRejectedApply) {
  size_t acknowledged = 0, completed = 0;
  size_t applied = 0, acked = 0;
  const auto result = processWith(
      session(), 100, acknowledged, completed, nullptr,
      [](const SyncV1Https::Session&, uint64_t, auto& actions, size_t& count, const bool*) {
        actions[0] = action();
        actions[0].action = SyncV1RemoteContract::PluginActionKind::Disable;
        actions[1] = action();
        actions[1].action = SyncV1RemoteContract::PluginActionKind::Remove;
        count = 2;
        return true;
      },
      [](const auto&, const auto&, auto&, const bool*) {
        ADD_FAILURE() << "permission retrieval is only required for enable";
        return false;
      },
      [&](const auto&, const auto&, const auto*, const bool*) {
        ++applied;
        return ApplyOutcome{applied == 1 ? ApplyStatus::Completed : ApplyStatus::Rejected,
                            applied == 1 ? "ok" : "not-found"};
      },
      [&](const auto&, const auto&, const std::string_view resultText, const std::string_view resultCode, const bool*) {
        ++acked;
        EXPECT_EQ(resultText, acked == 1 ? "completed" : "rejected");
        EXPECT_EQ(resultCode, acked == 1 ? "ok" : "not-found");
        return true;
      });
  EXPECT_EQ(result, Result::Completed);
  EXPECT_EQ(applied, 2U);
  EXPECT_EQ(acked, 2U);
  EXPECT_EQ(acknowledged, 2U);
  EXPECT_EQ(completed, 1U);
}
}  // namespace
