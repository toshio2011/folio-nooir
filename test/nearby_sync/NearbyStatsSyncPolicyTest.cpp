#include <gtest/gtest.h>

#include <array>
#include <cstring>

#include "NearbyStatsSyncPolicy.h"

namespace {
NearbyStatsSyncPolicy::Snapshot sample() {
  return {"nooir-010203040506", "Living Room", "0123456789abcdef0123456789abcdef", 24, 7200, 1500, 4, 12};
}
}  // namespace

TEST(NearbyStatsSyncPolicy, EncodesBoundedSummaryAndRoundTrips) {
  const auto expected = sample();
  std::array<uint8_t, NearbyStatsSyncPolicy::MAX_PAYLOAD_BYTES> bytes{};
  size_t written = 0;
  ASSERT_TRUE(NearbyStatsSyncPolicy::encode(expected, bytes.data(), bytes.size(), written));
  EXPECT_LE(written, 250u);
  NearbyStatsSyncPolicy::Snapshot decoded;
  ASSERT_TRUE(NearbyStatsSyncPolicy::decode(bytes.data(), written, decoded));
  EXPECT_EQ(decoded.sourceId, expected.sourceId);
  EXPECT_EQ(decoded.device, expected.device);
  EXPECT_EQ(decoded.counterId, expected.counterId);
  EXPECT_EQ(decoded.sessions, expected.sessions);
  EXPECT_EQ(decoded.seconds, expected.seconds);
  EXPECT_EQ(decoded.pages, expected.pages);
  EXPECT_EQ(decoded.currentStreak, expected.currentStreak);
  EXPECT_EQ(decoded.longestStreak, expected.longestStreak);
}

TEST(NearbyStatsSyncPolicy, EncodeFailureDoesNotChangeOutputOrLength) {
  auto snapshot = sample();
  snapshot.counterId = "bad";
  std::array<uint8_t, NearbyStatsSyncPolicy::MAX_PAYLOAD_BYTES> bytes{};
  bytes.fill(0x5a);
  const auto before = bytes;
  size_t written = 17;
  EXPECT_FALSE(NearbyStatsSyncPolicy::encode(snapshot, bytes.data(), bytes.size(), written));
  EXPECT_EQ(bytes, before);
  EXPECT_EQ(written, 17u);
}

TEST(NearbyStatsSyncPolicy, DecodeRejectsCorruptionAndLeavesOutputUntouched) {
  const auto expected = sample();
  std::array<uint8_t, NearbyStatsSyncPolicy::MAX_PAYLOAD_BYTES> bytes{};
  size_t written = 0;
  ASSERT_TRUE(NearbyStatsSyncPolicy::encode(expected, bytes.data(), bytes.size(), written));
  bytes[18] ^= 1;
  auto output = sample();
  output.device = "Keep this value";
  EXPECT_FALSE(NearbyStatsSyncPolicy::decode(bytes.data(), written, output));
  EXPECT_EQ(output.device, "Keep this value");
}

TEST(NearbyStatsSyncPolicy, DistinguishesNewDuplicateUpdateAndResetSources) {
  auto saved = sample();
  auto incoming = saved;
  EXPECT_EQ(NearbyStatsSyncPolicy::compare(saved, incoming), NearbyStatsSyncPolicy::Comparison::IDENTICAL);
  incoming.sessions++;
  EXPECT_EQ(NearbyStatsSyncPolicy::compare(saved, incoming), NearbyStatsSyncPolicy::Comparison::UPDATE_REVIEW);
  incoming.counterId = "abcdef0123456789abcdef0123456789";
  EXPECT_EQ(NearbyStatsSyncPolicy::compare(saved, incoming),
            NearbyStatsSyncPolicy::Comparison::COUNTER_RESET_REVIEW);
  incoming.sourceId = "nooir-aabbccddeeff";
  EXPECT_EQ(NearbyStatsSyncPolicy::compare(saved, incoming), NearbyStatsSyncPolicy::Comparison::NEW_SOURCE);
}

TEST(NearbyStatsSyncPolicy, RejectsInvalidIdentityNamesAndStreaks) {
  auto snapshot = sample();
  snapshot.sourceId = "reader 1";
  EXPECT_FALSE(NearbyStatsSyncPolicy::valid(snapshot));
  snapshot = sample();
  snapshot.device = "Bad\nName";
  EXPECT_FALSE(NearbyStatsSyncPolicy::valid(snapshot));
  snapshot = sample();
  snapshot.currentStreak = 13;
  EXPECT_FALSE(NearbyStatsSyncPolicy::valid(snapshot));
}

TEST(NearbyStatsSyncPolicy, FinalAckRetryIsRateLimitedAcrossMillisWrap) {
  constexpr uint32_t lastAck = UINT32_MAX - 400u;
  EXPECT_FALSE(NearbyStatsSyncPolicy::ackRetryDue(lastAck + 899u, lastAck));
  EXPECT_TRUE(NearbyStatsSyncPolicy::ackRetryDue(lastAck + 900u, lastAck));
}

TEST(NearbyStatsSyncPolicy, AckListenDeadlineExpiresOnceWithoutExtension) {
  constexpr uint32_t stopAt = UINT32_MAX - 25u;
  EXPECT_FALSE(NearbyStatsSyncPolicy::ackListenWindowExpired(stopAt - 1u, stopAt));
  EXPECT_TRUE(NearbyStatsSyncPolicy::ackListenWindowExpired(stopAt, stopAt));
  EXPECT_TRUE(NearbyStatsSyncPolicy::ackListenWindowExpired(stopAt + 400u, stopAt));
}
