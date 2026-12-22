#include <gtest/gtest.h>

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
}  // namespace
