#include <gtest/gtest.h>

#include <cstdio>
#include <string>

#include "HalStorage.h"
#include "NearbyStatsSnapshotStore.h"

namespace {
using NearbyStatsSnapshotStore::Result;
using NearbyStatsSyncPolicy::Snapshot;

Snapshot sample(const char* source = "nooir-010203040506", const char* counter = "0123456789abcdef0123456789abcdef",
                const uint32_t sessions = 24) {
  return {source, "Living Room", counter, sessions, 7200, 1500, 4, 12};
}
}  // namespace

class NearbyStatsSnapshotStoreTest : public ::testing::Test {
 protected:
  void SetUp() override { Storage.reset(); }
};

TEST_F(NearbyStatsSnapshotStoreTest, SavesBySourceAndDeduplicatesExactReplay) {
  ASSERT_EQ(NearbyStatsSnapshotStore::save(sample()), Result::SAVED);
  EXPECT_EQ(NearbyStatsSnapshotStore::save(sample()), Result::IDENTICAL);
  std::vector<Snapshot> saved;
  ASSERT_TRUE(NearbyStatsSnapshotStore::list(saved));
  ASSERT_EQ(saved.size(), 1u);
  EXPECT_EQ(saved[0].sourceId, "nooir-010203040506");
}

TEST_F(NearbyStatsSnapshotStoreTest, RequiresConfirmationBeforeReplacingOneSource) {
  ASSERT_EQ(NearbyStatsSnapshotStore::save(sample()), Result::SAVED);
  EXPECT_EQ(NearbyStatsSnapshotStore::save(sample("nooir-010203040506", "0123456789abcdef0123456789abcdef", 25)),
            Result::UPDATE_REVIEW_REQUIRED);
  std::vector<Snapshot> saved;
  ASSERT_TRUE(NearbyStatsSnapshotStore::list(saved));
  ASSERT_EQ(saved.size(), 1u);
  EXPECT_EQ(saved[0].sessions, 24u);
  EXPECT_EQ(NearbyStatsSnapshotStore::save(
                sample("nooir-010203040506", "0123456789abcdef0123456789abcdef", 25), true),
            Result::SAVED);
  ASSERT_TRUE(NearbyStatsSnapshotStore::list(saved));
  ASSERT_EQ(saved.size(), 1u);
  EXPECT_EQ(saved[0].sessions, 25u);
}

TEST_F(NearbyStatsSnapshotStoreTest, ResetLifetimeNeedsSeparateConfirmation) {
  ASSERT_EQ(NearbyStatsSnapshotStore::save(sample()), Result::SAVED);
  EXPECT_EQ(NearbyStatsSnapshotStore::save(sample("nooir-010203040506", "abcdef0123456789abcdef0123456789", 1)),
            Result::COUNTER_RESET_REVIEW_REQUIRED);
}

TEST_F(NearbyStatsSnapshotStoreTest, KeepsRemoteDevicesSeparateAndNeverEvictsAtCapacity) {
  for (uint8_t i = 0; i < NearbyStatsSnapshotStore::MAX_SOURCES; ++i) {
    char source[20];
    snprintf(source, sizeof(source), "reader-%02u", static_cast<unsigned>(i));
    ASSERT_EQ(NearbyStatsSnapshotStore::save(sample(source)), Result::SAVED);
  }
  EXPECT_EQ(NearbyStatsSnapshotStore::save(sample("reader-new")), Result::FULL);
  std::vector<Snapshot> saved;
  ASSERT_TRUE(NearbyStatsSnapshotStore::list(saved));
  EXPECT_EQ(saved.size(), NearbyStatsSnapshotStore::MAX_SOURCES);
}

TEST_F(NearbyStatsSnapshotStoreTest, FailedAtomicReplaceKeepsPriorSnapshot) {
  ASSERT_EQ(NearbyStatsSnapshotStore::save(sample()), Result::SAVED);
  ASSERT_EQ(NearbyStatsSnapshotStore::save(sample("nooir-aabbccddeeff")), Result::SAVED);
  Storage.failNextRenameFrom(std::string(NearbyStatsSnapshotStore::PATH) + ".tmp");
  EXPECT_EQ(NearbyStatsSnapshotStore::save(
                sample("nooir-010203040506", "0123456789abcdef0123456789abcdef", 25), true),
            Result::STORAGE_ERROR);
  std::vector<Snapshot> saved;
  ASSERT_TRUE(NearbyStatsSnapshotStore::list(saved));
  ASSERT_EQ(saved.size(), 2u);
  EXPECT_EQ(saved[0].sessions, 24u);
}

TEST_F(NearbyStatsSnapshotStoreTest, CorruptFileDoesNotBecomeAnEmptyStore) {
  ASSERT_EQ(NearbyStatsSnapshotStore::save(sample()), Result::SAVED);
  auto* bytes = Storage.bytes(NearbyStatsSnapshotStore::PATH);
  ASSERT_NE(bytes, nullptr);
  ASSERT_FALSE(bytes->empty());
  bytes->front() ^= 0xff;
  std::vector<Snapshot> saved = {sample("sentinel")};
  EXPECT_FALSE(NearbyStatsSnapshotStore::list(saved));
  ASSERT_EQ(saved.size(), 1u);
  EXPECT_EQ(saved[0].sourceId, "sentinel");
}

TEST_F(NearbyStatsSnapshotStoreTest, RemovesOnlyTheSelectedRemoteSourceAtomically) {
  ASSERT_EQ(NearbyStatsSnapshotStore::save(sample()), Result::SAVED);
  ASSERT_EQ(NearbyStatsSnapshotStore::save(sample("nooir-aabbccddeeff")), Result::SAVED);
  ASSERT_TRUE(NearbyStatsSnapshotStore::remove("nooir-010203040506"));
  std::vector<Snapshot> saved;
  ASSERT_TRUE(NearbyStatsSnapshotStore::list(saved));
  ASSERT_EQ(saved.size(), 1u);
  EXPECT_EQ(saved[0].sourceId, "nooir-aabbccddeeff");
}

TEST_F(NearbyStatsSnapshotStoreTest, FailedRemovalKeepsThePriorSourceList) {
  ASSERT_EQ(NearbyStatsSnapshotStore::save(sample()), Result::SAVED);
  ASSERT_EQ(NearbyStatsSnapshotStore::save(sample("nooir-aabbccddeeff")), Result::SAVED);
  Storage.failNextRenameFrom(std::string(NearbyStatsSnapshotStore::PATH) + ".tmp");
  EXPECT_FALSE(NearbyStatsSnapshotStore::remove("nooir-010203040506"));
  std::vector<Snapshot> saved;
  ASSERT_TRUE(NearbyStatsSnapshotStore::list(saved));
  ASSERT_EQ(saved.size(), 2u);
}
