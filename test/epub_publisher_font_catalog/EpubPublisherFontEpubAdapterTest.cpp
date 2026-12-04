#include "Epub.h"
#include "util/EpubPublisherFontEpubAdapter.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

using namespace epub_publisher_font_catalog;

namespace {
struct StagedFont {
  std::vector<uint8_t> bytes;
  bool committed = false;
  bool aborted = false;
};

bool begin(void*, const Face&, const ResourceInfo&) { return true; }

bool write(void* context, const uint8_t* bytes, size_t size) {
  auto& staged = *static_cast<StagedFont*>(context);
  staged.bytes.insert(staged.bytes.end(), bytes, bytes + size);
  return true;
}

bool commit(void* context) {
  static_cast<StagedFont*>(context)->committed = true;
  return true;
}

void abortStaging(void* context) {
  auto& staged = *static_cast<StagedFont*>(context);
  staged.bytes.clear();
  staged.aborted = true;
}

StagedResourceSink sinkFor(StagedFont& staged) { return {&staged, begin, write, commit, abortStaging}; }

Epub makePublication() {
  Epub epub;
  epub.cssFiles = {"OPS/Styles/book.css"};
  const std::string css =
      "@font-face{font-family:'Publisher';src:url(../Fonts/book.ttf);font-weight:400;font-style:normal}";
  epub.items["OPS/Styles/book.css"] = std::vector<uint8_t>(css.begin(), css.end());
  epub.items["OPS/Fonts/book.ttf"] = {0x00, 0x01, 0x00, 0x00, 0, 1, 0, 0, 0, 0, 0, 0, 0xAA, 0xBB, 0xCC};
  return epub;
}
}  // namespace

TEST(EpubPublisherFontEpubAdapter, DiscoversCachedStylesheetListAndStreamsPublicationResource) {
  Epub epub = makePublication();
  EpubPublicationFontAdapter adapter(epub);
  Catalog catalog{};

  const DiscoveryReport report = adapter.discover(catalog);
  ASSERT_EQ(report.stylesheetsScanned, 1u);
  ASSERT_EQ(report.acceptedFaces, 1u);
  EXPECT_EQ(epub.stylesheetDiscoveryCalls, 1u);

  const Face* face = catalog.selectFace(stableFamilyId("Publisher"), 400, kNormalStyle);
  ASSERT_NE(face, nullptr);
  StagedFont staged;
  auto provider = adapter.provider(catalog);
  const auto status = provider.stream(face->id, adapter.generation(), kMaxFontResourceBytes, sinkFor(staged));

  EXPECT_EQ(status, ResourceStatus::Ok);
  EXPECT_TRUE(staged.committed);
  EXPECT_FALSE(staged.aborted);
  EXPECT_EQ(staged.bytes, epub.items["OPS/Fonts/book.ttf"]);
}

TEST(EpubPublisherFontEpubAdapter, InvalidateRejectsCachedProviderGeneration) {
  Epub epub = makePublication();
  EpubPublicationFontAdapter adapter(epub);
  Catalog catalog{};
  ASSERT_EQ(adapter.discover(catalog).acceptedFaces, 1u);
  const Face* face = catalog.selectFace(stableFamilyId("Publisher"), 400, kNormalStyle);
  ASSERT_NE(face, nullptr);

  auto provider = adapter.provider(catalog);
  const uint64_t cachedGeneration = adapter.generation();
  adapter.invalidate();
  EXPECT_NE(adapter.generation(), cachedGeneration);

  StagedFont staged;
  EXPECT_EQ(provider.stream(face->id, cachedGeneration, kMaxFontResourceBytes, sinkFor(staged)),
            ResourceStatus::StaleGeneration);
  EXPECT_FALSE(staged.committed);
  EXPECT_FALSE(staged.aborted);
  EXPECT_TRUE(staged.bytes.empty());
}

TEST(EpubPublisherFontEpubAdapter, UnavailableCachedStylesheetListKeepsCatalogUnchanged) {
  Epub epub = makePublication();
  epub.stylesheetListAvailable = false;
  EpubPublicationFontAdapter adapter(epub);
  Catalog catalog{};
  ASSERT_TRUE(catalog.addFace(stableFamilyId("Existing"), "Existing", 400, kNormalStyle));

  const DiscoveryReport report = adapter.discover(catalog);

  EXPECT_TRUE(report.stylesheetListUnavailable);
  EXPECT_NE(catalog.find(stableFamilyId("Existing")), nullptr);
  EXPECT_EQ(catalog.find(stableFamilyId("Publisher")), nullptr);
}
