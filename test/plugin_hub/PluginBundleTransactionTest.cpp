#include <gtest/gtest.h>

#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "PluginBundleTransaction.h"

namespace {
using namespace PluginHubOffline;

class MemoryStore final : public BundleStorage {
 public:
  std::map<std::string, std::string> dirs;
  std::map<std::string, std::vector<uint8_t>> files;
  int renameCalls = 0;
  int failRename = 0;
  bool failJournal = false;
  bool failCleanup = false;
  bool failCommitMarker = false;
  bool failJournalRemoval = false;
  bool failCommittedRemoval = false;

  BundleEntry inspect(const char* path) override {
    if (dirs.count(path)) return BundleEntry::Directory;
    if (files.count(path)) return BundleEntry::Other;
    return BundleEntry::Missing;
  }
  bool renameDirectory(const char* from, const char* to) override {
    ++renameCalls;
    if (renameCalls == failRename || !dirs.count(from) || inspect(to) != BundleEntry::Missing) return false;
    dirs[to] = dirs.at(from);
    dirs.erase(from);
    return true;
  }
  bool removeDirectory(const char* path) override {
    if (failCleanup) return false;
    return dirs.erase(path) == 1;
  }
  bool createJournal(const char* path, const uint8_t* bytes, size_t size) override {
    if (failJournal || (failCommitMarker && std::string(path).ends_with(".done")) ||
        inspect(path) != BundleEntry::Missing) return false;
    files[path] = std::vector<uint8_t>(bytes, bytes + size);
    return true;
  }
  bool readJournal(const char* path, uint8_t* bytes, size_t size) override {
    const auto it = files.find(path);
    if (it == files.end() || it->second.size() != size) return false;
    memcpy(bytes, it->second.data(), size);
    return true;
  }
  bool removeJournal(const char* path) override {
    if (failJournalRemoval || (failCommittedRemoval && std::string(path).ends_with(".done"))) return false;
    return files.erase(path) == 1;
  }
};

bool verify(void* context, const char* path) {
  auto& store = *static_cast<MemoryStore*>(context);
  const auto it = store.dirs.find(path);
  return it != store.dirs.end() && it->second == "verified-new";
}

class BundleTransactionTest : public testing::Test {
 protected:
  MemoryStore store;
  BundleTransaction txn{store};
  char live[BundleTransaction::kPathCapacity], stage[BundleTransaction::kPathCapacity];
  char backup[BundleTransaction::kPathCapacity], journal[BundleTransaction::kPathCapacity];
  void SetUp() override {
    ASSERT_TRUE(BundleTransaction::pathsFor("example", live, stage, backup, journal));
  }
};

TEST_F(BundleTransactionTest, FreshInstallAndUpdatePublishVerifiedBundle) {
  store.dirs[stage] = "verified-new";
  EXPECT_EQ(txn.publish("example", verify, &store), BundleResult::Ok);
  EXPECT_EQ(store.dirs.at(live), "verified-new");
  store.dirs[live] = "old-with-settings";
  store.dirs[stage] = "verified-new";
  EXPECT_EQ(txn.publish("example", verify, &store), BundleResult::Ok);
  EXPECT_EQ(store.dirs.at(live), "verified-new");
  EXPECT_EQ(store.dirs.size(), 1u);
  EXPECT_TRUE(store.files.empty());
}

TEST_F(BundleTransactionTest, NoVerificationNoMutation) {
  store.dirs[live] = "old";
  store.dirs[stage] = "tampered";
  EXPECT_EQ(txn.publish("example", verify, &store), BundleResult::VerificationFailed);
  EXPECT_EQ(txn.publish("example", nullptr, nullptr), BundleResult::VerificationFailed);
  EXPECT_EQ(store.dirs.at(live), "old");
  EXPECT_EQ(store.renameCalls, 0);
  EXPECT_TRUE(store.files.empty());
}

TEST_F(BundleTransactionTest, RejectsTraversalAndAmbiguousNames) {
  for (const auto id : {"", ".", "..", "../other", "a/b", "a\\b", "Example", ".hidden", "a_", "a.b",
                        "abcdefghijklmnopqrstuvwxy"}) {
    EXPECT_EQ(txn.publish(id, verify, &store), BundleResult::InvalidId);
  }
  EXPECT_TRUE(store.dirs.empty());
}

TEST_F(BundleTransactionTest, JournalFailureLeavesOldTreeUntouched) {
  store.dirs[live] = "old";
  store.dirs[stage] = "verified-new";
  store.failJournal = true;
  EXPECT_EQ(txn.publish("example", verify, &store), BundleResult::StorageError);
  EXPECT_EQ(store.dirs.at(live), "old");
  EXPECT_EQ(store.renameCalls, 0);
}

TEST_F(BundleTransactionTest, BothRenameFailuresRecoverOriginal) {
  for (int fail : {1, 2}) {
    store.dirs.clear();
    store.files.clear();
    store.renameCalls = 0;
    store.failRename = fail;
    store.dirs[live] = "old";
    store.dirs[stage] = "verified-new";
    EXPECT_EQ(txn.publish("example", verify, &store), BundleResult::RecoveryRequired);
    store.failRename = 0;
    EXPECT_EQ(txn.recover("example", verify, &store), BundleResult::RolledBack);
    EXPECT_EQ(store.dirs.at(live), "old");
    EXPECT_EQ(store.dirs.at(stage), "verified-new");
    EXPECT_EQ(store.dirs.size(), 2u);
    EXPECT_TRUE(store.files.empty());
  }
}

TEST_F(BundleTransactionTest, InterruptedCleanupRetainsBothUntilVerified) {
  store.dirs[live] = "old";
  store.dirs[stage] = "verified-new";
  store.failCleanup = true;
  EXPECT_EQ(txn.publish("example", verify, &store), BundleResult::RecoveryRequired);
  EXPECT_EQ(store.dirs.at(backup), "old");
  EXPECT_EQ(store.dirs.at(live), "verified-new");
  store.failCleanup = false;
  EXPECT_EQ(txn.recover("example", nullptr, nullptr), BundleResult::RecoveryRequired);
  EXPECT_EQ(txn.recover("example", verify, &store), BundleResult::Ok);
  EXPECT_EQ(store.dirs.size(), 1u);
}

TEST_F(BundleTransactionTest, RejectedReplacementRestoresOldTree) {
  store.dirs[live] = "old";
  store.dirs[stage] = "verified-new";
  store.failCommitMarker = true;
  ASSERT_EQ(txn.publish("example", verify, &store), BundleResult::RecoveryRequired);
  store.failCommitMarker = false;
  store.dirs[live] = "tampered";
  EXPECT_EQ(txn.recover("example", verify, &store), BundleResult::VerificationFailed);
  EXPECT_EQ(store.dirs.at(live), "old");
  EXPECT_EQ(store.dirs.at(stage), "tampered");
  EXPECT_EQ(store.dirs.size(), 2u);
  EXPECT_TRUE(store.files.empty());
}

TEST_F(BundleTransactionTest, CorruptJournalDoesNotDeleteEitherTree) {
  store.dirs[live] = "old";
  store.dirs[stage] = "verified-new";
  store.failRename = 2;
  ASSERT_EQ(txn.publish("example", verify, &store), BundleResult::RecoveryRequired);
  store.files.at(journal)[5] ^= 1;
  EXPECT_EQ(txn.recover("example", verify, &store), BundleResult::RecoveryRequired);
  EXPECT_EQ(store.dirs.at(backup), "old");
  EXPECT_EQ(store.dirs.at(stage), "verified-new");
}

TEST_F(BundleTransactionTest, OrphanBackupAndConflictingStageFailClosed) {
  store.dirs[backup] = "old";
  store.dirs[stage] = "verified-new";
  EXPECT_EQ(txn.recover("example", verify, &store), BundleResult::RecoveryRequired);
  EXPECT_EQ(txn.publish("example", verify, &store), BundleResult::RecoveryRequired);
  EXPECT_EQ(store.dirs.at(backup), "old");
}

TEST_F(BundleTransactionTest, NeverRollsBackToPartiallyCleanedBackup) {
  store.dirs[live] = "old";
  store.dirs[stage] = "verified-new";
  store.failCleanup = true;
  ASSERT_EQ(txn.publish("example", verify, &store), BundleResult::RecoveryRequired);
  store.dirs[backup] = "partially-deleted";
  store.dirs[live] = "tampered";
  store.failCleanup = false;
  EXPECT_EQ(txn.recover("example", verify, &store), BundleResult::RecoveryRequired);
  EXPECT_EQ(store.dirs.at(live), "tampered");
  EXPECT_EQ(store.dirs.at(backup), "partially-deleted");
}

TEST_F(BundleTransactionTest, FreshInstallRejectedBeforeCommitReturnsToStage) {
  store.dirs[stage] = "verified-new";
  store.failCommitMarker = true;
  ASSERT_EQ(txn.publish("example", verify, &store), BundleResult::RecoveryRequired);
  store.failCommitMarker = false;
  store.dirs[live] = "tampered";
  EXPECT_EQ(txn.recover("example", verify, &store), BundleResult::VerificationFailed);
  EXPECT_EQ(store.inspect(live), BundleEntry::Missing);
  EXPECT_EQ(store.dirs.at(stage), "tampered");
}

TEST_F(BundleTransactionTest, RollbackJournalCleanupCanBeRetried) {
  store.dirs[live] = "old";
  store.dirs[stage] = "verified-new";
  store.failRename = 2;
  ASSERT_EQ(txn.publish("example", verify, &store), BundleResult::RecoveryRequired);
  store.failRename = 0;
  store.failJournalRemoval = true;
  EXPECT_EQ(txn.recover("example", verify, &store), BundleResult::RecoveryRequired);
  EXPECT_EQ(store.dirs.at(live), "old");
  store.failJournalRemoval = false;
  EXPECT_EQ(txn.recover("example", verify, &store), BundleResult::RolledBack);
  EXPECT_EQ(store.dirs.at(stage), "verified-new");
}


TEST_F(BundleTransactionTest, RemovePublishesDurableDeletion) {
  store.dirs[live] = "old";
  EXPECT_EQ(txn.remove("example"), BundleResult::Removed);
  EXPECT_EQ(store.inspect(live), BundleEntry::Missing);
  EXPECT_EQ(txn.recover("example", nullptr, nullptr), BundleResult::NothingToRecover);
}

TEST_F(BundleTransactionTest, FailedRemoveCommitRestoresOldBundle) {
  store.dirs[live] = "old";
  store.failCommitMarker = true;
  EXPECT_EQ(txn.remove("example"), BundleResult::StorageError);
  EXPECT_EQ(store.dirs.at(live), "old");
  EXPECT_EQ(store.inspect(backup), BundleEntry::Missing);
  EXPECT_EQ(txn.recover("example", nullptr, nullptr), BundleResult::NothingToRecover);
}

TEST_F(BundleTransactionTest, RemoveCleanupFailureRecoversAfterBoot) {
  store.dirs[live] = "old";
  store.failCleanup = true;
  EXPECT_EQ(txn.remove("example"), BundleResult::RecoveryRequired);
  EXPECT_EQ(store.inspect(live), BundleEntry::Missing);
  store.failCleanup = false;
  EXPECT_EQ(txn.recover("example", nullptr, nullptr), BundleResult::Removed);
  EXPECT_EQ(store.inspect(backup), BundleEntry::Missing);
}

TEST_F(BundleTransactionTest, CommittedRemoveRecoversAfterPendingJournalRemoval) {
  store.dirs[live] = "old";
  store.failCommittedRemoval = true;
  EXPECT_EQ(txn.remove("example"), BundleResult::RecoveryRequired);
  EXPECT_EQ(store.inspect(live), BundleEntry::Missing);
  EXPECT_EQ(store.inspect(journal), BundleEntry::Missing);
  store.failCommittedRemoval = false;
  EXPECT_EQ(txn.recover("example", nullptr, nullptr), BundleResult::Removed);
  EXPECT_EQ(store.inspect(backup), BundleEntry::Missing);
}

}  // namespace
