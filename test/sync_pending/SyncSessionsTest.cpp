#include <gtest/gtest.h>

#include "KOReaderCredentialStore.h"
#include "KOReaderSyncClient.h"
#include "SyncSessions.h"
#include "HalStorage.h"

namespace {
class SyncSessionsTest : public ::testing::Test {
 protected:
  void SetUp() override {
    Storage.reset();
    KOREADER_STORE = {};
    KOReaderSyncClient::ackAllSessions = true;
    KOReaderSyncClient::ackFirstSession = false;
    KOReaderSyncClient::sessionAckIds.clear();
    KOReaderSyncClient::lastSessionBody.clear();
    KOReaderSyncClient::sessionUploadError = KOReaderSyncClient::OK;
  }

  bool record(uint32_t seconds = 30) {
    return SyncSessions::recordBookSession("/books/test.epub", seconds);
  }
};
}  // namespace

TEST_F(SyncSessionsTest, DisabledControlsDoNotCaptureSessions) {
  KOREADER_STORE.stats = false;
  EXPECT_TRUE(record());
  EXPECT_EQ(SyncSessions::pendingCount(), 0u);
  KOREADER_STORE.stats = true;
  KOREADER_STORE.crossPoint = false;
  EXPECT_TRUE(record());
  EXPECT_EQ(SyncSessions::pendingCount(), 0u);
}

TEST_F(SyncSessionsTest, CapturesOnlyBoundedDatedSessions) {
  EXPECT_TRUE(SyncSessions::recordBookSession("/books/test.epub", 5));
  EXPECT_EQ(SyncSessions::pendingCount(), 0u);
  EXPECT_TRUE(record());
  EXPECT_EQ(SyncSessions::pendingCount(), 1u);
}

TEST_F(SyncSessionsTest, PartialAcknowledgmentClearsOnlyNamedIdsAndRetriesTheRest) {
  ASSERT_TRUE(record());
  ASSERT_TRUE(record());
  ASSERT_TRUE(record());
  KOReaderSyncClient::ackAllSessions = false;
  KOReaderSyncClient::ackFirstSession = true;
  EXPECT_EQ(SyncSessions::uploadPending(), KOReaderSyncClient::SERVER_ERROR);
  EXPECT_EQ(SyncSessions::pendingCount(), 2u);
  EXPECT_NE(KOReaderSyncClient::lastSessionBody.find("\"session_id\":\""), std::string::npos);
  EXPECT_NE(KOReaderSyncClient::lastSessionBody.find("\"utc_offset_minutes\""), std::string::npos);

  KOReaderSyncClient::ackAllSessions = true;
  KOReaderSyncClient::ackFirstSession = false;
  EXPECT_EQ(SyncSessions::uploadPending(), KOReaderSyncClient::OK);
  EXPECT_EQ(SyncSessions::pendingCount(), 0u);
}

TEST_F(SyncSessionsTest, XtcIdsStayBinaryEvenWhenFilenameMatchingIsSelected) {
  KOREADER_STORE.matchMethod = DocumentMatchMethod::FILENAME;
  ASSERT_TRUE(SyncSessions::recordBookSession("/books/test.xtch", 30));
  EXPECT_EQ(SyncSessions::uploadPending(), KOReaderSyncClient::OK);
  EXPECT_NE(KOReaderSyncClient::lastSessionBody.find("0123456789abcdef0123456789abcdef"), std::string::npos);
}

TEST_F(SyncSessionsTest, FailedAtomicClearKeepsTheStableIdForAnIdempotentRetry) {
  ASSERT_TRUE(record());
  Storage.failNextRenameFrom(std::string(SyncSessions::PATH) + ".tmp");
  EXPECT_EQ(SyncSessions::uploadPending(), KOReaderSyncClient::SERVER_ERROR);
  EXPECT_EQ(SyncSessions::pendingCount(), 1u);
  const std::string firstBody = KOReaderSyncClient::lastSessionBody;
  EXPECT_EQ(SyncSessions::uploadPending(), KOReaderSyncClient::OK);
  EXPECT_EQ(KOReaderSyncClient::lastSessionBody, firstBody);
  EXPECT_EQ(SyncSessions::pendingCount(), 0u);
}

TEST_F(SyncSessionsTest, OutboxIsBoundToTheAccountThatCapturedIt) {
  ASSERT_TRUE(record());
  KOREADER_STORE.username = "another-reader";
  EXPECT_EQ(SyncSessions::uploadPending(), KOReaderSyncClient::ACCOUNT_MISMATCH);
  EXPECT_EQ(SyncSessions::pendingCount(), 0u);
  KOREADER_STORE.username = "reader";
  EXPECT_EQ(SyncSessions::pendingCount(), 1u);
}

TEST_F(SyncSessionsTest, FullOutboxDoesNotEvictUnsyncedSessions) {
  for (size_t i = 0; i < SyncSessions::MAX_PENDING; ++i)
    ASSERT_TRUE(SyncSessions::recordBookSession("/books/test.epub", 30));
  EXPECT_EQ(SyncSessions::pendingCount(), SyncSessions::MAX_PENDING);
  EXPECT_FALSE(record());
  EXPECT_EQ(SyncSessions::pendingCount(), SyncSessions::MAX_PENDING);
}
