#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "util/EpubPublisherFontRenderCache.h"

using namespace epub_publisher_font_catalog;

namespace {
bool addFace(Catalog& catalog, FamilyId family, uint16_t weight, uint8_t style) {
  const char* path = weight == 700 ? "OPS/Fonts/bold.ttf" : "OPS/Fonts/regular.ttf";
  return catalog.addResourceFace(family, "Publisher", weight, weight, style, path, FontFormat::TrueType);
}
Catalog renderCatalog() {
  Catalog catalog{};
  const auto family = stableFamilyId("Publisher");
  EXPECT_TRUE(addFace(catalog, family, 400, kNormalStyle));
  EXPECT_TRUE(addFace(catalog, family, 700, kNormalStyle));
  EXPECT_TRUE(addFace(catalog, family, 400, kItalicStyle));
  return catalog;
}
ReaderFontCacheIdentity identity(FamilyId family) {
  ReaderRenderSpec spec;
  spec.fontId = 4;
  spec.lineCompression = 0.96f;
  spec.extraParagraphSpacing = true;
  spec.paragraphAlignment = 2;
  spec.viewportWidth = 540;
  spec.viewportHeight = 960;
  spec.hyphenationEnabled = true;
  spec.embeddedStyle = true;
  spec.imageRendering = 1;
  spec.focusReadingEnabled = false;
  spec.forceParagraphIndents = true;
  spec.wordSpacing = 5;
  spec.characterSpacing = -1;
  RenderCacheSourceIdentity source;
  source.profileFlags = kPublisherNativeFontProfile;
  source.fontPointSize = 16;
  source.persistedFamilyId = family;
  source.publicationContentIdentity = 0xAA55u;
  source.publicationGeneration = 9;
  source.catalogGeneration = 11;
  return ReaderFontCacheIdentity::from(spec, source);
}
void onFamilySelected(void*, const std::shared_ptr<Epub>&, const Catalog&, FamilyId) {}
struct CoverageProbe {
  FaceId coveredFace = 0;
  std::string seenCluster;
  GlyphScript seenScript = GlyphScript::Other;
  size_t calls = 0;
};
bool covers(void* context, FaceId face, const char* text, size_t size, GlyphScript script) {
  auto& probe = *static_cast<CoverageProbe*>(context);
  ++probe.calls;
  probe.seenCluster.assign(text, size);
  probe.seenScript = script;
  return face == probe.coveredFace;
}
}  // namespace

TEST(EpubPublisherFontRenderCache, EnforcesPerBlockAndPageBudgetsWithoutPartialBlockAdmission) {
  const auto family = stableFamilyId("Publisher");
  PageCssRunTable page;
  std::array<CssRunSpan, kPublisherCssRunsPerBlock + 1> tooMany{};
  for (size_t i = 0; i < tooMany.size(); ++i) tooMany[i] = {family, static_cast<uint16_t>(i), 1, 400, 0, 0};
  EXPECT_FALSE(page.appendBlock(0, tooMany.data(), tooMany.size()));
  EXPECT_EQ(page.spanCount(), 0u);
  EXPECT_EQ(page.blockCount(), 0u);

  std::array<CssRunSpan, kPublisherCssRunsPerBlock> block{};
  for (size_t i = 0; i < block.size(); ++i) block[i] = {family, static_cast<uint16_t>(i), 1, 400, 0, 0};
  for (uint16_t id = 0; id < kPublisherCssRunsPerPage / kPublisherCssRunsPerBlock; ++id) {
    EXPECT_TRUE(page.appendBlock(id, block.data(), block.size()));
  }
  EXPECT_EQ(page.spanCount(), kPublisherCssRunsPerPage);
  EXPECT_FALSE(page.appendBlock(99, block.data(), 1));
  EXPECT_EQ(page.spanCount(), kPublisherCssRunsPerPage);
}

TEST(EpubPublisherFontRenderCache, CreatesBoundedStorageOnlyOnFirstEnabledRun) {
  const auto family = stableFamilyId("Publisher");
  CssRunSpan span{family, 0, 1, 400, 0, 0};
  LazyPageCssRunCache disabled(false);
  EXPECT_FALSE(disabled.allocated());
  EXPECT_FALSE(disabled.appendBlock(0, &span, 1));
  EXPECT_FALSE(disabled.allocated());

  LazyPageCssRunCache enabled(true);
  EXPECT_FALSE(enabled.allocated());
  EXPECT_FALSE(enabled.appendBlock(0, nullptr, 1));
  EXPECT_FALSE(enabled.allocated());
  EXPECT_TRUE(enabled.appendBlock(0, &span, 1));
  EXPECT_TRUE(enabled.allocated());
  ASSERT_NE(enabled.get(), nullptr);
  EXPECT_EQ(enabled.get()->spanCount(), 1u);
}

TEST(EpubPublisherFontRenderCache, RetainsPerRunCssPointSize) {
  const auto family = stableFamilyId("Publisher");
  PageCssRunTable page;
  const CssRunSpan span{family, 0, 2, 400, 0, 18};
  ASSERT_TRUE(page.appendBlock(7, &span, 1));
  size_t count = 0;
  const auto* runs = page.blockSpans(7, count);
  ASSERT_NE(runs, nullptr);
  ASSERT_EQ(count, 1u);
  EXPECT_EQ(runs[0].cssPointSize, 18);
}

TEST(EpubPublisherFontRenderCache, RejectsMalformedRunsAndKeepsBlockRangesBounded) {
  const auto family = stableFamilyId("Publisher");
  PageCssRunTable page;
  CssRunSpan malformed{family, 0, 1, 1001, 0, 0};
  EXPECT_FALSE(page.appendBlock(1, &malformed, 1));
  malformed.cssWeight = 400;
  malformed.cssStyle = 3;
  EXPECT_FALSE(page.appendBlock(1, &malformed, 1));
  malformed.cssStyle = 0;
  malformed.wordCount = 0;
  EXPECT_FALSE(page.appendBlock(1, &malformed, 1));
  EXPECT_EQ(page.spanCount(), 0u);
}

TEST(EpubPublisherFontRenderCache, ResolvesWeightAndStyleOnceForStableMeasurementAndDrawing) {
  auto catalog = renderCatalog();
  const auto family = stableFamilyId("Publisher");
  DeviceAdapterCallbacks adapter;
  adapter.capabilities.publisherFonts = true;
  adapter.onFamilySelected = onFamilySelected;
  PageCssRunTable page;
  const std::array<CssRunSpan, 2> spans{{
      {family, 0, 2, 700, 0, 0},
      {family, 2, 1, 400, 1, 0},
  }};
  ASSERT_TRUE(page.appendBlock(3, spans.data(), spans.size()));
  const auto cacheKey = identity(family);
  ASSERT_TRUE(page.resolve(catalog, adapter, cacheKey));
  const auto bold = page.resolvedFace(0, cacheKey);
  const auto italic = page.resolvedFace(1, cacheKey);
  EXPECT_NE(bold, 0u);
  EXPECT_NE(italic, 0u);
  EXPECT_NE(bold, italic);
  // Measurement and painting consume the same immutable per-span face plan.
  EXPECT_EQ(page.resolvedFace(0, cacheKey), bold);
  EXPECT_EQ(page.resolvedFace(1, cacheKey), italic);
}

TEST(EpubPublisherFontRenderCache, MissingFaceResolvesToBitmapAndIsStableForMeasurementAndDrawing) {
  auto catalog = renderCatalog();
  const auto missingFamily = stableFamilyId("Missing Publisher");
  DeviceAdapterCallbacks adapter;
  adapter.capabilities.publisherFonts = true;
  adapter.onFamilySelected = onFamilySelected;
  PageCssRunTable page;
  const CssRunSpan span{missingFamily, 0, 1, 500, 0, 0};
  ASSERT_TRUE(page.appendBlock(4, &span, 1));
  const auto cacheKey = identity(stableFamilyId("Publisher"));

  // A missing native face is a normal, resolved bitmap fallback, not a layout
  // failure. Measurement and painting observe the same zero-face decision.
  ASSERT_TRUE(page.resolve(catalog, adapter, cacheKey));
  const auto measuredFace = page.resolvedFace(0, cacheKey);
  const auto drawnFace = page.resolvedFace(0, cacheKey);
  EXPECT_EQ(measuredFace, 0u);
  EXPECT_EQ(drawnFace, measuredFace);
  EXPECT_TRUE(page.resolve(catalog, adapter, cacheKey));  // warm resolution
  EXPECT_EQ(page.resolvedFace(0, cacheKey), measuredFace);
}

TEST(EpubPublisherFontRenderCache, CacheIdentityInvalidatesFacePlanButNeverContainsFaceId) {
  const auto family = stableFamilyId("Publisher");
  auto key = identity(family);
  auto changed = key;
  changed.catalogGeneration++;
  EXPECT_NE(key, changed);
  changed = key;
  changed.publicationContentIdentity++;
  EXPECT_NE(key, changed);
  changed = key;
  changed.persistedFamilyId++;
  EXPECT_NE(key, changed);
  changed = key;
  changed.viewportWidth++;
  EXPECT_NE(key, changed);
  changed = key;
  changed.characterSpacing++;
  EXPECT_NE(key, changed);
  changed = key;
  changed.schemaVersion++;
  EXPECT_NE(key, changed);
}

TEST(EpubPublisherFontRenderCache, EnforcesS3FaceAndStagingMemoryBudgets) {
  EXPECT_TRUE(nativeFaceRequestFits({1, 16 * 1024, 64 * 1024, 1}));
  EXPECT_FALSE(nativeFaceRequestFits({1, 16 * 1024 + 1, 1, 1}));
  EXPECT_FALSE(nativeFaceRequestFits({1, 1, 64 * 1024 + 1, 1}));
  EXPECT_FALSE(nativeFaceRequestFits({1, 1, 1, 2}));
  EXPECT_FALSE(nativeFaceRequestFits({0, 1, 1, 1}));
  EXPECT_LE(sizeof(PageCssRunTable), reader_memory::kAllocationReserve);
}

namespace {
struct FakeFaceBackend {
  bool loadResult = true;
  std::vector<FaceId> loaded;
  std::vector<FaceId> released;
};
bool loadFace(void* context, const NativeFaceRequest& request) {
  auto& backend = *static_cast<FakeFaceBackend*>(context);
  backend.loaded.push_back(request.faceId);
  return backend.loadResult;
}

void releaseFace(void* context, FaceId faceId) { static_cast<FakeFaceBackend*>(context)->released.push_back(faceId); }
}  // namespace

TEST(EpubPublisherFontRenderCache, ResidencyIsOneFaceAndFailedOrEndedSessionsReleaseResources) {
  FakeFaceBackend backend;
  {
    NativeFaceSession session(&backend, loadFace, releaseFace);
    EXPECT_TRUE(session.activate({1, 16 * 1024, 64 * 1024, 1}));
    EXPECT_EQ(session.residentFace(), 1u);
    EXPECT_TRUE(session.activate({2, 1024, 0, 1}));
    EXPECT_EQ(backend.loaded.size(), 2u);
    EXPECT_EQ(backend.released, std::vector<FaceId>{1});
    session.reset();
  }
  EXPECT_EQ(backend.released, (std::vector<FaceId>{1, 2}));

  backend.loadResult = false;
  NativeFaceSession failed(&backend, loadFace, releaseFace);
  EXPECT_FALSE(failed.activate({3, 1024, 0, 1}));
  EXPECT_EQ(backend.released.back(), 3u);
}

TEST(EpubPublisherFontRenderCache, FallbackIsOptInOneHopAndPreservesArabicCjkClusters) {
  CoverageProbe probe;
  constexpr FaceId primary = 10;
  constexpr FaceId fallback = 20;
  const std::string arabic = "\xD9\x84\xD8\xA7";
  probe.coveredFace = fallback;
  const auto disabled =
      resolveGlyphCluster(primary, fallback, false, arabic.data(), arabic.size(), GlyphScript::Arabic, covers, &probe);
  EXPECT_EQ(disabled.source, GlyphSource::Bitmap);
  EXPECT_EQ(probe.calls, 1u);

  probe.calls = 0;
  const auto enabled =
      resolveGlyphCluster(primary, fallback, true, arabic.data(), arabic.size(), GlyphScript::Arabic, covers, &probe);
  EXPECT_EQ(enabled.source, GlyphSource::Fallback);
  EXPECT_EQ(enabled.faceId, fallback);
  EXPECT_EQ(probe.seenCluster, arabic);
  EXPECT_EQ(probe.seenScript, GlyphScript::Arabic);
  EXPECT_EQ(probe.calls, 2u);  // primary + one fallback, never recursive

  probe.calls = 0;
  const std::string cjk = "\xE6\xBC\xA2\xE5\xAD\x97";
  const auto cjkResult =
      resolveGlyphCluster(primary, primary, true, cjk.data(), cjk.size(), GlyphScript::Cjk, covers, &probe);
  EXPECT_EQ(cjkResult.source, GlyphSource::Bitmap);
  EXPECT_EQ(probe.calls, 1u);  // self fallback is rejected
}
