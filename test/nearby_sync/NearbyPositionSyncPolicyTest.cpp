#include <gtest/gtest.h>

#include <array>

#include "NearbyPositionSyncPolicy.h"

namespace policy = NearbyPositionSyncPolicy;

namespace {
policy::Position sample() {
  policy::Position value;
  value.document = "0123456789abcdef0123456789abcdef";
  value.device = "Nooir X4 Pro";
  value.xpath = "/body/DocFragment[2]/body/p[4]/text().12";
  value.percentageQ = 482300;
  value.spine = 2;
  value.page = 4;
  value.pages = 12;
  value.paragraph = 4;
  value.hasParagraph = true;
  return value;
}
}  // namespace

TEST(NearbyPositionSyncPolicy, RoundTripsOneBoundedSnapshot) {
  const auto original = sample();
  std::array<uint8_t, policy::MAX_PAYLOAD_BYTES> bytes{};
  size_t length = 77;
  ASSERT_TRUE(policy::encode(original, bytes.data(), bytes.size(), length));
  EXPECT_LE(length + 16, 250u);  // NPS1 frame remains below the ESP-NOW v1 payload limit.

  policy::Position decoded;
  ASSERT_TRUE(policy::decode(bytes.data(), length, decoded));
  EXPECT_EQ(decoded.document, original.document);
  EXPECT_EQ(decoded.device, original.device);
  EXPECT_EQ(decoded.xpath, original.xpath);
  EXPECT_EQ(decoded.percentageQ, original.percentageQ);
  EXPECT_EQ(decoded.spine, original.spine);
  EXPECT_EQ(decoded.page, original.page);
  EXPECT_EQ(decoded.pages, original.pages);
  EXPECT_EQ(decoded.paragraph, original.paragraph);
  EXPECT_TRUE(decoded.hasParagraph);
}

TEST(NearbyPositionSyncPolicy, RejectsMalformedOrOversizedSnapshotsTransactionally) {
  const auto original = sample();
  std::array<uint8_t, policy::MAX_PAYLOAD_BYTES> bytes{};
  size_t length = 0;
  ASSERT_TRUE(policy::encode(original, bytes.data(), bytes.size(), length));

  auto decoded = sample();
  const auto before = decoded;
  bytes[4] = 99;
  EXPECT_FALSE(policy::decode(bytes.data(), length, decoded));
  EXPECT_EQ(decoded.document, before.document);
  bytes[4] = 1;
  EXPECT_FALSE(policy::decode(bytes.data(), length - 1, decoded));

  size_t unchangedLength = 123;
  EXPECT_FALSE(policy::encode(original, bytes.data(), length - 1, unchangedLength));
  EXPECT_EQ(unchangedLength, 123u);
}

TEST(NearbyPositionSyncPolicy, EnforcesIdentityAndFieldBounds) {
  auto value = sample();
  EXPECT_TRUE(policy::valid(value));
  value.document[0] = 'G';
  EXPECT_FALSE(policy::valid(value));
  value = sample();
  value.percentageQ = 1000001;
  EXPECT_FALSE(policy::valid(value));
  value = sample();
  value.page = value.pages;
  EXPECT_FALSE(policy::valid(value));
  value = sample();
  value.xpath.assign(policy::MAX_XPATH_BYTES + 1, 'x');
  EXPECT_FALSE(policy::valid(value));
  value = sample();
  value.device = "Reader\nName";
  EXPECT_FALSE(policy::valid(value));
}

TEST(NearbyPositionSyncPolicy, NeverAutomaticallyOverwritesDifferentPositionOrBook) {
  auto local = sample();
  auto remote = sample();
  EXPECT_EQ(policy::compare(local, remote), policy::Result::IDENTICAL);
  remote.percentageQ++;
  EXPECT_EQ(policy::compare(local, remote), policy::Result::REVIEW_REQUIRED);
  remote.document[0] = 'f';
  EXPECT_EQ(policy::compare(local, remote), policy::Result::DIFFERENT_BOOK);
}
