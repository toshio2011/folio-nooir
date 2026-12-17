#include <gtest/gtest.h>
#include <openssl/evp.h>

#include <array>
#include <cstring>
#include <string>

#include "HalStorage.h"
#include "PluginHubLocalInstall.h"

namespace {
using namespace PluginHubOffline;

class FixtureInventory final : public InventoryAuthorizer {
 public:
  bool allowed = true;
  bool authorize(const char*, const char*, const VerifiedFileSpec*, size_t) override { return allowed; }
};

std::array<uint8_t, 32> sha256(const std::string& bytes) {
  std::array<uint8_t, 32> digest{};
  unsigned length = 0;
  EXPECT_EQ(EVP_Digest(bytes.data(), bytes.size(), digest.data(), &length, EVP_sha256(), nullptr), 1);
  EXPECT_EQ(length, digest.size());
  return digest;
}

VerifiedFileSpec specFor(const char* name, const std::string& bytes) {
  VerifiedFileSpec spec{};
  spec.name = name;
  spec.bytes = static_cast<uint32_t>(bytes.size());
  const auto digest = sha256(bytes);
  std::memcpy(spec.sha256, digest.data(), digest.size());
  return spec;
}

TEST(PluginHubLocalInstall, ResolvesExplicitImportsBeforeCompatibleRoots) {
  HalStorage storage;
  storage.addDirectory("/plugins/demo");
  storage.addFile("/plugins/demo/manifest.json", "{}");
  storage.addDirectory("/plugins/import/demo");
  storage.addFile("/plugins/import/demo/manifest.json", "{}");
  FixtureInventory inventory;
  LocalInstallService manager(storage, inventory);
  char path[192] = {};

  EXPECT_EQ(manager.resolveSourceDirectory("demo", path, sizeof(path)), LocalSourceResult::Found);
  EXPECT_STREQ(path, "/plugins/import/demo");
}

TEST(PluginHubLocalInstall, SkipsIncompleteSourceAndFindsNextValidRoot) {
  HalStorage storage;
  storage.addDirectory("/plugins/import/demo");
  storage.addDirectory("/.plugins/demo");
  storage.addFile("/.plugins/demo/manifest.json", "{}");
  FixtureInventory inventory;
  LocalInstallService manager(storage, inventory);
  char path[192] = {};

  EXPECT_EQ(manager.resolveSourceDirectory("demo", path, sizeof(path)), LocalSourceResult::Found);
  EXPECT_STREQ(path, "/.plugins/demo");
}

TEST(PluginHubLocalInstall, SkipsFileNameCollisionInHigherPriorityRoot) {
  HalStorage storage;
  storage.addFile("/plugins/import/demo", "not a directory");
  storage.addDirectory("/.plugins/demo");
  storage.addFile("/.plugins/demo/manifest.json", "{}");
  FixtureInventory inventory;
  LocalInstallService manager(storage, inventory);
  char path[192] = {};

  EXPECT_EQ(manager.resolveSourceDirectory("demo", path, sizeof(path)), LocalSourceResult::Found);
  EXPECT_STREQ(path, "/.plugins/demo");
}

TEST(PluginHubLocalInstall, ResolverRejectsUnsafeIdsAndKeepsOutputEmpty) {
  HalStorage storage;
  FixtureInventory inventory;
  LocalInstallService manager(storage, inventory);
  char path[192] = "stale";

  EXPECT_EQ(manager.resolveSourceDirectory("../demo", path, sizeof(path)), LocalSourceResult::InvalidId);
  EXPECT_STREQ(path, "");
  EXPECT_EQ(manager.resolveSourceDirectory("demo", path, 1), LocalSourceResult::PathTooLong);
  EXPECT_STREQ(path, "");
}

TEST(PluginHubLocalInstall, ResolverFailsClosedForBusyAndUnavailableStorage) {
  HalStorage storage;
  storage.addDirectory("/plugins/import/demo");
  storage.addFile("/plugins/import/demo/manifest.json", "{}");
  storage.addFile("/plugins/import/demo/.installing", "");
  FixtureInventory inventory;
  LocalInstallService manager(storage, inventory);
  char path[192] = {};

  EXPECT_EQ(manager.resolveSourceDirectory("demo", path, sizeof(path)), LocalSourceResult::Busy);
  storage.setReady(false);
  EXPECT_EQ(manager.resolveSourceDirectory("demo", path, sizeof(path)), LocalSourceResult::StorageUnavailable);
  EXPECT_STREQ(path, "");
}

TEST(PluginHubLocalInstall, InstallsUpdatesAndRemovesVerifiedSdDirectory) {
  HalStorage storage;
  storage.addDirectory("/plugins/import/demo");
  const std::string first = "const version = 1;";
  storage.addFile("/plugins/import/demo/plugin.js", first);
  FixtureInventory inventory;
  LocalInstallService manager(storage, inventory);
  auto firstSpec = specFor("plugin.js", first);

  EXPECT_EQ(manager.installFromSd("/plugins/import/demo", "demo", "1.0.0", &firstSpec, 1),
            LocalInstallResult::InstalledOrUpdated);
  const auto* installed = storage.node("/.crosspoint/plugins/demo/plugin.js");
  ASSERT_NE(installed, nullptr);
  EXPECT_EQ(installed->contents, first);

  const std::string second = "const version = 2;";
  storage.addFile("/plugins/import/demo/plugin.js", second);
  auto secondSpec = specFor("plugin.js", second);
  EXPECT_EQ(manager.installFromSd("/plugins/import/demo", "demo", "2.0.0", &secondSpec, 1),
            LocalInstallResult::InstalledOrUpdated);
  installed = storage.node("/.crosspoint/plugins/demo/plugin.js");
  ASSERT_NE(installed, nullptr);
  EXPECT_EQ(installed->contents, second);

  EXPECT_EQ(manager.removeManaged("demo"), LocalInstallResult::Removed);
  EXPECT_EQ(storage.node("/.crosspoint/plugins/demo"), nullptr);
  EXPECT_EQ(storage.node("/plugins/import/demo/plugin.js")->contents, second);
}

TEST(PluginHubLocalInstall, RecoversOnlyJournalStatesSafeWithoutAnInventory) {
  {
    HalStorage storage;
    storage.addDirectory("/plugins/import/demo");
    const std::string script = "const version = 1;";
    storage.addFile("/plugins/import/demo/plugin.js", script);
    auto spec = specFor("plugin.js", script);
    FixtureInventory inventory;
    LocalInstallService manager(storage, inventory);

    storage.failRename = true;
    EXPECT_EQ(manager.installFromSd("/plugins/import/demo", "demo", "1.0.0", &spec, 1),
              LocalInstallResult::StorageError);
    storage.failRename = false;

    EXPECT_EQ(manager.recoverInterrupted("demo"), LocalInstallResult::Recovered);
    EXPECT_EQ(storage.node("/.crosspoint/plugins/demo"), nullptr);
    EXPECT_EQ(storage.node("/.crosspoint/plugins/.demo.plugin-part"), nullptr);
    EXPECT_EQ(storage.node("/plugins/import/demo/plugin.js")->contents, script);
  }
  {
    HalStorage storage;
    storage.addDirectory("/plugins/import/demo");
    const std::string script = "const version = 1;";
    storage.addFile("/plugins/import/demo/plugin.js", script);
    auto spec = specFor("plugin.js", script);
    FixtureInventory inventory;
    LocalInstallService manager(storage, inventory);
    ASSERT_EQ(manager.installFromSd("/plugins/import/demo", "demo", "1.0.0", &spec, 1),
              LocalInstallResult::InstalledOrUpdated);

    storage.failRemove = true;
    EXPECT_EQ(manager.removeManaged("demo"), LocalInstallResult::RecoveryRequired);
    storage.failRemove = false;
    EXPECT_EQ(manager.recoverInterrupted("demo"), LocalInstallResult::Removed);
    EXPECT_EQ(storage.node("/.crosspoint/plugins/demo"), nullptr);
  }
}

TEST(PluginHubLocalInstall, RejectsUnauthorizedInventoryBeforeFilesystemMutation) {
  HalStorage storage;
  storage.addDirectory("/plugins/import/demo");
  const std::string script = "const version = 1;";
  storage.addFile("/plugins/import/demo/plugin.js", script);
  auto spec = specFor("plugin.js", script);
  FixtureInventory inventory;
  inventory.allowed = false;
  LocalInstallService manager(storage, inventory);

  EXPECT_EQ(manager.installFromSd("/plugins/import/demo", "demo", "1.0.0", &spec, 1), LocalInstallResult::Unauthorized);
  EXPECT_EQ(storage.node("/.crosspoint/plugins/demo"), nullptr);
}

TEST(PluginHubLocalInstall, RejectsExtraFilesAndCleansPrivateStage) {
  HalStorage storage;
  storage.addDirectory("/plugins/import/demo");
  const std::string script = "const version = 1;";
  storage.addFile("/plugins/import/demo/plugin.js", script);
  storage.addFile("/plugins/import/demo/unlisted.txt", "extra");
  auto spec = specFor("plugin.js", script);
  FixtureInventory inventory;
  LocalInstallService manager(storage, inventory);

  EXPECT_EQ(manager.installFromSd("/plugins/import/demo", "demo", "1.0.0", &spec, 1), LocalInstallResult::SourceError);
  EXPECT_EQ(storage.node("/.crosspoint/plugins/.demo.plugin-part"), nullptr);
  EXPECT_EQ(storage.node("/.crosspoint/plugins/demo"), nullptr);
}

TEST(PluginHubLocalInstall, RejectsPathsOutsideSupportedSdPluginRoots) {
  HalStorage storage;
  auto spec = specFor("plugin.js", "script");
  FixtureInventory inventory;
  LocalInstallService manager(storage, inventory);
  EXPECT_EQ(manager.installFromSd("/books/demo", "demo", "1.0.0", &spec, 1), LocalInstallResult::InvalidInput);
  EXPECT_EQ(manager.installFromSd("/plugins/import/../demo", "demo", "1.0.0", &spec, 1),
            LocalInstallResult::InvalidInput);
}

TEST(PluginHubLocalInstall, FailedUpdatePreservesPreviouslyInstalledPackage) {
  HalStorage storage;
  storage.addDirectory("/plugins/import/demo");
  const std::string first = "const version = 1;";
  storage.addFile("/plugins/import/demo/plugin.js", first);
  FixtureInventory inventory;
  LocalInstallService manager(storage, inventory);
  auto firstSpec = specFor("plugin.js", first);
  ASSERT_EQ(manager.installFromSd("/plugins/import/demo", "demo", "1.0.0", &firstSpec, 1),
            LocalInstallResult::InstalledOrUpdated);

  const std::string second = "const version = 2;";
  storage.addFile("/plugins/import/demo/plugin.js", second);
  auto invalidUpdate = specFor("plugin.js", second);
  invalidUpdate.sha256[0] ^= 0xff;
  EXPECT_EQ(manager.installFromSd("/plugins/import/demo", "demo", "2.0.0", &invalidUpdate, 1),
            LocalInstallResult::VerificationFailed);

  const auto* installed = storage.node("/.crosspoint/plugins/demo/plugin.js");
  ASSERT_NE(installed, nullptr);
  EXPECT_EQ(installed->contents, first);
  EXPECT_EQ(storage.node("/.crosspoint/plugins/.demo.plugin-part"), nullptr);
}

TEST(PluginHubLocalInstall, CancellationBeforeCopyDoesNotCreateManagedState) {
  HalStorage storage;
  storage.addDirectory("/plugins/import/demo");
  const std::string script = "const version = 1;";
  storage.addFile("/plugins/import/demo/plugin.js", script);
  auto spec = specFor("plugin.js", script);
  FixtureInventory inventory;
  LocalInstallService manager(storage, inventory);
  bool cancel = true;

  EXPECT_EQ(manager.installFromSd("/plugins/import/demo", "demo", "1.0.0", &spec, 1, &cancel),
            LocalInstallResult::Canceled);
  EXPECT_EQ(storage.node("/.crosspoint/plugins/demo"), nullptr);
  EXPECT_EQ(storage.node("/.crosspoint/plugins/.demo.plugin-part"), nullptr);
}

class AuthenticatedFixtureProvider final : public AuthenticatedPluginInventoryProvider {
 public:
  AuthenticatedFixtureProvider(const char* id, const char* version, const VerifiedFileSpec& spec) {
    files_[0] = {spec.name, spec.bytes, spec.sha256};
    view_.id = id;
    view_.version = version;
    view_.source = InventorySource::NooirRelease;
    view_.catalogUrl = "https://github.com/toshio2011/folio-nooir/releases";
    view_.packageUrl = "https://github.com/toshio2011/folio-nooir/releases/download/dev-fixture/package";
    view_.catalogSequence = 1;
    view_.catalogSha256 = catalogDigest_;
    view_.files = files_;
    view_.fileCount = 1;
  }

  InventoryLookup resolve(const char* id, const char* deviceId, const char* firmwareId,
                          const AuthenticatedPluginInventoryView*& output) override {
    output = nullptr;
    if (!id || std::strcmp(id, view_.id) != 0) return InventoryLookup::NotFound;
    if (!deviceId || std::strcmp(deviceId, "x4") != 0 || !firmwareId || std::strcmp(firmwareId, "1.6.8-dev") != 0)
      return InventoryLookup::Incompatible;
    output = &view_;
    return InventoryLookup::Verified;
  }

 private:
  uint8_t catalogDigest_[32]{};
  InventoryFileView files_[1]{};
  AuthenticatedPluginInventoryView view_{};
};

TEST(PluginHubLocalInstall, AuthenticatedProviderInventoryAuthorizesTheExistingTransaction) {
  HalStorage storage;
  storage.addDirectory("/plugins/import/sample-plugin");
  const std::string script = "const version = 1;";
  storage.addFile("/plugins/import/sample-plugin/plugin.js", script);
  auto spec = specFor("plugin.js", script);
  AuthenticatedFixtureProvider provider("sample-plugin", "1.0.0", spec);
  AuthenticatedInventoryAuthorizer authorizer(provider, "x4", "1.6.8-dev");
  LocalInstallService manager(storage, authorizer);

  EXPECT_EQ(manager.installFromSd("/plugins/import/sample-plugin", "sample-plugin", "1.0.0", &spec, 1),
            LocalInstallResult::InstalledOrUpdated);
  const auto* installed = storage.node("/.crosspoint/plugins/sample-plugin/plugin.js");
  ASSERT_NE(installed, nullptr);
  EXPECT_EQ(installed->contents, script);
}

}  // namespace
