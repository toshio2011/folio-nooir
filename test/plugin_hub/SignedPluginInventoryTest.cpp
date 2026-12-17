#include <gtest/gtest.h>
#include <openssl/x509.h>

#include <array>
#include <string>
#include <vector>

#include "SignedPluginInventory.h"

namespace {
using namespace PluginHubOffline;
using namespace AssetCatalog;

constexpr char kCatalog[] = "https://assets.example/nooir/r17/inventory.json";
constexpr char kBase[] = "https://assets.example/nooir/r17/";
constexpr char kHash[] = "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";

class MemorySequenceBackend final : public SequenceBackend {
 public:
  SequenceRead read(Channel, uint8_t slot, uint8_t out[SEQUENCE_RECORD_BYTES]) override {
    if (!written[slot]) return SequenceRead::Missing;
    std::memcpy(out, records[slot].data(), SEQUENCE_RECORD_BYTES);
    return SequenceRead::Found;
  }
  bool write(Channel, uint8_t slot, const uint8_t in[SEQUENCE_RECORD_BYTES]) override {
    std::memcpy(records[slot].data(), in, SEQUENCE_RECORD_BYTES);
    written[slot] = true;
    return true;
  }
  std::array<std::array<uint8_t, SEQUENCE_RECORD_BYTES>, 2> records{};
  bool written[2]{};
};

std::string file(std::string name, std::string path, std::string bytes = "17") {
  return R"({"name":")" + name + R"(","path":")" + path + R"(","bytes":)" + bytes + R"(,"sha256":")" + kHash + R"("})";
}

std::string plugin(const std::string& files, const std::string& devices = R"(["x3","x4"])") {
  return R"({"files":[)" + files + R"(],"firmware":["1.6.8"],"devices":)" + devices +
         R"(,"source":"crosspoint","version":"1.2","id":"demo"})";
}

std::string catalog(const std::string& plugins, const char* channel = "rc") {
  return R"({"plugins":[)" + plugins + R"(],"channel":")" + channel + R"(","schema":"nooir.plugin.inventory.v1"})";
}

class SignedPluginInventoryTest : public testing::Test {
 protected:
  void SetUp() override {
    key.reset(EVP_PKEY_Q_keygen(nullptr, nullptr, "EC", "prime256v1"));
    ASSERT_TRUE(key);
    const int length = i2d_PUBKEY(key.get(), nullptr);
    ASSERT_GT(length, 0);
    der.resize(length);
    auto* cursor = der.data();
    ASSERT_EQ(i2d_PUBKEY(key.get(), &cursor), length);
    ASSERT_TRUE(fingerprint(der.data(), der.size(), keyId));
  }

  TrustAnchor anchor() const { return {keyId, der.data(), der.size()}; }

  static std::unique_ptr<const char[]> payload(const std::string& body) {
    auto bytes = std::make_unique<char[]>(body.size());
    std::memcpy(bytes.get(), body.data(), body.size());
    return bytes;
  }

  std::string sign(const std::string& body, uint64_t sequence) {
    std::string msg("FOLIO-NOOIR-RESOURCE-CATALOG", sizeof("FOLIO-NOOIR-RESOURCE-CATALOG"));
    msg += '\x01';
    for (int shift = 56; shift >= 0; shift -= 8) msg += static_cast<char>(sequence >> shift);
    msg += keyId;
    msg += body;

    std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> ctx(EVP_MD_CTX_new(), EVP_MD_CTX_free);
    if (!ctx || EVP_DigestSignInit(ctx.get(), nullptr, EVP_sha256(), nullptr, key.get()) != 1) return {};
    uint8_t signature[80], digest[32];
    size_t signatureSize = sizeof(signature);
    if (EVP_DigestSign(ctx.get(), signature, &signatureSize, reinterpret_cast<const uint8_t*>(msg.data()),
                       msg.size()) != 1)
      return {};
    if (EVP_Digest(body.data(), body.size(), digest, nullptr, EVP_sha256(), nullptr) != 1) return {};

    uint8_t base64[109];
    EVP_EncodeBlock(base64, signature, signatureSize);
    std::string hex;
    for (uint8_t byte : digest) {
      hex += "0123456789abcdef"[byte >> 4];
      hex += "0123456789abcdef"[byte & 15];
    }
    return R"({"activation":"disabled-until-owner-approved","schema":"nooir.plugin.inventory.signature.v1","sequence":")" +
           std::to_string(sequence) + R"(","keyId":")" + keyId + R"(","catalogSha256":")" + hex +
           R"(","signatureDerBase64":")" + reinterpret_cast<const char*>(base64) + R"("})";
  }

  InventoryLookup load(SignedPluginInventory& provider, const std::string& body, uint64_t sequence = 1) {
    const auto envelope = sign(body, sequence);
    EXPECT_FALSE(envelope.empty());
    return provider.load(payload(body), body.size(), envelope, kCatalog);
  }

  std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key{nullptr, EVP_PKEY_free};
  std::vector<uint8_t> der;
  char keyId[65]{};
  MemorySequenceBackend backend;
  SequenceStore sequences{backend};
};

TEST_F(SignedPluginInventoryTest, AuthenticatesAndReturnsExactCompatibleInventory) {
  const auto body = catalog(plugin(file("plugin.js", "demo/1.2/plugin.js")));
  SignedPluginInventory provider(anchor(), Channel::Rc, sequences, kCatalog, kBase);
  ASSERT_EQ(load(provider, body), InventoryLookup::Verified);
  const AuthenticatedPluginInventoryView* view = nullptr;
  EXPECT_EQ(provider.resolve("demo", "x", "1.6.8", view), InventoryLookup::Incompatible);
  EXPECT_EQ(provider.resolve("demo", "x3", "1.6", view), InventoryLookup::Incompatible);
  EXPECT_EQ(provider.resolve("other", "x3", "1.6.8", view), InventoryLookup::NotFound);
  ASSERT_EQ(provider.resolve("demo", "x3", "1.6.8", view), InventoryLookup::Verified);
  ASSERT_NE(view, nullptr);
  EXPECT_TRUE(validAuthenticatedInventory(*view));
  EXPECT_EQ(view->source, InventorySource::CrossPointHub);
  EXPECT_STREQ(view->version, "1.2");
  ASSERT_EQ(view->fileCount, 1u);
  EXPECT_STREQ(view->files[0].name, "plugin.js");
  EXPECT_EQ(view->files[0].bytes, 17u);
  EXPECT_EQ(view->files[0].sha256[1], 0x23);
  EXPECT_EQ(provider.relativeFilePath(0), "demo/1.2/plugin.js");
  uint64_t accepted = 0;
  EXPECT_EQ(sequences.load(Channel::Rc, accepted), SequenceStatus::Empty);
  EXPECT_EQ(provider.commitPublishedSequence(), SequenceStatus::Ok);
  EXPECT_EQ(load(provider, body), InventoryLookup::Verified);
  EXPECT_EQ(load(provider, body + "\n"), InventoryLookup::Untrusted);
}

TEST_F(SignedPluginInventoryTest, RejectsSignedInvalidSchemasAndPaths) {
  const auto asset = file("plugin.js", "demo/1.2/plugin.js");
  SignedPluginInventory provider(anchor(), Channel::Rc, sequences, kCatalog, kBase);
  for (const auto& invalid : {
           catalog(plugin(asset), "stable"),
           catalog(plugin(asset) + "," + plugin(asset)),
           catalog(plugin(asset, R"(["x3","x3"])")),
           catalog(plugin(asset + "," + file("PLUGIN.JS", "test.js"))),
           catalog(plugin(file("plugin.js", "../plugin.js"))),
           catalog(plugin(file("plugin.js", "x/%2e%2e/plugin.js"))),
           catalog(plugin(file("plugin.js", "plugin.js", "01"))),
           catalog(plugin(file("plugin.js", "plugin.js", "4194305"))),
           catalog(plugin(asset)) + "{}",
           R"({"schema":"nooir.plugin.inventory.v1","schema":"nooir.plugin.inventory.v1","plugins":[]})" +
               std::string(),
       }) {
    EXPECT_EQ(load(provider, invalid), InventoryLookup::Untrusted) << invalid;
    const AuthenticatedPluginInventoryView* view = nullptr;
    EXPECT_EQ(provider.resolve("demo", "x3", "1.6.8", view), InventoryLookup::Untrusted);
    EXPECT_EQ(view, nullptr);
  }
}

TEST_F(SignedPluginInventoryTest, RejectsTamperingForeignOriginAndRollback) {
  const auto body = catalog(plugin(file("plugin.js", "demo/1.2/plugin.js")));
  SignedPluginInventory provider(anchor(), Channel::Rc, sequences, kCatalog, kBase);
  const auto envelope = sign(body, 2);
  const auto modified = body + " ";
  const auto otherEnvelope = sign(modified, 2);
  const auto sigMember = envelope.find(R"("signatureDerBase64":)");
  ASSERT_NE(sigMember, std::string::npos);
  const auto mixed =
      otherEnvelope.substr(0, otherEnvelope.find(R"("signatureDerBase64":)")) + envelope.substr(sigMember);
  EXPECT_EQ(provider.load(payload(modified), modified.size(), mixed, kCatalog), InventoryLookup::Untrusted);
  EXPECT_EQ(provider.load(payload(body), body.size(), envelope, "https://other.example/inventory.json"),
            InventoryLookup::Untrusted);
  EXPECT_EQ(provider.load(payload(modified), modified.size(), envelope, kCatalog), InventoryLookup::Untrusted);
  ASSERT_EQ(load(provider, body, 2), InventoryLookup::Verified);
  const AuthenticatedPluginInventoryView* view = nullptr;
  ASSERT_EQ(provider.resolve("demo", "x3", "1.6.8", view), InventoryLookup::Verified);
  ASSERT_EQ(provider.commitPublishedSequence(), SequenceStatus::Ok);
  EXPECT_EQ(load(provider, body, 1), InventoryLookup::Untrusted);
}
}  // namespace
