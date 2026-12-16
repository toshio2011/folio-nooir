#include <HalStorage.h>
#include <gtest/gtest.h>
#include <openssl/ec.h>
#include <openssl/evp.h>
#include <openssl/obj_mac.h>

#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "PluginBundleHalStorage.h"
#include "PluginPackageVerifier.h"

namespace {
using namespace PluginHubOffline;

constexpr char kManifest[] =
    R"({"name":"example","title":"Example","version":"1.2.3","files":["manifest.json","plugin.js"]})";

// Generate the external test inventory using OpenSSL's independent one-shot
// API. The production verifier uses the streaming API and actual storage reads.
VerifiedFileSpec manifestSpec(const char* bytes) {
  VerifiedFileSpec spec{"manifest.json", static_cast<uint32_t>(strlen(bytes)), {}};
  unsigned length = 0;
  if (EVP_Digest(bytes, spec.bytes, spec.sha256, &length, EVP_sha256(), nullptr) != 1 || length != 32)
    ADD_FAILURE() << "Could not construct SHA-256 fixture";
  return spec;
}

const VerifiedFileSpec kFiles[] = {
    manifestSpec(kManifest),
    {"plugin.js", 5, {0x2c, 0xf2, 0x4d, 0xba, 0x5f, 0xb0, 0xa3, 0x0e, 0x26, 0xe8, 0x3b, 0x2a, 0xc5, 0xb9, 0xe2, 0x9e,
                      0x1b, 0x16, 0x1e, 0x5c, 0x1f, 0xa7, 0x42, 0x5e, 0x73, 0x04, 0x33, 0x62, 0x93, 0x8b, 0x98, 0x24}},
};

VerifiedFileSpec fileSpec(const char* name, const char* bytes) {
  VerifiedFileSpec spec{name, static_cast<uint32_t>(strlen(bytes)), {}};
  unsigned length = 0;
  if (EVP_Digest(bytes, spec.bytes, spec.sha256, &length, EVP_sha256(), nullptr) != 1 || length != 32)
    ADD_FAILURE() << "Could not construct SHA-256 fixture";
  return spec;
}

class PackageVerifierTest : public testing::Test {
 protected:
  HalStorage storage;
  PluginPackageVerifier verifier{storage, "example", "1.2.3", kFiles, 2};
  char live[BundleTransaction::kPathCapacity], stage[BundleTransaction::kPathCapacity];
  char backup[BundleTransaction::kPathCapacity], journal[BundleTransaction::kPathCapacity];
  void SetUp() override {
    storage.addDirectory("/.crosspoint");
    storage.addDirectory("/.crosspoint/plugins");
    ASSERT_TRUE(BundleTransaction::pathsFor("example", live, stage, backup, journal));
    storage.addDirectory(stage);
    storage.addFile(std::string(stage) + "/manifest.json", kManifest);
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

TEST_F(PackageVerifierTest, AcceptsCrossPointSurfaceCombinationsWithoutManifest) {
  ASSERT_TRUE(storage.remove((std::string(stage) + "/manifest.json").c_str()));

  const auto pluginOnly = PluginPackageVerifier(storage, "example", "1.2.3", &kFiles[1], 1);
  EXPECT_TRUE(pluginOnly.valid());
  EXPECT_TRUE(pluginOnly.verify(stage));

  ASSERT_TRUE(storage.remove((std::string(stage) + "/plugin.js").c_str()));
  constexpr char device[] = R"({"title":"Example device plugin","events":{"subscribe":["reader.progress"]}})";
  storage.addFile(std::string(stage) + "/device.json", device);
  const auto deviceSpec = fileSpec("device.json", device);
  const auto deviceOnly = PluginPackageVerifier(storage, "example", "1.2.3", &deviceSpec, 1);
  EXPECT_TRUE(deviceOnly.valid());
  EXPECT_TRUE(deviceOnly.verify(stage));

  storage.addFile(std::string(stage) + "/plugin.js", "hello");
  const VerifiedFileSpec both[] = {kFiles[1], deviceSpec};
  const auto combined = PluginPackageVerifier(storage, "example", "1.2.3", both, 2);
  EXPECT_TRUE(combined.valid());
  EXPECT_TRUE(combined.verify(stage));
}

TEST_F(PackageVerifierTest, InstallsAndRemovesDeviceOnlyBundleWithJournalTransaction) {
  ASSERT_TRUE(storage.remove((std::string(stage) + "/manifest.json").c_str()));
  ASSERT_TRUE(storage.remove((std::string(stage) + "/plugin.js").c_str()));
  constexpr char device[] = R"({"title":"Device-only plugin","events":{"subscribe":["reader.progress"]}})";
  storage.addFile(std::string(stage) + "/device.json", device);
  const auto deviceSpec = fileSpec("device.json", device);
  PluginPackageVerifier deviceVerifier(storage, "example", "1.2.3", &deviceSpec, 1);
  ASSERT_TRUE(deviceVerifier.valid());

  PluginBundleHalStorage adapter(storage, "example");
  BundleTransaction transaction(adapter);
  EXPECT_EQ(transaction.publish("example", PluginPackageVerifier::callback, &deviceVerifier), BundleResult::Ok);
  EXPECT_TRUE(deviceVerifier.verify(live));
  EXPECT_EQ(transaction.remove("example"), BundleResult::Removed);
  EXPECT_FALSE(storage.exists(live));
}

TEST_F(PackageVerifierTest, RejectsManifestOnlyInventory) {
  ASSERT_TRUE(storage.remove((std::string(stage) + "/plugin.js").c_str()));
  const auto manifestOnly = PluginPackageVerifier(storage, "example", "1.2.3", kFiles, 1);
  EXPECT_FALSE(manifestOnly.valid());
  EXPECT_FALSE(manifestOnly.verify(stage));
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
  for (const char* name :
       {"../plugin.js", "a/b", "a\\b", "a:foo", ".hidden", "a.", "a ", "MANIFEST.JSON", "plugin~1.js"}) {
    specs[1].name = name;
    EXPECT_FALSE(PluginPackageVerifier(storage, "example", "1.2.3", specs, 2).valid()) << name;
  }
  VerifiedFileSpec manifestAlias[] = {kFiles[0], kFiles[1]};
  manifestAlias[0].name = "MANIFEST.JSON";
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", "1.2.3", manifestAlias, 2).valid());
  EXPECT_FALSE(PluginPackageVerifier(storage, "../example", "1.2.3", kFiles, 2).valid());
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", "1.2.3", nullptr, 2).valid());
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", "1.2.3", kFiles, 1).valid());
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", "1.2.3", kFiles, 65).valid());
}

TEST_F(PackageVerifierTest, RejectsOversizedInventoryAndEmptyRuntime) {
  VerifiedFileSpec specs[2] = {kFiles[0], kFiles[1]};
  specs[1].bytes = PluginPackageVerifier::kMaxPackageBytes;
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", "1.2.3", specs, 2).valid());
  specs[1].bytes = 0;
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", "1.2.3", specs, 2).valid());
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

TEST_F(PackageVerifierTest, MatchingHashesDoNotAuthorizeWrongPackageIdentity) {
  constexpr char wrong[] = R"({"name":"other","version":"1.2.3"})";
  VerifiedFileSpec specs[] = {manifestSpec(wrong), kFiles[1]};
  storage.addFile(std::string(stage) + "/manifest.json", wrong);
  PluginPackageVerifier check(storage, "example", "1.2.3", specs, 2);
  EXPECT_TRUE(check.valid());
  EXPECT_FALSE(check.verify(stage));
}

TEST_F(PackageVerifierTest, MatchingHashesDoNotAuthorizeWrongVersion) {
  PluginPackageVerifier check(storage, "example", "2.0.0", kFiles, 2);
  EXPECT_TRUE(check.valid());
  EXPECT_FALSE(check.verify(stage));
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", "bad", kFiles, 2).valid());
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", nullptr, kFiles, 2).valid());
}

TEST_F(PackageVerifierTest, MatchingHashesDoNotAuthorizeInvalidManifest) {
  for (const char* malformed :
       {"abc", "{}", R"({"name":"example","version":"1.2.3","version":"1.2.3"})",
        R"({"name":"example","version":"1.2.3")", R"({"name":"example","version":"1.2.3"} trailing)"}) {
    VerifiedFileSpec specs[] = {manifestSpec(malformed), kFiles[1]};
    storage.addFile(std::string(stage) + "/manifest.json", malformed);
    PluginPackageVerifier check(storage, "example", "1.2.3", specs, 2);
    EXPECT_FALSE(check.verify(stage)) << malformed;
  }
}

TEST_F(PackageVerifierTest, ManifestSizeLimitIsCheckedBeforeReading) {
  VerifiedFileSpec specs[] = {kFiles[0], kFiles[1]};
  specs[0].bytes = 4097;
  EXPECT_FALSE(PluginPackageVerifier(storage, "example", "1.2.3", specs, 2).valid());
}

struct SignedDevelopmentFixture {
  PluginPackageVerifier& verifier;
  EVP_PKEY* key;
  std::string payload;
  std::vector<uint8_t> signature;
};

bool verifyDevelopmentFixture(void* context, const char* directory) {
  auto* fixture = static_cast<SignedDevelopmentFixture*>(context);
  if (!fixture || !fixture->key || fixture->signature.empty()) return false;
  EVP_MD_CTX* digest = EVP_MD_CTX_new();
  if (!digest) return false;
  const bool signatureValid =
      EVP_DigestVerifyInit(digest, nullptr, EVP_sha256(), nullptr, fixture->key) == 1 &&
      EVP_DigestVerify(digest, fixture->signature.data(), fixture->signature.size(),
                       reinterpret_cast<const uint8_t*>(fixture->payload.data()), fixture->payload.size()) == 1;
  EVP_MD_CTX_free(digest);
  return signatureValid && fixture->verifier.verify(directory);
}

std::string developmentCatalogPayload() {
  static constexpr char hex[] = "0123456789abcdef";
  std::string payload = "NOOIR_PLUGIN_CATALOG_DEV_V1\\nsequence=1\\nkey_id=ephemeral-test-only\\n";
  payload += "id=example\\nversion=1.2.3\\n";
  for (const auto& file : kFiles) {
    payload += file.name;
    payload += '\\t';
    payload += std::to_string(file.bytes);
    payload += '\\t';
    for (const uint8_t byte : file.sha256) {
      payload += hex[byte >> 4];
      payload += hex[byte & 0x0f];
    }
    payload += '\\n';
  }
  return payload;
}

TEST_F(PackageVerifierTest, EphemeralSignedCatalogGatesRealPackagePublication) {
  EVP_PKEY_CTX* keyContext = EVP_PKEY_CTX_new_id(EVP_PKEY_EC, nullptr);
  ASSERT_NE(keyContext, nullptr);
  ASSERT_EQ(EVP_PKEY_keygen_init(keyContext), 1);
  ASSERT_EQ(EVP_PKEY_CTX_set_ec_paramgen_curve_nid(keyContext, NID_X9_62_prime256v1), 1);
  EVP_PKEY* key = nullptr;
  ASSERT_EQ(EVP_PKEY_keygen(keyContext, &key), 1);
  EVP_PKEY_CTX_free(keyContext);
  ASSERT_NE(key, nullptr);

  SignedDevelopmentFixture fixture{verifier, key, developmentCatalogPayload(), {}};
  EVP_MD_CTX* signer = EVP_MD_CTX_new();
  ASSERT_NE(signer, nullptr);
  ASSERT_EQ(EVP_DigestSignInit(signer, nullptr, EVP_sha256(), nullptr, key), 1);
  size_t signatureSize = 0;
  ASSERT_EQ(EVP_DigestSign(signer, nullptr, &signatureSize, reinterpret_cast<const uint8_t*>(fixture.payload.data()),
                           fixture.payload.size()),
            1);
  fixture.signature.resize(signatureSize);
  ASSERT_EQ(EVP_DigestSign(signer, fixture.signature.data(), &signatureSize,
                           reinterpret_cast<const uint8_t*>(fixture.payload.data()), fixture.payload.size()),
            1);
  fixture.signature.resize(signatureSize);
  EVP_MD_CTX_free(signer);

  PluginBundleHalStorage adapter(storage, "example");
  ASSERT_TRUE(adapter.valid());
  BundleTransaction transaction(adapter);
  const auto trustedSignature = fixture.signature;
  fixture.signature[0] ^= 0x01;
  EXPECT_EQ(transaction.publish("example", verifyDevelopmentFixture, &fixture), BundleResult::VerificationFailed);
  EXPECT_FALSE(storage.exists(live));
  EXPECT_TRUE(storage.exists((std::string(stage) + "/manifest.json").c_str()));

  fixture.signature = trustedSignature;
  EXPECT_EQ(transaction.publish("example", verifyDevelopmentFixture, &fixture), BundleResult::Ok);
  EXPECT_TRUE(storage.exists((std::string(live) + "/manifest.json").c_str()));
  EXPECT_FALSE(storage.exists(stage));
  EXPECT_FALSE(RuntimePolicy::packageMutationEnabled());
  EXPECT_FALSE(RuntimePolicy::executionEnabled());
  EVP_PKEY_free(key);
}

}  // namespace
