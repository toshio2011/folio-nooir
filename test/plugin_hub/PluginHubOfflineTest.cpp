#include <HalStorage.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "PluginHubLocalScanner.h"
#include "PluginHubManifestReader.h"
#include "PluginHubOffline.h"

namespace {

using namespace PluginHubOffline;

DescriptorView makeDescriptor(const char* id = "sample.plugin", const char* name = "Sample plugin",
                              const char* version = "1.0.0", const uint32_t capabilities = ReaderMetadataRead) {
  return {id, name, version, capabilities};
}

TEST(PluginHubOffline, CatalogIsBoundedAndOwnsItsMetadata) {
  Catalog catalog;
  char mutableId[] = "sample.plugin";
  ASSERT_EQ(catalog.add({mutableId, "Sample plugin", "1.0.0", ReaderMetadataRead}), Result::Ok);
  mutableId[0] = 'X';

  ASSERT_EQ(catalog.size(), 1u);
  ASSERT_NE(catalog.find("sample.plugin"), nullptr);
  EXPECT_STREQ(catalog.at(0)->id, "sample.plugin");
  EXPECT_EQ(catalog.at(kMaxEntries), nullptr);

  for (size_t i = 1; i < kMaxEntries; ++i) {
    char uniqueId[kIdCapacity];
    snprintf(uniqueId, sizeof(uniqueId), "entry-%u", static_cast<unsigned>(i));
    ASSERT_EQ(catalog.add({uniqueId, "Name", "1.0.0", 0}), Result::Ok);
  }
  EXPECT_EQ(catalog.add(makeDescriptor("overflow")), Result::CatalogFull);
}

TEST(PluginHubOffline, RejectsInvalidOrUnknownMetadata) {
  Catalog catalog;
  EXPECT_EQ(catalog.add(makeDescriptor("../path")), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("bad id")), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "control\nname")), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "v1?", 0)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "1.0", 0)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "1..0", 0)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "1.0.0-beta", 0)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "1.0.0+build", 0)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id", "name", "1.0", 1u << 31)), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.add(makeDescriptor("id")), Result::Ok);
  EXPECT_EQ(catalog.add(makeDescriptor("id")), Result::DuplicateId);

  Catalog versionBoundaries;
  EXPECT_EQ(versionBoundaries.add(makeDescriptor("zero", "name", "0.0.0", 0)), Result::Ok);
  EXPECT_EQ(versionBoundaries.add(makeDescriptor("large", "name", "10.200.3", 0)), Result::Ok);
  EXPECT_EQ(versionBoundaries.add(makeDescriptor("leading-zero", "name", "0001.02.0003", 0)), Result::Ok);
  EXPECT_EQ(versionBoundaries.add(makeDescriptor("overflow", "name", "4294967296.0.0", 0)), Result::InvalidDescriptor);
}

TEST(PluginHubOffline, AllExecutionAndMutationRemainDisabled) {
  Catalog catalog;
  ASSERT_EQ(catalog.add(makeDescriptor()), Result::Ok);
  RuntimePolicy policy;

  EXPECT_FALSE(RuntimePolicy::remoteInstallEnabled());
  EXPECT_FALSE(RuntimePolicy::packageMutationEnabled());
  EXPECT_FALSE(RuntimePolicy::executionEnabled());
  EXPECT_FALSE(RuntimePolicy::eventDispatchEnabled());
  EXPECT_EQ(policy.setEnabled(catalog, "sample.plugin", true), Result::DisabledByPolicy);
  EXPECT_EQ(policy.setEnabled(catalog, "missing", false), Result::NotFound);
  EXPECT_EQ(policy.install("sample.plugin"), Result::Unavailable);
  EXPECT_EQ(policy.update("sample.plugin"), Result::Unavailable);
  EXPECT_EQ(policy.remove("sample.plugin"), Result::Unavailable);
  EXPECT_EQ(policy.dispatchReaderEvent("sample.plugin", 1, 1), Result::DisabledByPolicy);
}


TEST(PluginHubOffline, CompanionPermissionsRequireExplicitDeclaredGrant) {
  PermissionGrantV1 denied{};
  PermissionGrantV1 metadata{ReaderMetadataRead};
  PermissionGrantV1 undeclared{ReaderProgressEventsV1};
  EXPECT_TRUE(validPermissionGrant(ReaderMetadataRead | ReaderProgressEventsV1, denied));
  EXPECT_FALSE(authorizeReaderMetadata(ReaderMetadataRead, denied));
  EXPECT_TRUE(authorizeReaderMetadata(ReaderMetadataRead, metadata));
  EXPECT_FALSE(validPermissionGrant(ReaderMetadataRead, undeclared));
  EXPECT_FALSE(authorizeReaderProgressEvents(ReaderMetadataRead, undeclared));
  EXPECT_FALSE(validPermissionGrant(0x80000000u, denied));
}

TEST(PluginHubOffline, CompanionProgressEventV1RejectsMalformedPayloads) {
  ReaderEventV1 event{};
  std::strcpy(event.bookId, "0123456789abcdef0123456789abcdef");
  event.currentPage = 4;
  event.totalPages = 10;
  EXPECT_TRUE(validReaderEvent(event));
  event.currentPage = 11;
  EXPECT_FALSE(validReaderEvent(event));
  event.currentPage = 4;
  event.schema = 2;
  EXPECT_FALSE(validReaderEvent(event));
  event.schema = 1;
  std::strcpy(event.bookId, "../private/book.epub");
  EXPECT_FALSE(validReaderEvent(event));
}

TEST(PluginHubOffline, ReadsUpstreamManifestMetadataWithoutTrustingPackageFiles) {
  static constexpr char manifest[] = R"json({
    "name":"sample-plugin",
    "title":"Sample Plugin",
    "version":"1.2.3",
    "files":["manifest.json","device.json","plugin.js"],
    "compatibility":{"firmware_family":["crosspoint"]}
  })json";
  ManifestReader reader("sample-plugin");
  for (size_t offset = 0; offset < sizeof(manifest) - 1;) {
    const size_t chunk = sizeof(manifest) - 1 - offset < 7 ? sizeof(manifest) - 1 - offset : 7;
    ASSERT_EQ(reader.feed(manifest + offset, chunk), ManifestReader::Status::Ready);
    offset += chunk;
  }

  Catalog catalog;
  ASSERT_EQ(reader.finish(catalog), Result::Ok);
  ASSERT_EQ(catalog.size(), 1u);
  EXPECT_STREQ(catalog.at(0)->id, "sample-plugin");
  EXPECT_STREQ(catalog.at(0)->name, "Sample Plugin");
  EXPECT_STREQ(catalog.at(0)->version, "1.2.3");
  EXPECT_EQ(catalog.at(0)->declaredCapabilities, 0u);
  EXPECT_FALSE(RuntimePolicy::remoteInstallEnabled());
  EXPECT_FALSE(RuntimePolicy::packageMutationEnabled());
  EXPECT_FALSE(RuntimePolicy::executionEnabled());
}

TEST(PluginHubOffline, ManifestRequiresMatchingSafeIdAndUnambiguousFields) {
  const char* invalidManifests[] = {
      R"({"name":"other-plugin","version":"1.0.0"})",
      R"({"name":"../sample-plugin","version":"1.0.0"})",
      R"({"name":"sample-plugin","name":"sample-plugin","version":"1.0.0"})",
      R"({"name":"sample-plugin","version":1})",
      R"({"name":"sample-plugin","version":"1.0.0"}) trailing",
      R"({"name":"sample-plugin","version":"1.0.0")",
  };
  for (const char* manifest : invalidManifests) {
    ManifestReader reader("sample-plugin");
    const auto feedStatus = reader.feed(manifest, strlen(manifest));
    EXPECT_NE(feedStatus, ManifestReader::Status::ManifestTooLarge);
    Catalog catalog;
    EXPECT_EQ(reader.finish(catalog), Result::InvalidDescriptor);
    EXPECT_EQ(catalog.size(), 0u);
  }
}

TEST(PluginHubOffline, ManifestSizeAndCatalogVersionLimitsAreEnforced) {
  ManifestReader badId("../sample-plugin");
  EXPECT_EQ(badId.feed("{}", 2), ManifestReader::Status::InvalidManifest);
  ManifestReader longId("abcdefghijklmnopqrstuvwx-more");
  EXPECT_EQ(longId.feed("{}", 2), ManifestReader::Status::InvalidManifest);

  ManifestReader tooLarge("sample-plugin");
  char oversized[ManifestReader::kMaxManifestBytes + 1] = {};
  EXPECT_EQ(tooLarge.feed(oversized, sizeof(oversized)), ManifestReader::Status::ManifestTooLarge);
  EXPECT_EQ(tooLarge.feed("{}", 2), ManifestReader::Status::InvalidManifest);

  ManifestReader invalidVersion("sample-plugin");
  static constexpr char manifest[] = R"({"name":"sample-plugin","version":"1.0"})";
  ASSERT_EQ(invalidVersion.feed(manifest, sizeof(manifest) - 1), ManifestReader::Status::Ready);
  Catalog catalog;
  EXPECT_EQ(invalidVersion.finish(catalog), Result::InvalidDescriptor);
  EXPECT_EQ(catalog.size(), 0u);
}

TEST(PluginHubOffline, ReaderResetsForNextPackageWithoutAllocatingAnotherParser) {
  static constexpr char firstManifest[] = R"({"name":"first-plugin","version":"1.0.0"})";
  static constexpr char secondManifest[] = R"({"name":"second-plugin","title":"Second","version":"2.0.0"})";
  ManifestReader reader("first-plugin");
  Catalog catalog;

  ASSERT_EQ(reader.feed(firstManifest, sizeof(firstManifest) - 1), ManifestReader::Status::Ready);
  ASSERT_EQ(reader.finish(catalog), Result::Ok);
  ASSERT_TRUE(reader.reset("second-plugin"));
  ASSERT_EQ(reader.feed(secondManifest, sizeof(secondManifest) - 1), ManifestReader::Status::Ready);
  ASSERT_EQ(reader.finish(catalog), Result::Ok);
  EXPECT_EQ(catalog.size(), 2u);
  EXPECT_STREQ(catalog.at(0)->name, "first-plugin");
  EXPECT_STREQ(catalog.at(1)->name, "Second");
  EXPECT_FALSE(reader.reset("../invalid"));
  EXPECT_EQ(reader.feed("{}", 2), ManifestReader::Status::InvalidManifest);
}

TEST(PluginHubOffline, DeviceManifestAllowsEventsWithoutVersionOrBrowseUrl) {
  static constexpr char manifest[] = R"json({"title":"Reader Helper","events":{"subscribe":["reader.progress"]}})json";
  ManifestReader reader("reader-helper");
  ASSERT_EQ(reader.feed(manifest, sizeof(manifest) - 1), ManifestReader::Status::Ready);
  Catalog catalog;
  ASSERT_EQ(reader.finish(catalog, ManifestReader::SourceKind::DeviceManifest,
                          static_cast<uint8_t>(DeviceManifest | BrowserPlugin)),
            Result::Ok);
  ASSERT_EQ(catalog.size(), 1u);
  EXPECT_STREQ(catalog.at(0)->name, "Reader Helper");
  EXPECT_STREQ(catalog.at(0)->version, "0.0.0");
  EXPECT_EQ(catalog.at(0)->surfaces, static_cast<uint8_t>(DeviceManifest | BrowserPlugin));
}

TEST(PluginHubOffline, LocalScannerReadsBoundedManifestsInRootPrecedenceOrder) {
  HalStorage storage;
  storage.addDirectory("/.crosspoint");
  storage.addDirectory("/.crosspoint/plugins");
  storage.addDirectory("/.crosspoint/plugins/sample-plugin");
  storage.addFile("/.crosspoint/plugins/sample-plugin/device.json");
  const std::string chunkedManifest =
      R"({"name":"sample-plugin","title":"Primary copy","version":"1.2.3","description":")" + std::string(190, 'x') +
      R"("})";
  storage.addFile("/.crosspoint/plugins/sample-plugin/manifest.json", chunkedManifest);
  storage.addDirectory("/plugins");
  storage.addDirectory("/plugins/sample-plugin");
  storage.addFile("/plugins/sample-plugin/plugin.js");
  storage.addFile("/plugins/sample-plugin/manifest.json",
                  R"({"name":"sample-plugin","title":"Fallback copy","version":"2.0.0"})");
  storage.addDirectory("/.plugins");
  storage.addDirectory("/.plugins/unsafe_name");
  storage.addFile("/.plugins/unsafe_name/plugin.js");
  storage.addFile("/.plugins/unsafe_name/manifest.json", R"({"name":"unsafe_name","version":"1.0.0"})");
  storage.addDirectory("/.plugins/incomplete-plugin");
  storage.addFile("/.plugins/incomplete-plugin/device.json");
  storage.addFile("/.plugins/incomplete-plugin/manifest.json", "{}");
  storage.addDirectory("/.plugins/quarantined-plugin");
  storage.addFile("/.plugins/quarantined-plugin/plugin.js");
  storage.addFile("/.plugins/quarantined-plugin/manifest.json", R"({"name":"quarantined-plugin","version":"1.0.0"})");
  storage.addFile("/.plugins/quarantined-plugin/.installing");
  storage.addDirectory("/.plugins/manifest-only-plugin");
  storage.addFile("/.plugins/manifest-only-plugin/manifest.json",
                  R"({"name":"manifest-only-plugin","version":"1.0.0"})");

  ManifestReader reader("initial-plugin");
  Catalog catalog;
  const LocalScanReport report = scanLocalManifests(storage, reader, catalog);

  EXPECT_FALSE(report.storageUnavailable);
  EXPECT_FALSE(report.truncated);
  EXPECT_EQ(report.entriesAdded, 2);
  EXPECT_EQ(report.invalidManifests, 1);
  ASSERT_EQ(catalog.size(), 2u);
  EXPECT_STREQ(catalog.at(0)->id, "sample-plugin");
  EXPECT_STREQ(catalog.at(0)->name, "Primary copy");
  EXPECT_STREQ(catalog.at(0)->version, "1.2.3");
  EXPECT_STREQ(catalog.at(1)->id, "manifest-only-plugin");
  EXPECT_STREQ(catalog.at(1)->name, "manifest-only-plugin");
}

TEST(PluginHubOffline, LocalScannerAcceptsCrossPointOptionalFileCombinations) {
  HalStorage storage;
  storage.addDirectory("/.crosspoint");
  storage.addDirectory("/.crosspoint/plugins");
  storage.addDirectory("/.crosspoint/plugins/device-only");
  storage.addFile("/.crosspoint/plugins/device-only/device.json",
                  R"({"title":"Device Only","events":{"subscribe":["reader.progress"]}})");
  storage.addDirectory("/.crosspoint/plugins/web-only");
  storage.addFile("/.crosspoint/plugins/web-only/plugin.js", "CrossPoint.registerPlugin(() => {});");
  storage.addDirectory("/.crosspoint/plugins/combined");
  storage.addFile("/.crosspoint/plugins/combined/device.json", R"({"title":"Combined"})");
  storage.addFile("/.crosspoint/plugins/combined/plugin.js", "CrossPoint.registerPlugin(() => {});");
  storage.addDirectory("/.crosspoint/plugins/metadata-only");
  storage.addFile("/.crosspoint/plugins/metadata-only/manifest.json",
                  R"({"name":"metadata-only","title":"Metadata Only","version":"1.2.3"})");

  Catalog catalog;
  ManifestReader reader("settings-catalog");
  const LocalScanReport report = scanLocalManifests(storage, reader, catalog);
  EXPECT_EQ(report.entriesAdded, 4u);
  ASSERT_EQ(catalog.size(), 4u);
  EXPECT_EQ(catalog.find("device-only")->surfaces, static_cast<uint8_t>(DeviceManifest));
  EXPECT_EQ(catalog.find("web-only")->surfaces, static_cast<uint8_t>(BrowserPlugin));
  EXPECT_EQ(catalog.find("combined")->surfaces, static_cast<uint8_t>(DeviceManifest | BrowserPlugin));
  EXPECT_EQ(catalog.find("metadata-only")->surfaces, static_cast<uint8_t>(DisplayManifest));
  EXPECT_STREQ(catalog.find("web-only")->name, "web-only");
}

TEST(PluginHubOffline, LocalScannerHasFixedDirectoryAndFolderBudgets) {
  HalStorage storage;
  storage.addDirectory("/.crosspoint");
  storage.addDirectory("/.crosspoint/plugins");
  for (size_t index = 0; index < kMaxLocalPluginFolders + 1; ++index) {
    char id[kIdCapacity];
    snprintf(id, sizeof(id), "plugin-%03u", static_cast<unsigned>(index));
    const std::string folder = std::string("/.crosspoint/plugins/") + id;
    storage.addDirectory(folder);
  }
  ManifestReader reader("initial-plugin");
  Catalog catalog;
  const LocalScanReport report = scanLocalManifests(storage, reader, catalog);
  EXPECT_TRUE(report.truncated);
  EXPECT_EQ(report.pluginFoldersVisited, kMaxLocalPluginFolders);
  EXPECT_EQ(report.entriesAdded, 0);
  EXPECT_EQ(catalog.size(), 0u);
}

TEST(PluginHubOffline, LocalScannerReportsUnavailableStorageWithoutClearingPolicy) {
  HalStorage storage;
  storage.setReady(false);
  ManifestReader reader("initial-plugin");
  Catalog catalog;
  ASSERT_EQ(catalog.add(makeDescriptor()), Result::Ok);
  const LocalScanReport report = scanLocalManifests(storage, reader, catalog);
  EXPECT_TRUE(report.storageUnavailable);
  EXPECT_EQ(catalog.size(), 0u);
  EXPECT_FALSE(RuntimePolicy::remoteInstallEnabled());
  EXPECT_FALSE(RuntimePolicy::executionEnabled());
}

}  // namespace
