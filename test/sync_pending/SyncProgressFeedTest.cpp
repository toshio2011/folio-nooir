#include <gtest/gtest.h>

#include <cstdio>
#include <cstdint>
#include <string>

#include "HalStorage.h"
#include "KOReaderCredentialStore.h"
#include "KOReaderSyncClient.h"
#include "SyncParked.h"
#include "SyncProgressFeed.h"
#include "SyncState.h"

namespace {
std::string hexId(const char digit) { return std::string(32, digit); }

KOReaderProgressChangeView viewFor(const std::string& document, const std::string& progress, const std::string& device,
                                   const int64_t timestamp, const std::string& alias) {
  KOReaderProgressChangeView view;
  view.document = document;
  view.aliases[0] = alias;
  view.aliasCount = 1;
  view.percentage = 0.5f;
  view.progress = progress;
  view.device = device;
  view.timestamp = timestamp;
  return view;
}

class SyncProgressFeedTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    KOREADER_STORE.credentials = true;
    KOREADER_STORE.baseUrl = "https://sync.example";
    KOREADER_STORE.username = "reader";
    KOReaderSyncClient::testError = KOReaderSyncClient::OK;
    KOReaderSyncClient::testCursor = 0;
    KOReaderSyncClient::testMore = false;
    KOReaderSyncClient::lastSince = 0;
    KOReaderSyncClient::testChanges.clear();
  }
};
}  // namespace

TEST_F(SyncProgressFeedTest, ParksPageBeforePersistingAccountWideCursor) {
  const std::string document = hexId('a');
  const std::string alias = hexId('b');
  const std::string progress = "/body/DocFragment[2]/body/p[7]";
  const std::string device = "Phone";
  KOReaderSyncClient::testChanges.push_back(viewFor(document, progress, device, 100, alias));
  KOReaderSyncClient::testCursor = 8;
  KOReaderSyncClient::testMore = true;

  SyncProgressFeed::PageResult result{99, 99, false};
  ASSERT_EQ(SyncProgressFeed::pullNextPage(result), SyncProgressFeed::Error::OK);
  EXPECT_EQ(result.cursor, 8u);
  EXPECT_EQ(result.received, 1);
  EXPECT_TRUE(result.more);
  EXPECT_EQ(KOReaderSyncClient::lastSince, 0u);

  SyncScope scope;
  ASSERT_TRUE(SyncState::findScope("/", scope));
  EXPECT_EQ(scope.cursor, 8u);
  SyncParked::Entry parked;
  ASSERT_TRUE(SyncParked::find(alias, parked));
  EXPECT_EQ(parked.timestamp, 100);
  EXPECT_EQ(parked.xpath, progress);
}

TEST_F(SyncProgressFeedTest, CursorWriteFailureLeavesThePageReplayable) {
  SyncState initial = SyncState::load();
  ASSERT_TRUE(initial.save());
  SyncScope scope;
  scope.path = "/";
  ASSERT_TRUE(SyncState::putScope(scope));

  const std::string document = hexId('c');
  const std::string alias = hexId('d');
  const std::string progress = "/body/p[9]";
  const std::string device = "Reader";
  KOReaderSyncClient::testChanges.push_back(viewFor(document, progress, device, 200, alias));
  KOReaderSyncClient::testCursor = 25;
  Storage.failNextRenameFrom(std::string(SyncState::PATH) + ".tmp");

  SyncProgressFeed::PageResult result{77, 77, true};
  EXPECT_EQ(SyncProgressFeed::pullNextPage(result), SyncProgressFeed::Error::STORAGE_ERROR);
  EXPECT_EQ(result.cursor, 77u);
  EXPECT_EQ(KOReaderSyncClient::lastSince, 0u);
  SyncScope unchanged;
  ASSERT_TRUE(SyncState::findScope("/", unchanged));
  EXPECT_EQ(unchanged.cursor, 0u);
  SyncParked::Entry parked;
  ASSERT_TRUE(SyncParked::find(alias, parked));
  EXPECT_EQ(parked.timestamp, 200);

  // A repeated page replaces the same fixed slot, then commits the cursor.
  ASSERT_EQ(SyncProgressFeed::pullNextPage(result), SyncProgressFeed::Error::OK);
  EXPECT_EQ(KOReaderSyncClient::lastSince, 0u);
  EXPECT_EQ(result.cursor, 25u);
  SyncScope saved;
  ASSERT_TRUE(SyncState::findScope("/", saved));
  EXPECT_EQ(saved.cursor, 25u);
}

TEST_F(SyncProgressFeedTest, UnsupportedOrUnauthenticatedSyncDoesNotAdvanceCursor) {
  SyncProgressFeed::PageResult result{33, 44, true};
  KOREADER_STORE.credentials = false;
  EXPECT_EQ(SyncProgressFeed::pullNextPage(result), SyncProgressFeed::Error::NO_CREDENTIALS);
  EXPECT_EQ(result.cursor, 33u);

  KOREADER_STORE.credentials = true;
  KOReaderSyncClient::testError = KOReaderSyncClient::UNSUPPORTED;
  EXPECT_EQ(SyncProgressFeed::pullNextPage(result), SyncProgressFeed::Error::UNSUPPORTED);
  EXPECT_EQ(result.cursor, 33u);
  SyncScope scope;
  EXPECT_FALSE(SyncState::findScope("/", scope));
}

TEST_F(SyncProgressFeedTest, AccountMismatchIsReportedWithoutAdvancingTheFeedCursor) {
  SyncProgressFeed::PageResult result{33, 44, true};
  KOReaderSyncClient::testError = KOReaderSyncClient::ACCOUNT_MISMATCH;
  EXPECT_EQ(SyncProgressFeed::pullNextPage(result), SyncProgressFeed::Error::ACCOUNT_MISMATCH);
  EXPECT_EQ(result.cursor, 33u);
  SyncScope scope;
  EXPECT_FALSE(SyncState::findScope("/", scope));
}

TEST_F(SyncProgressFeedTest, UnrepresentablePositionDoesNotAdvanceCursor) {
  const std::string document = hexId('e');
  const std::string alias = hexId('f');
  const std::string progress(SyncParked::MAX_XPATH + 1, 'x');
  const std::string device = "Phone";
  KOReaderSyncClient::testChanges.push_back(viewFor(document, progress, device, 300, alias));
  KOReaderSyncClient::testCursor = 91;

  SyncProgressFeed::PageResult result{7, 8, true};
  EXPECT_EQ(SyncProgressFeed::pullNextPage(result), SyncProgressFeed::Error::INVALID_RESPONSE);
  EXPECT_EQ(result.cursor, 7u);
  SyncScope scope;
  EXPECT_FALSE(SyncState::findScope("/", scope));
}

TEST_F(SyncProgressFeedTest, FullParkedQueueKeepsTheChangePageReplayable) {
  for (size_t i = 0; i < SyncParked::MAX_ENTRIES; ++i) {
    char byte[3];
    snprintf(byte, sizeof(byte), "%02x", static_cast<unsigned>(i));
    std::string id;
    for (int j = 0; j < 16; ++j) id += byte;
    auto parked = KOReaderProgressChange{};
    parked.document = id;
    parked.percentage = 0.5f;
    parked.progress = "/body/p[1]";
    parked.timestamp = 100 + static_cast<int64_t>(i);
    ASSERT_TRUE(SyncParked::park(parked));
  }

  const std::string document = hexId('e');
  const std::string alias = hexId('f');
  const std::string progress = "/body/p[9]";
  const std::string device = "Phone";
  KOReaderSyncClient::testChanges.push_back(viewFor(document, progress, device, 300, alias));
  KOReaderSyncClient::testCursor = 91;

  SyncProgressFeed::PageResult result{7, 8, true};
  EXPECT_EQ(SyncProgressFeed::pullNextPage(result), SyncProgressFeed::Error::QUEUE_FULL);
  EXPECT_EQ(result.cursor, 7u);
  EXPECT_EQ(KOReaderSyncClient::lastSince, 0u);
  SyncScope scope;
  EXPECT_FALSE(SyncState::findScope("/", scope));
}
