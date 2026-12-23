#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstring>

#include "AuthenticatedPluginInventory.h"

namespace {
using namespace PluginHubOffline;

struct Fixture {
  std::array<uint8_t, 32> catalogDigest{};
  std::array<uint8_t, 32> fileDigest{};
  InventoryFileView files[2]{{"plugin.js", 128, fileDigest.data()}, {"manifest.json", 64, fileDigest.data()}};
  AuthenticatedPluginInventoryView view{
      "sample-plugin",
      "1.2.3",
      InventorySource::NooirRelease,
      "https://github.com/toshio2011/folio-nooir/releases/tag/resources-stable-1",
      "https://github.com/toshio2011/folio-nooir/releases/download/resources-stable-1/a.zip",
      1,
      catalogDigest.data(),
      files,
      2,
      0};
};

struct Spec {
  const char* name;
  uint32_t bytes;
  uint8_t sha256[32];
};

TEST(AuthenticatedPluginInventory, AcceptsVerifiedSourceVersionAndExactFileInventory) {
  Fixture fixture;
  Spec specs[2]{{"plugin.js", 128, {}}, {"manifest.json", 64, {}}};
  std::memcpy(specs[0].sha256, fixture.fileDigest.data(), fixture.fileDigest.size());
  std::memcpy(specs[1].sha256, fixture.fileDigest.data(), fixture.fileDigest.size());
  EXPECT_TRUE(validAuthenticatedInventory(fixture.view));
  EXPECT_TRUE(matchesInstallRequest(fixture.view, "sample-plugin", "1.2.3", specs, 2));
}

TEST(AuthenticatedPluginInventory, RejectsChangedIdentityVersionOrFileEvidence) {
  Fixture fixture;
  Spec specs[2]{{"plugin.js", 128, {}}, {"manifest.json", 64, {}}};
  for (auto& spec : specs) std::memcpy(spec.sha256, fixture.fileDigest.data(), fixture.fileDigest.size());
  EXPECT_FALSE(matchesInstallRequest(fixture.view, "other-plugin", "1.2.3", specs, 2));
  EXPECT_FALSE(matchesInstallRequest(fixture.view, "sample-plugin", "1.2.4", specs, 2));
  specs[0].bytes++;
  EXPECT_FALSE(matchesInstallRequest(fixture.view, "sample-plugin", "1.2.3", specs, 2));
  specs[0].bytes--;
  specs[0].sha256[0]++;
  EXPECT_FALSE(matchesInstallRequest(fixture.view, "sample-plugin", "1.2.3", specs, 2));
}

TEST(AuthenticatedPluginInventory, RejectsUntrustedSourcesAndUnsafeUrlsOrFiles) {
  Fixture fixture;
  EXPECT_TRUE(validAuthenticatedInventory(fixture.view));
  fixture.view.packageUrl = "http://github.com/package.zip";
  EXPECT_FALSE(validAuthenticatedInventory(fixture.view));
  fixture.view.packageUrl = "https://user@github.com/package.zip";
  EXPECT_FALSE(validAuthenticatedInventory(fixture.view));
  fixture.view.packageUrl = "https:///package.zip";
  EXPECT_FALSE(validAuthenticatedInventory(fixture.view));
  fixture.view.packageUrl = "https://github.com/package.zip#fragment";
  EXPECT_FALSE(validAuthenticatedInventory(fixture.view));
  fixture.view.packageUrl = "https://github.com/package.zip";
  fixture.view.source = static_cast<InventorySource>(99);
  EXPECT_FALSE(validAuthenticatedInventory(fixture.view));
  fixture.view.source = InventorySource::CrossPointHub;
  fixture.files[1].name = "../manifest.json";
  EXPECT_FALSE(validAuthenticatedInventory(fixture.view));
}

TEST(AuthenticatedPluginInventory, RejectsDuplicateFilesAndIncompleteProvenance) {
  Fixture fixture;
  fixture.files[1].name = "plugin.js";
  EXPECT_FALSE(validAuthenticatedInventory(fixture.view));
  fixture.files[1].name = "manifest.json";
  fixture.files[1].name = "PLUGIN.JS";
  EXPECT_FALSE(validAuthenticatedInventory(fixture.view));
  fixture.files[1].name = "manifest.json";
  fixture.view.catalogSequence = 0;
  EXPECT_FALSE(validAuthenticatedInventory(fixture.view));
  fixture.view.catalogSequence = 1;
  fixture.view.catalogSha256 = nullptr;
  EXPECT_FALSE(validAuthenticatedInventory(fixture.view));
}
}  // namespace
