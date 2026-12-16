#include <HalStorage.h>
#include <gtest/gtest.h>

#include <string>

#include "PluginBundleHalStorage.h"

namespace {
using namespace PluginHubOffline;

class BundleHalTest : public testing::Test {
 protected:
  HalStorage storage;
  PluginBundleHalStorage adapter{storage, "example"};
  BundleTransaction txn{adapter};
  char live[BundleTransaction::kPathCapacity], stage[BundleTransaction::kPathCapacity];
  char backup[BundleTransaction::kPathCapacity], journal[BundleTransaction::kPathCapacity];
  void SetUp() override {
    storage.addDirectory("/.crosspoint");
    storage.addDirectory("/.crosspoint/plugins");
    ASSERT_TRUE(adapter.valid());
    ASSERT_TRUE(BundleTransaction::pathsFor("example", live, stage, backup, journal));
  }
  void populate(const char* path, const char* content) {
    storage.addDirectory(path);
    storage.addFile(std::string(path) + "/manifest.json", content);
  }
  static bool verify(void* ctx, const char* path) {
    auto& sd = *static_cast<HalStorage*>(ctx);
    const auto* file = sd.node(std::string(path) + "/manifest.json");
    return file && file->contents == "verified";
  }
};

TEST_F(BundleHalTest, PublishesThroughHalApiAndPreservesUnrelatedData) {
  populate(live, "old");
  populate(stage, "verified");
  storage.addDirectory(std::string(live) + "/settings");
  storage.addFile(std::string(live) + "/settings/login.json", "old settings");
  storage.addDirectory("/books");
  storage.addFile("/books/book.epub", "book");
  ASSERT_EQ(txn.publish("example", verify, &storage), BundleResult::Ok);
  ASSERT_TRUE(verify(&storage, live));
  EXPECT_FALSE(storage.exists(stage));
  EXPECT_FALSE(storage.exists(backup));
  EXPECT_FALSE(storage.exists(journal));
  EXPECT_EQ(storage.node("/books/book.epub")->contents, "book");
}

TEST_F(BundleHalTest, JournalSyncFailureNeverRotatesOriginal) {
  populate(live, "old");
  populate(stage, "verified");
  storage.failSync = true;
  EXPECT_EQ(txn.publish("example", verify, &storage), BundleResult::StorageError);
  EXPECT_EQ(storage.node(std::string(live) + "/manifest.json")->contents, "old");
  EXPECT_FALSE(storage.exists(journal));
  EXPECT_FALSE(storage.exists(backup));
  storage.failSync = false;
  EXPECT_EQ(txn.publish("example", verify, &storage), BundleResult::Ok);
}

TEST_F(BundleHalTest, ShortWriteAndCloseFailureDoNotPublishJournal) {
  populate(stage, "verified");
  storage.failWrite = true;
  EXPECT_EQ(txn.publish("example", verify, &storage), BundleResult::StorageError);
  EXPECT_FALSE(storage.exists(journal));
  storage.failWrite = false;
  storage.failClose = true;
  EXPECT_NE(txn.publish("example", verify, &storage), BundleResult::Ok);
  EXPECT_FALSE(storage.exists(live));
  EXPECT_FALSE(storage.exists(journal));
}

TEST_F(BundleHalTest, RejectsWritesOutsideSingleCanonicalPackage) {
  populate(live, "old");
  populate(stage, "verified");
  storage.addDirectory("/books");
  uint8_t record[32]{};
  EXPECT_FALSE(adapter.removeDirectory(live));
  EXPECT_FALSE(adapter.removeDirectory("/books"));
  EXPECT_FALSE(adapter.renameDirectory(live, "/books"));
  EXPECT_FALSE(adapter.renameDirectory(stage, backup));
  EXPECT_FALSE(adapter.renameDirectory(stage, live));
  EXPECT_FALSE(adapter.createJournal("/books/journal", record, sizeof(record)));
  EXPECT_FALSE(adapter.removeJournal("/books"));
  EXPECT_EQ(adapter.inspect("/books"), BundleEntry::Error);
  PluginBundleHalStorage invalid(storage, "../other");
  EXPECT_FALSE(invalid.valid());
  EXPECT_EQ(invalid.inspect(live), BundleEntry::Error);
}

TEST_F(BundleHalTest, MissingAndIoErrorAreNotInterchangeable) {
  EXPECT_EQ(adapter.inspect(live), BundleEntry::Missing);
  storage.failInspect = true;
  EXPECT_EQ(adapter.inspect(live), BundleEntry::Error);
  EXPECT_EQ(txn.publish("example", verify, &storage), BundleResult::StorageError);
  storage.failInspect = false;
  storage.setReady(false);
  EXPECT_EQ(adapter.inspect(live), BundleEntry::Error);
}

TEST_F(BundleHalTest, ExactJournalReadsAndNoReplacement) {
  uint8_t record[32]{}, read[32]{};
  record[7] = 42;
  ASSERT_TRUE(adapter.createJournal(journal, record, sizeof(record)));
  EXPECT_FALSE(adapter.createJournal(journal, record, sizeof(record)));
  ASSERT_TRUE(adapter.readJournal(journal, read, sizeof(read)));
  EXPECT_EQ(read[7], 42);
  storage.addFile(journal, "bad");
  EXPECT_FALSE(adapter.readJournal(journal, read, sizeof(read)));
  EXPECT_FALSE(adapter.readJournal(journal, read, 1));
}

TEST_F(BundleHalTest, RefusesDirectoryAtTemporaryJournalName) {
  uint8_t record[32]{};
  const std::string temp = std::string(journal) + ".tmp";
  storage.addDirectory(temp);
  EXPECT_FALSE(adapter.createJournal(journal, record, sizeof(record)));
  EXPECT_TRUE(storage.exists(temp.c_str()));
  EXPECT_FALSE(storage.exists(journal));
}

TEST_F(BundleHalTest, FailedCleanupCanResumeWithoutRestoringBackup) {
  populate(live, "old");
  populate(stage, "verified");
  storage.failRemove = true;
  ASSERT_EQ(txn.publish("example", verify, &storage), BundleResult::RecoveryRequired);
  EXPECT_TRUE(storage.exists(backup));
  EXPECT_TRUE(verify(&storage, live));
  storage.failRemove = false;
  EXPECT_EQ(txn.recover("example", verify, &storage), BundleResult::Ok);
  EXPECT_FALSE(storage.exists(backup));
}

TEST_F(BundleHalTest, CleanupIsBoundedAndCanResume) {
  populate(backup, "old");
  for (int i = 0; i < 140; ++i) storage.addFile(std::string(backup) + "/file-" + std::to_string(i), "x");
  EXPECT_FALSE(adapter.removeDirectory(backup));
  EXPECT_TRUE(storage.exists(backup));
  EXPECT_TRUE(adapter.removeDirectory(backup));
  EXPECT_FALSE(storage.exists(backup));
}

TEST_F(BundleHalTest, ExcessDepthDoesNotEscapeOrRecurseIndefinitely) {
  storage.addDirectory(backup);
  std::string dir = backup;
  for (int i = 0; i < 10; ++i) {
    dir += "/d";
    storage.addDirectory(dir);
  }
  EXPECT_FALSE(adapter.removeDirectory(backup));
  EXPECT_TRUE(storage.exists(dir.c_str()));
}
}  // namespace
