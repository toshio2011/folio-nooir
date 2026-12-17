#include <gtest/gtest.h>

#include "HalStorage.h"
#include "SyncV1Snapshot.h"

TEST(SyncV1SnapshotTest, VerifiesHashAndOnlyAdvancesAfterApplyAndDurableCheckpoint) {
  using namespace SyncV1Snapshot;
  constexpr char path[] = "/.crosspoint/test-snapshot.bin";
  constexpr SyncV1Outbox::Identity identity{"test-reader", "relay-account"};
  Storage.reset();
  bool corrupt = true;
  uint64_t observed = 100;
  const auto get = [&](uint64_t cursor, const SyncV1Outbox::WriteResponse& write) {
    observed = cursor;
    const std::string response =
        cursor == 1
            ? R"({"schema":"nooir.sync.snapshot.v1","fromCursor":"1","cursor":"1","hasMore":false,"changes":[]})"
            : std::string(
                  R"({"schema":"nooir.sync.snapshot.v1","fromCursor":"0","cursor":"1","hasMore":true,"changes":[)"
                  R"({"sequence":"1","entity":"folder","mutation":"tombstone","entityId":"book","entityRevision":"1",)"
                  R"("payload":{},"payloadSha256":")") +
                  (corrupt ? std::string(64, '0')
                           : "44136fa355b3678a1146ad16f7e8649e94fb4fc21fe77e8310c060f61caaff8a") +
                  "\"}]}";
    return write(reinterpret_cast<const uint8_t*>(response.data()), response.size());
  };
  bool apply = false;
  size_t seen = 0;
  const auto consumer = [&](const Event& event) {
    ++seen;
    EXPECT_EQ(event.sequence, 1u);
    EXPECT_EQ(event.mutation, Mutation::Tombstone);
    return apply;
  };
  EXPECT_EQ(syncPage(path, identity, get, consumer), Result::Invalid);
  EXPECT_EQ(seen, 0u);
  corrupt = false;
  EXPECT_EQ(syncPage(path, identity, get, consumer), Result::Conflict);
  EXPECT_EQ(observed, 0u);
  apply = true;
  Storage.failNextRenameFrom(std::string(path) + ".tmp");
  EXPECT_EQ(syncPage(path, identity, get, consumer), Result::StorageError);
  EXPECT_EQ(syncPage(path, identity, get, consumer), Result::More);
  EXPECT_EQ(observed, 0u);
  EXPECT_EQ(syncPage(path, identity, get, consumer), Result::Applied);
  EXPECT_EQ(observed, 1u);
  EXPECT_EQ(syncPage(path, {"other", identity.audience}, get, consumer), Result::Invalid);
}
