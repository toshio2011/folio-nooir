#include <gtest/gtest.h>
#include <openssl/x509.h>

#include <array>
#include <string>
#include <vector>

#include "HalStorage.h"
#include "PluginHubActions.h"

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
         R"(,"source":"crosspoint","version":"1.2","id":"demo","capabilities":["ReaderMetadataRead","ReaderProgressEventsV1"]})";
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

TEST_F(SignedPluginInventoryTest, OptionalLegacyCapabilitiesAreEmptyAndUnknownDeclarationsFailClosed) {
  auto legacy = plugin(file("plugin.js", "demo/1.2/plugin.js"));
  const auto capabilities = legacy.find(R"(,"capabilities":)");
  ASSERT_NE(capabilities, std::string::npos);
  legacy.erase(capabilities);
  legacy.push_back('}');
  SignedPluginInventory provider(anchor(), Channel::Rc, sequences, kCatalog, kBase);
  ASSERT_EQ(load(provider, catalog(legacy)), InventoryLookup::Verified);
  const AuthenticatedPluginInventoryView* view = nullptr;
  ASSERT_EQ(provider.resolve("demo", "x3", "1.6.8", view), InventoryLookup::Verified);
  EXPECT_EQ(view->declaredCapabilities, 0u);

  auto unsupported = plugin(file("plugin.js", "demo/1.2/plugin.js"));
  const auto known = unsupported.find("ReaderMetadataRead");
  ASSERT_NE(known, std::string::npos);
  unsupported.replace(known, std::strlen("ReaderMetadataRead"), "UnknownCapability");
  EXPECT_EQ(load(provider, catalog(unsupported), 2), InventoryLookup::Untrusted);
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
class FixtureEnableStore final : public PluginEnableStore {
 public:
  bool enabled(const char*, const uint8_t* digest) override {
    return active && std::memcmp(accepted, digest, sizeof(accepted)) == 0;
  }
  bool grantedCapabilities(const char*, const uint8_t* digest, uint32_t& capabilities) override {
    capabilities = enabled("demo", digest) ? granted : 0;
    return enabled("demo", digest);
  }
  bool set(const char*, const uint8_t* digest, uint32_t capabilities) override {
    active = digest != nullptr;
    granted = active ? capabilities : 0;
    if (active) std::memcpy(accepted, digest, sizeof(accepted));
    return true;
  }

 private:
  bool active = false;
  uint32_t granted = 0;
  uint8_t accepted[32]{};
};

std::string signedAsset(std::string_view script, const char* version) {
  uint8_t digest[32]{};
  EXPECT_EQ(EVP_Digest(script.data(), script.size(), digest, nullptr, EVP_sha256(), nullptr), 1);
  auto record = file("plugin.js", "demo/plugin.js", std::to_string(script.size()));
  std::string hex;
  for (uint8_t byte : digest) {
    hex += "0123456789abcdef"[byte >> 4];
    hex += "0123456789abcdef"[byte & 15];
  }
  record.replace(record.find(kHash), 64, hex);
  auto entry = plugin(record);
  entry.replace(entry.find("1.2"), 3, version);
  return catalog(entry);
}

TEST_F(SignedPluginInventoryTest, SignedSdWorkflowInstallsUpdatesRevokesAndRemoves) {
  HalStorage storage;
  storage.addDirectory("/plugins/import/demo");
  storage.addFile("/plugins/import/demo/plugin.js", "first");
  SignedPluginInventory provider(anchor(), Channel::Rc, sequences, kCatalog, kBase);
  FixtureEnableStore grants;
  PluginHubActions hub(storage, provider, grants, "x3", "1.6.8");
  EXPECT_EQ(hub.install("demo"), LocalInstallResult::Unauthorized);

  ASSERT_EQ(load(provider, signedAsset("first", "1.2.0")), InventoryLookup::Verified);
  ASSERT_TRUE(hub.canInstall("demo"));
  ASSERT_EQ(hub.install("demo"), LocalInstallResult::InstalledOrUpdated);
  EXPECT_TRUE(hub.isManaged("demo"));
  EXPECT_FALSE(hub.isEnabled("demo"));
  EXPECT_EQ(hub.setEnabled("demo", true, {ReaderMetadataRead}), LocalInstallResult::Unauthorized);
  ASSERT_EQ(hub.setEnabled("demo", true), LocalInstallResult::Enabled);
  EXPECT_TRUE(hub.isEnabled("demo"));
  ASSERT_EQ(hub.setEnabled("demo", false), LocalInstallResult::Disabled);
  EXPECT_FALSE(hub.isEnabled("demo"));
  ASSERT_EQ(hub.setEnabled("demo", true), LocalInstallResult::Enabled);

  ASSERT_EQ(load(provider, signedAsset("second", "1.3.0"), 2), InventoryLookup::Verified);
  EXPECT_FALSE(hub.isEnabled("demo"));
  EXPECT_EQ(hub.setEnabled("demo", true), LocalInstallResult::VerificationFailed);
  storage.addFile("/plugins/import/demo/plugin.js", "stale!");
  EXPECT_EQ(hub.install("demo"), LocalInstallResult::VerificationFailed);
  storage.addFile("/plugins/import/demo/plugin.js", "second");
  ASSERT_EQ(hub.install("demo"), LocalInstallResult::InstalledOrUpdated);
  EXPECT_FALSE(hub.isEnabled("demo"));
  ASSERT_EQ(hub.setEnabled("demo", true), LocalInstallResult::Enabled);

  // Tampering invalidates the effective grant, and removal is still available.
  storage.addFile("/.crosspoint/plugins/demo/plugin.js", "TAMPER");
  EXPECT_FALSE(hub.isEnabled("demo"));
  EXPECT_EQ(hub.remove("demo"), LocalInstallResult::Removed);
  EXPECT_FALSE(hub.isManaged("demo"));
  EXPECT_TRUE(storage.exists("/plugins/import/demo/plugin.js"));
}
TEST_F(SignedPluginInventoryTest, OnlineDiscoveryDownloadsVerifiedPackageAndServesEnabledCompanion) {
  HalStorage storage;
  SignedPluginInventory provider(anchor(), Channel::Rc, sequences, kCatalog, kBase);
  FixtureEnableStore grants;
  PluginHubActions hub(storage, provider, grants, "x3", "1.6.8");
  const std::string script = R"(CrossPoint.registerPlugin(host => { host.textContent = "</script>"; });)";
  const auto body = signedAsset(script, "1.2.0");
  const auto envelope = sign(body, 1);
  const std::string envelopeUrl = std::string(kBase) + "inventory.envelope.json";
  std::string asset = script;
  auto fetch = [&](const std::string& url, const PluginHubActions::Chunk& receive, bool*) {
    const std::string* response = nullptr;
    if (url == kCatalog) response = &body;
    if (url == envelopeUrl) response = &envelope;
    if (url == std::string(kBase) + "demo/plugin.js") response = &asset;
    if (!response) return false;
    for (size_t offset = 0; offset < response->size(); offset += 7) {
      const auto* bytes = reinterpret_cast<const uint8_t*>(response->data() + offset);
      if (!receive(bytes, std::min<size_t>(7, response->size() - offset))) return false;
    }
    return true;
  };

  ASSERT_EQ(hub.discover(kCatalog, envelopeUrl.c_str(), fetch), InventoryLookup::Verified);
  char id[kInventoryIdCapacity];
  ASSERT_NE(hub.onlineCandidate(0, id), nullptr);
  EXPECT_STREQ(id, "demo");
  EXPECT_TRUE(storage.exists(PluginHubActions::kCacheCatalog));
  EXPECT_TRUE(storage.exists(PluginHubActions::kCacheEnvelope));
  asset.push_back('!');
  EXPECT_EQ(hub.installOnline(id, fetch), LocalInstallResult::SourceError);
  EXPECT_FALSE(hub.isManaged(id));
  asset = script;
  asset[0] = '!';
  EXPECT_EQ(hub.installOnline(id, fetch), LocalInstallResult::VerificationFailed);
  EXPECT_FALSE(hub.isManaged(id));
  asset = script;
  bool canceled = true;
  EXPECT_EQ(hub.installOnline(id, fetch, &canceled), LocalInstallResult::Canceled);
  ASSERT_EQ(hub.installOnline(id, fetch), LocalInstallResult::InstalledOrUpdated);

  size_t bytes;
  EXPECT_FALSE(hub.readCompanionScript(id, bytes));
  ASSERT_EQ(hub.setEnabled(id, true), LocalInstallResult::Enabled);
  const auto code = hub.readCompanionScript(id, bytes);
  ASSERT_TRUE(code);
  EXPECT_EQ(std::string(reinterpret_cast<const char*>(code.get()), bytes), script);
  storage.addFile("/.crosspoint/plugins/demo/plugin.js", std::string(script.size(), 'x'));
  EXPECT_FALSE(hub.readCompanionScript(id, bytes));
  ASSERT_EQ(hub.setEnabled(id, false), LocalInstallResult::Disabled);
  EXPECT_FALSE(hub.hasCompanionScript(id));
}

TEST_F(SignedPluginInventoryTest, CapabilitiesAndPermissionActionsAreBoundToCurrentSignedInventory) {
  HalStorage storage;
  const std::string script = "CrossPoint.registerPlugin(() => {});";
  storage.addDirectory("/plugins/import/demo");
  storage.addFile("/plugins/import/demo/plugin.js", script);
  SignedPluginInventory provider(anchor(), Channel::Rc, sequences, kCatalog, kBase);
  FixtureEnableStore grants;
  PluginHubActions hub(storage, provider, grants, "x3", "1.6.8");
  ASSERT_EQ(load(provider, signedAsset(script, "1.2.0")), InventoryLookup::Verified);
  const AuthenticatedPluginInventoryView* view = nullptr;
  ASSERT_EQ(provider.resolve("demo", "x3", "1.6.8", view), InventoryLookup::Verified);
  ASSERT_EQ(view->declaredCapabilities, ReaderMetadataRead | ReaderProgressEventsV1);
  std::array<uint8_t, 32> acceptedDigest{};
  std::memcpy(acceptedDigest.data(), view->catalogSha256, acceptedDigest.size());
  std::array<uint8_t, 32> packageDigest{};
  std::memcpy(packageDigest.data(), view->files[0].sha256, packageDigest.size());
  const std::string acceptedVersion = view->version;
  ASSERT_EQ(hub.applyAuthenticatedAction("x3", "demo", acceptedVersion.c_str(), acceptedDigest.data(),
                                         AuthenticatedPluginActionV1::Install),
            LocalInstallResult::InstalledOrUpdated);
  EXPECT_EQ(hub.applyAuthenticatedAction("x3", "demo", acceptedVersion.c_str(), acceptedDigest.data(),
                                         AuthenticatedPluginActionV1::Install),
            LocalInstallResult::InvalidInput);
  EXPECT_EQ(hub.applyAuthenticatedAction("x3", "demo", "stale-version", acceptedDigest.data(),
                                         AuthenticatedPluginActionV1::Update),
            LocalInstallResult::Unauthorized);
  EXPECT_EQ(hub.applyAuthenticatedAction("x4", "demo", acceptedVersion.c_str(), acceptedDigest.data(),
                                         AuthenticatedPluginActionV1::Update),
            LocalInstallResult::Unauthorized);

  PermissionGrantV1 grant{};
  grant.grantedCapabilities = ReaderProgressEventsV1;
  std::memcpy(grant.catalogSha256, view->catalogSha256, sizeof(grant.catalogSha256));
  grant.digestBound = true;
  EXPECT_EQ(hub.applyAuthenticatedAction("x3", "demo", view->version, view->catalogSha256,
                                         AuthenticatedPluginActionV1::Enable, grant),
            LocalInstallResult::Enabled);
  ReaderEventV1 event{};
  std::strcpy(event.bookId, "0123456789abcdef0123456789abcdef");
  event.currentPage = 4;
  event.totalPages = 10;
  EXPECT_TRUE(
      hub.authorizeReaderProgressEvent("demo", view->version, view->catalogSha256, view->files[0].sha256, "x3", event));
  EXPECT_FALSE(hub.authorizeReaderMetadataRead("demo", view->version, view->catalogSha256));
  EXPECT_FALSE(
      hub.authorizeReaderProgressEvent("demo", view->version, view->catalogSha256, view->files[0].sha256, "x4", event));
  event.currentPage = 11;
  EXPECT_FALSE(
      hub.authorizeReaderProgressEvent("demo", view->version, view->catalogSha256, view->files[0].sha256, "x3", event));
  event.currentPage = 4;
  uint8_t wrongPackage[32]{};
  EXPECT_FALSE(hub.authorizeReaderProgressEvent("demo", view->version, view->catalogSha256, wrongPackage, "x3", event));
  PermissionGrantV1 undeclared = grant;
  undeclared.grantedCapabilities |= 1u << 7;
  EXPECT_EQ(hub.setEnabled("demo", true, undeclared), LocalInstallResult::Unauthorized);
  PermissionGrantV1 staleGrant = grant;
  staleGrant.catalogSha256[0] ^= 0xff;
  EXPECT_EQ(hub.setEnabled("demo", true, staleGrant), LocalInstallResult::Unauthorized);
  grant.grantedCapabilities |= ReaderMetadataRead;
  EXPECT_EQ(hub.setEnabled("demo", true, grant), LocalInstallResult::Enabled);
  EXPECT_TRUE(hub.authorizeReaderMetadataRead("demo", view->version, view->catalogSha256));

  const auto newer = signedAsset(script, "1.3.0");
  ASSERT_EQ(load(provider, newer, 2), InventoryLookup::Verified);
  EXPECT_FALSE(hub.isEnabled("demo"));
  EXPECT_EQ(hub.applyAuthenticatedAction("x3", "demo", acceptedVersion.c_str(), acceptedDigest.data(),
                                         AuthenticatedPluginActionV1::Disable),
            LocalInstallResult::Unauthorized);
  EXPECT_EQ(hub.setEnabled("demo", true, grant), LocalInstallResult::Unauthorized);
  EXPECT_FALSE(hub.authorizeReaderProgressEvent("demo", acceptedVersion.c_str(), acceptedDigest.data(),
                                                packageDigest.data(), "x3", event));
}
}  // namespace
