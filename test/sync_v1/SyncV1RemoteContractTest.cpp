#include <gtest/gtest.h>
#include <PluginHubOffline.h>

#include <string>

#include "SyncV1RemoteContract.h"

namespace {
using namespace SyncV1RemoteContract;
constexpr uint64_t kNow = 1'000'000;
constexpr char kDeviceId[] = "device-1";
constexpr char kGrantId[] = "0123456789abcdef0123456789abcdef";
constexpr char kDigest[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";

std::string item(const char* id, const char* path, const char* digest, const uint64_t expiresAt,
                 const char* operation = "download_to_device", const char* bytes = "123") {
  return std::string(R"({"grantId":")") + id + R"(","deviceId":"device-1","fileId":"relay-book-1","operation":")" +
         operation + R"(","path":")" + path + R"(","filename":"sample.epub","overwrite":false,"expiresAt":)" +
         std::to_string(expiresAt) + R"(,"bytes":")" + bytes + R"(","sha256":")" + digest + R"("})";
}

std::string queue(const std::string& entries) {
  return std::string(R"({"schema":"nooir.file-grants.v1","grants":[)") + entries + "]}";
}

std::string actionItem(const char* id, const char* request, const char* device, const char* action,
                       const char* state = "queued", const uint64_t expiry = kNow + 5000) {
  return std::string(R"({"actionId":")") + id + R"(","requestId":")" + request + R"(","deviceId":")" + device +
         R"(","pluginId":"reader-meta","version":"1.2.0","catalogSha256":")" + kDigest +
         R"(","action":")" + action + R"(","state":")" + state + R"(","expiresAt":)" + std::to_string(expiry) + "}";
}

std::string actionQueue(const std::string& entries) {
  return std::string(R"({"schema":"nooir.plugin-actions.v1","actions":[)") + entries + "]}";
}

TEST(SyncV1RemoteContract, AcceptsScopedBoundedDownloadAndUploadGrants) {
  std::array<FileGrant, kMaxPendingFileGrants> grants{};
  size_t count = 0;
  ASSERT_TRUE(parseFileGrantQueue(queue(item(kGrantId, "/Books/Inbox", kDigest, kNow + 5000)), kNow, kDeviceId, true,
                                  false, grants, count));
  ASSERT_EQ(count, 1U);
  EXPECT_EQ(grants[0].operation, FileOperation::DownloadToDevice);
  EXPECT_EQ(std::string(grants[0].folder), "/Books/Inbox");
  EXPECT_EQ(grants[0].bytes, 123U);
  EXPECT_TRUE(grants[0].hasDigest);

  const auto upload =
      item("11111111111111111111111111111111", "/Books/Inbox", "", kNow + 5000, "upload_from_device", "0");
  ASSERT_TRUE(parseFileGrantQueue(queue(upload), kNow, kDeviceId, false, true, grants, count));
  ASSERT_EQ(count, 1U);
  EXPECT_EQ(grants[0].operation, FileOperation::UploadFromDevice);
  EXPECT_FALSE(grants[0].hasDigest);
}

TEST(SyncV1RemoteContract, RejectsMissingScopeTraversalMalformedDigestAndExpiredGrant) {
  std::array<FileGrant, kMaxPendingFileGrants> grants{};
  size_t count = 0;
  EXPECT_FALSE(parseFileGrantQueue(queue(item(kGrantId, "/Books/Inbox", kDigest, kNow + 5000)), kNow, kDeviceId, false,
                                   true, grants, count));
  EXPECT_FALSE(parseFileGrantQueue(queue(item(kGrantId, "/Books/../Secrets", kDigest, kNow + 5000)), kNow, kDeviceId,
                                   true, false, grants, count));
  EXPECT_FALSE(parseFileGrantQueue(queue(item(kGrantId, "/Books/Inbox", "not-a-digest", kNow + 5000)), kNow, kDeviceId,
                                   true, false, grants, count));
  EXPECT_FALSE(parseFileGrantQueue(queue(item(kGrantId, "/Books/Inbox", kDigest, kNow - 1)), kNow, kDeviceId, true,
                                   false, grants, count));
  EXPECT_EQ(count, 0U);
}

TEST(SyncV1RemoteContract, RejectsDuplicateIdsAndRequiresExactAcknowledgement) {
  std::array<FileGrant, kMaxPendingFileGrants> grants{};
  size_t count = 0;
  const auto first = item(kGrantId, "/Books/Inbox", kDigest, kNow + 5000);
  EXPECT_FALSE(parseFileGrantQueue(queue(first + "," + first), kNow, kDeviceId, true, false, grants, count));
  EXPECT_FALSE(validGrantAcknowledgement(
      R"({"schema":"nooir.file-grant-ack.v1","grantId":"wrong","state":"acknowledged"})", kGrantId));
  const auto ack =
      std::string(R"({"schema":"nooir.file-grant-ack.v1","grantId":")") + kGrantId + R"(","state":"acknowledged"})";
  EXPECT_TRUE(validGrantAcknowledgement(ack, kGrantId));
}

TEST(SyncV1RemoteContract, RejectsGrantTargetedAtAnotherDeviceAndOversizedUploadClaims) {
  std::array<FileGrant, kMaxPendingFileGrants> grants{};
  size_t count = 0;
  const auto targeted = item(kGrantId, "/Books/Inbox", kDigest, kNow + 5000);
  EXPECT_FALSE(parseFileGrantQueue(queue(targeted), kNow, "device-2", true, false, grants, count));
  const auto uploadWithClaim =
      item("11111111111111111111111111111111", "/Books/Inbox", kDigest, kNow + 5000, "upload_from_device", "123");
  EXPECT_FALSE(parseFileGrantQueue(queue(uploadWithClaim), kNow, kDeviceId, false, true, grants, count));
}

TEST(SyncV1RemoteContract, ParsesAuthenticatedPluginActionsAndRejectsScopeIdentityAndReplayErrors) {
  std::array<PluginAction, kMaxPendingPluginActions> actions{};
  size_t count = 0;
  const auto first = actionItem(kGrantId, "11111111111111111111111111111111", kDeviceId, "enable");
  ASSERT_TRUE(parsePluginActionQueue(actionQueue(first), kNow, kDeviceId, true, actions, count));
  ASSERT_EQ(count, 1U);
  EXPECT_EQ(actions[0].action, PluginActionKind::Enable);
  EXPECT_EQ(actions[0].expiresAtMs, kNow + 5000);
  EXPECT_FALSE(parsePluginActionQueue(actionQueue(first), kNow, kDeviceId, false, actions, count));
  EXPECT_FALSE(parsePluginActionQueue(actionQueue(actionItem(kGrantId, "11111111111111111111111111111111", "other-device", "enable")),
                                      kNow, kDeviceId, true, actions, count));
  EXPECT_FALSE(parsePluginActionQueue(actionQueue(actionItem(kGrantId, "11111111111111111111111111111111", kDeviceId, "enable",
                                                               "expired")),
                                      kNow, kDeviceId, true, actions, count));
  EXPECT_FALSE(parsePluginActionQueue(actionQueue(first + "," + first), kNow, kDeviceId, true, actions, count));
  EXPECT_EQ(count, 0U);
}

TEST(SyncV1RemoteContract, ParsesOnlyExactDigestBoundDeclaredPluginPermissions) {
  PluginPermission permission{};
  const std::string valid = std::string(R"({"schema":"nooir.plugin-permission.v1","deviceId":"device-1","pluginId":"reader-meta","version":"1.2.0","catalogSha256":")") + kDigest +
                             R"(","capabilities":["ReaderMetadataRead","ReaderProgressEventsV1"]})";
  ASSERT_TRUE(parsePluginPermission(valid, kDeviceId, "reader-meta", "1.2.0", kDigest,
                                    PluginHubOffline::kKnownCapabilities, permission));
  EXPECT_EQ(permission.grantedCapabilities, PluginHubOffline::kKnownCapabilities);
  const std::string revoked = std::string(R"({"schema":"nooir.plugin-permission.v1","deviceId":"device-1","pluginId":"reader-meta","version":"1.2.0","catalogSha256":")") +
                               kDigest + R"(","capabilities":[]})";
  ASSERT_TRUE(parsePluginPermission(revoked, kDeviceId, "reader-meta", "1.2.0", kDigest,
                                    PluginHubOffline::kKnownCapabilities, permission));
  EXPECT_EQ(permission.grantedCapabilities, 0U);
  EXPECT_FALSE(parsePluginPermission(valid, "other-device", "reader-meta", "1.2.0", kDigest,
                                     PluginHubOffline::kKnownCapabilities, permission));
  EXPECT_FALSE(parsePluginPermission(valid, kDeviceId, "reader-meta", "1.2.0", kDigest,
                                     PluginHubOffline::ReaderMetadataRead, permission));
  EXPECT_FALSE(validPluginActionAcknowledgement(
      R"({"schema":"nooir.plugin-action-ack.v1","actionId":"wrong","state":"acknowledged"})", kGrantId));
  EXPECT_TRUE(validPluginActionAcknowledgement(
      std::string(R"({"schema":"nooir.plugin-action-ack.v1","actionId":")") + kGrantId +
          R"(","state":"acknowledged"})",
      kGrantId));
}
}  // namespace
