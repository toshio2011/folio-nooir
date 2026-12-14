#include <HalStorage.h>
#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include "PluginBundleHalStorage.h"
#include "PluginPackageVerifier.h"

namespace {
using namespace PluginHubOffline;

// SHA-256 test vectors for "abc" and "hello", not self-reported package hashes.
constexpr VerifiedFileSpec kFiles[] = {
    {"manifest.json", 3, {0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea, 0x41, 0x41, 0x40,
                         0xde, 0x5d, 0xae, 0x22, 0x23, 0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17,
                         0x7a, 0x9c, 0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad}},
    {"plugin.js", 5, {0x2c, 0xf2, 0x4d, 0xba, 0x5f, 0xb0, 0xa3, 0x0e, 0x26, 0xe8, 0x3b,
                      0x2a, 0xc5, 0xb9, 0xe2, 0x9e, 0x1b, 0x16, 0x1e, 0x5c, 0x1f, 0xa7,
                      0x42, 0x5e, 0x73, 0x04, 0x33, 0x62, 0x93, 0x8b, 0x98, 0x24}},
};

class PackageVerifierTest : public testing::Test {
 protected:
  HalStorage storage;
  PluginPackageVerifier verifier{storage, "example", kFiles, 2};
  char live[BundleTransaction::kPathCapacity], stage[BundleTransaction::kPathCapacity];
  char backup[BundleTransaction::kPathCapacity], journal[BundleTransaction::kPathCapacity];
  void SetUp() override {
    storage.addDirectory("/.crosspoint");
    storage.addDirectory("/.crosspoint/plugins");
    ASSERT_TRUE(BundleTransaction::pathsFor("example", live, stage, backup, journal));
    storage.addDirectory(stage);
    storage.addFile(std::string(stage) + "/manifest.json", "abc");
    storage.addFile(std::string(stage) + "/plugin.js", "hello");
  }
};

TEST_F(PackageVerifierTest, HashesRealBytesAndPublishesThroughHalTransaction) {
  ASSERT_TRUE(verifier.valid());
  ASSERT_TRUE(verifier.verify(stage));
  PluginBundleHalStorage adapter(storage, "example");
  BundleTransaction txn(adapter);
  ASSERT_EQ(txn.publish("example", PluginPackageVerifier::callback, &verifier), BundleResult::Ok);
  EXPECT_TRUE(verifier.verify(live));
  EXPECT_FALSE(verifier.verify(stage));
  EXPECT_FALSE(storage.exists(journal));
}

TEST_F(PackageVerifierTest, SameSizeTamperingIsRejectedBeforeAnyMutation) {
  storage.addDirectory(live);
  storage.addFile(std::string(live) + "/old.txt", "keep");
  storage.addFile(std::string(stage) + "/plugin.js", "HELLO");
  PluginBundleHalStorage adapter(storage, "example");
  BundleTransaction txn(adapter);
  EXPECT_EQ(txn.publish("example", PluginPackageVerifier::callback, &verifier), BundleResult::VerificationFailed);
  EXPECT_TRUE(storage.exists((std::string(live) + "/old.txt").c_str()));
  EXPECT_FALSE(storage.exists(backup));
  EXPECT_FALSE(storage.exists(journal));
}

TEST_F(PackageVerifierTest, RejectsMissingTruncatedAndOversizedFiles) {
  const auto script = std::string(stage) + "/plugin.js";
  storage.addFile(script, "hell");
  EXPECT_FALSE(verifier.verify(stage));
  storage.addFile(script, "hello!");
  EXPECT_FALSE(verifier.verify(stage));
  ASSERT_TRUE(storage.remove(script.c_str()));
  EXPECT_FALSE(verifier.verify(stage));
}

TEST_F(PackageVerifierTest, RejectsUnlistedFilesAndDirectories) {
  const auto extra = std::string(stage) + "/extra.js";
  storage.addFile(extra, "anything");
  EXPECT_FALSE(verifier.verify(stage));
  ASSERT_TRUE(storage.remove(extra.c_str()));
  storage.addDirectory(std::string(stage) + "/assets");
  EXPECT_FALSE(verifier.verify(stage));
}

TEST_F(PackageVerifierTest, RejectsCaseAliasesAndUnsafeInventory) {
  VerifiedFileSpec specs[2] = {kFiles[0], kFiles[1]};
  for (const char* name : {"../plugin.js", "a/b", "a\\b", "a:foo", ".hidden", "a.", "a ", "MANIFEST.JSON",
                           "plugin~1.js"}) {
    specs[1].name = name;
    EXPECT_FALSE(PluginPackageVerifier(storage, "example", specs, 2).valid()) << name;
  }
  EXPECT_FALSE(PluginPackageVerifier(storage, "../example", kFiles, 2).valid());
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", nullptr, 2).valid());
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", kFiles, 1).valid());
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", kFiles, 65).valid());
}

TEST_F(PackageVerifierTest, RejectsOversizedInventoryAndEmptyRuntime) {
  VerifiedFileSpec specs[2] = {kFiles[0], kFiles[1]};
  specs[1].bytes = PluginPackageVerifier::kMaxPackageBytes;
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", specs, 2).valid());
  specs[1].bytes = 0;
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", specs, 2).valid());
}

TEST_F(PackageVerifierTest, ReadIterationAndCloseFailuresFailClosed) {
  storage.failRead = true;
  EXPECT_FALSE(verifier.verify(stage));
  storage.failRead = false;
  storage.failIteration = true;
  EXPECT_FALSE(verifier.verify(stage));
  storage.failIteration = false;
  storage.failClose = true;
  EXPECT_FALSE(verifier.verify(stage));
  storage.failClose = false;
  EXPECT_TRUE(verifier.verify(stage));
}

TEST_F(PackageVerifierTest, OnlyOwnLiveAndStagePathsAllowed) {
  EXPECT_FALSE(verifier.verify(backup));
  EXPECT_FALSE(verifier.verify("/books"));
  EXPECT_FALSE(verifier.verify(nullptr));
  EXPECT_FALSE(PluginPackageVerifier::callback(nullptr, stage));
  storage.setReady(false);
  EXPECT_FALSE(verifier.verify(stage));
}

}  // namespace
