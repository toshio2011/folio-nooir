#include "util/EpubPublisherFontRenderCache.h"

#include <gtest/gtest.h>

#include <string_view>

using namespace epub_publisher_font_catalog;

namespace {

void selected(void*, const std::shared_ptr<Epub>&, const Catalog&, FamilyId) {}

struct ControlledAdapter final : PageCssRunTable::TextAdapter {
  mutable FaceId measuredFace = 0;
  mutable FaceId drawnFace = 0;
  mutable uint8_t measuredSize = 0;
  mutable uint8_t drawnSize = 0;

  bool supportsWholeText(FaceId, uint8_t, std::string_view text) const override {
    // The controlled adapter intentionally rejects Arabic so the caller must
    // keep an entire Quran/Arabic run on the established bitmap shaping path.
    for (const unsigned char byte : text) {
      if (byte >= 0xD8 && byte <= 0xDB) return false;
    }
    return true;
  }
  bool measure(FaceId face, uint8_t size, std::string_view text, uint8_t, int& width) const override {
    measuredFace = face;
    measuredSize = size;
    width = static_cast<int>(text.size()) * size;
    return true;
  }
  bool draw(FaceId face, uint8_t size, std::string_view, uint8_t, int, int, bool) const override {
    drawnFace = face;
    drawnSize = size;
    return true;
  }
};

DeviceAdapterCallbacks callbacks() {
  DeviceAdapterCallbacks result;
  result.capabilities.publisherFonts = true;
  result.onFamilySelected = selected;
  return result;
}

}  // namespace

TEST(EpubPublisherFontRenderPlan, MeasurementAndDrawingUseTheSameFinalizedFaceAndSize) {
  Catalog catalog{};
  const FamilyId family = stableFamilyId("Book Serif");
  ASSERT_TRUE(catalog.addResourceFace(family, "Book Serif", 400, 400, kNormalStyle, "Fonts/Regular.ttf",
                                      FontFormat::TrueType));

  ReaderRenderSpec spec;
  spec.fontId = 3;
  spec.viewportWidth = 480;
  spec.viewportHeight = 800;
  spec.publisherFamilyId = family;
  spec.publisherCssRunsEnabled = true;
  RenderCacheSourceIdentity source;
  source.fontPointSize = 16;
  source.publicationContentIdentity = 101;
  source.publicationGeneration = 4;
  source.catalogGeneration = 9;
  const auto identity = ReaderFontCacheIdentity::from(spec, source);

  const CssRunSpan span{family, 0, 2, 400, 0, 18};
  PageCssRunTable plan;
  ASSERT_TRUE(plan.appendBlock(7, &span, 1));
  ASSERT_TRUE(plan.resolve(catalog, callbacks(), identity));
  const FaceId face = plan.resolvedFace(0, identity);
  ASSERT_NE(face, 0u);
  ASSERT_TRUE(plan.applyActivationResult(0, identity, face, true));

  ControlledAdapter adapter;
  int width = 0;
  ASSERT_TRUE(plan.measureRun(0, identity, adapter, "publisher", 0, width));
  ASSERT_TRUE(plan.drawRun(0, identity, adapter, "publisher", 0, 20, 40, true));
  EXPECT_GT(width, 0);
  EXPECT_EQ(adapter.measuredFace, adapter.drawnFace);
  EXPECT_EQ(adapter.measuredFace, face);
  EXPECT_EQ(adapter.measuredSize, 18);
  EXPECT_EQ(adapter.drawnSize, 18);
}

TEST(EpubPublisherFontRenderPlan, RejectsWholeArabicRunForBitmapFallback) {
  Catalog catalog{};
  const FamilyId family = stableFamilyId("Book Serif");
  ASSERT_TRUE(catalog.addResourceFace(family, "Book Serif", 400, 400, kNormalStyle, "Fonts/Regular.ttf",
                                      FontFormat::TrueType));
  ReaderRenderSpec spec;
  spec.publisherFamilyId = family;
  spec.publisherCssRunsEnabled = true;
  RenderCacheSourceIdentity source;
  source.fontPointSize = 16;
  const auto identity = ReaderFontCacheIdentity::from(spec, source);
  const CssRunSpan span{family, 0, 1, 400, 0, 18};
  PageCssRunTable plan;
  ASSERT_TRUE(plan.appendBlock(1, &span, 1));
  ASSERT_TRUE(plan.resolve(catalog, callbacks(), identity));

  ControlledAdapter adapter;
  int width = 0;
  EXPECT_FALSE(plan.measureRun(0, identity, adapter, "\xd8\xa7\xd9\x84\xd9\x82\xd8\xb1\xd8\xa2\xd9\x86", 0,
                               width));
  EXPECT_FALSE(plan.drawRun(0, identity, adapter, "\xd8\xa7\xd9\x84\xd9\x82\xd8\xb1\xd8\xa2\xd9\x86", 0,
                            0, 0, true));
  EXPECT_EQ(adapter.measuredFace, 0u);
  EXPECT_EQ(adapter.drawnFace, 0u);
}

TEST(EpubPublisherFontRenderPlan, StableIdentityInvalidatesOnFamilyGenerationOrProfileChange) {
  ReaderRenderSpec spec;
  spec.fontId = 1;
  spec.viewportWidth = 480;
  spec.viewportHeight = 800;
  RenderCacheSourceIdentity source;
  source.fontPointSize = 16;
  source.persistedFamilyId = stableFamilyId("Book Serif");
  source.publicationContentIdentity = 21;
  source.publicationGeneration = 2;
  source.catalogGeneration = 3;
  const auto original = ReaderFontCacheIdentity::from(spec, source);

  spec.publisherFamilyId = stableFamilyId("Other Serif");
  EXPECT_NE(original, ReaderFontCacheIdentity::from(spec, source));
  spec.publisherFamilyId = 0;
  spec.publisherCssRunsEnabled = true;
  EXPECT_NE(original, ReaderFontCacheIdentity::from(spec, source));
  spec.publisherCssRunsEnabled = false;
  ++source.catalogGeneration;
  EXPECT_NE(original, ReaderFontCacheIdentity::from(spec, source));
}

