#include <array>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "EpdFont/FreeInkRasterEpdAdapter.h"
#include "util/S3NativeGlyphCache.h"
#include <Font.h>

namespace {
class FakeRasterFont final : public freeink::font::RasterFont {
 public:
  bool hasGlyph(uint32_t codepoint) const override {
    return codepoint == 'A' || codepoint == 'V' || codepoint == 'f' || codepoint == 'i' ||
           codepoint == 0xFB01 || codepoint == ' ';
  }
  int16_t advance(uint32_t, uint16_t, uint8_t) override { return 6; }
  int16_t lineHeight(uint16_t) override { return 20; }
  int16_t ascent(uint16_t) override { return 15; }
  int16_t kerning(uint32_t left, uint32_t right, uint16_t, uint8_t style) override {
    lastStyle = style;
    return left == 'A' && right == 'V' ? -1 : 0;
  }
  uint32_t ligature(uint32_t left, uint32_t right, uint8_t) override {
    return left == 'f' && right == 'i' ? 0xFB01 : 0;
  }
  const freeink::font::GlyphBitmap* rasterize(uint32_t codepoint, uint16_t) override {
    ++rasterizeCalls;
    lastRasterized = codepoint;
    if (codepoint == ' ') {
      glyph = {nullptr, 0, 0, 0, 0, 3};
      return &glyph;
    }
    glyph = {coverage.data(), 2, 2, -1, -15, 6};
    return &glyph;
  }
  mutable uint8_t lastStyle = 0;
  uint32_t lastRasterized = 0;
  uint32_t rasterizeCalls = 0;
  uint32_t metricsCalls = 0;
  uint32_t lastMeasured = 0;
 private:
  std::array<uint8_t, 4> coverage{{0, 85, 170, 255}};
  freeink::font::GlyphBitmap glyph{};
};

bool fakeGlyphMetrics(void*, freeink::font::RasterFont& font, const uint32_t codepoint, const uint16_t,
                      const uint8_t, EpdGlyph& metrics) {
  auto& fake = static_cast<FakeRasterFont&>(font);
  if (!fake.hasGlyph(codepoint)) return false;
  ++fake.metricsCalls;
  fake.lastMeasured = codepoint;
  metrics = {2, 2, 96, -1, 15, 0, 0};
  return true;
}

class SelectiveRasterFont final : public freeink::font::RasterFont {
 public:
  explicit SelectiveRasterFont(uint32_t codepoint) : codepoint_(codepoint) {}
  bool hasGlyph(uint32_t codepoint) const override { return codepoint == codepoint_; }
  int16_t advance(uint32_t, uint16_t, uint8_t) override { return 5; }
  int16_t lineHeight(uint16_t) override { return 18; }
  int16_t ascent(uint16_t) override { return 13; }
  const freeink::font::GlyphBitmap* rasterize(uint32_t codepoint, uint16_t) override {
    lastRasterized = codepoint;
    glyph_ = {coverage_.data(), 2, 2, 0, -13, 5};
    return hasGlyph(codepoint) ? &glyph_ : nullptr;
  }
  uint32_t lastRasterized = 0;
 private:
  uint32_t codepoint_;
  std::array<uint8_t, 4> coverage_{{0, 85, 170, 255}};
  freeink::font::GlyphBitmap glyph_{};
};

}  // namespace

TEST(FreeInkRasterEpdAdapter, ExposesMetricsAndCoverageThroughEpdFont) {
  FakeRasterFont raster;
  std::array<uint8_t, 2> scratch{};
  FreeInkRasterEpdAdapter adapter(raster, 20, freeink::font::StyleBold, scratch.data(), scratch.size());
  ASSERT_TRUE(adapter.valid());
  EXPECT_EQ(20, adapter.data().advanceY);
  EXPECT_EQ(15, adapter.data().ascender);
  EXPECT_EQ(5, adapter.data().descender);
  EXPECT_TRUE(adapter.data().is2Bit);

  EpdFont& epd = adapter.epdFont();
  EXPECT_TRUE(epd.hasCodepoint('A'));
  const EpdGlyph* glyph = epd.getGlyph('A');
  ASSERT_NE(nullptr, glyph);
  EXPECT_EQ(2, glyph->width);
  EXPECT_EQ(2, glyph->height);
  EXPECT_EQ(96, glyph->advanceX);
  EXPECT_EQ(-1, glyph->left);
  EXPECT_EQ(15, glyph->top);
  EXPECT_EQ(1, glyph->dataLength);
  EXPECT_EQ(0x1B, scratch[0]);
  EXPECT_EQ(0x00, scratch[1]);
  EXPECT_EQ(scratch.data(), adapter.data().glyphBitmapHandler(adapter.data().glyphMissCtx, glyph));
}

TEST(FreeInkRasterEpdAdapter, MetricsUseDynamicKerningAndLigatures) {
  FakeRasterFont raster;
  std::array<uint8_t, 2> scratch{};
  FreeInkRasterEpdAdapter adapter(raster, 20, freeink::font::StyleBold, scratch.data(), scratch.size());
  EpdFont& epd = adapter.epdFont();

  EXPECT_EQ(-16, epd.getKerning('A', 'V'));
  EXPECT_EQ(freeink::font::StyleBold, raster.lastStyle);
  EXPECT_EQ(0xFB01, epd.getLigature('f', 'i'));
  int width = 0, height = 0;
  epd.getTextDimensions("fi", &width, &height);
  EXPECT_EQ(0xFB01u, raster.lastRasterized);
  EXPECT_EQ(2, width);
  EXPECT_EQ(15, height);
}

TEST(FreeInkRasterEpdAdapter, TextMeasurementUsesMetricsWithoutRasterizingGlyphs) {
  FakeRasterFont raster;
  std::array<uint8_t, 8> scratch{};
  FreeInkRasterEpdAdapter adapter(raster, 20, freeink::font::StyleNone, scratch.data(), scratch.size(),
                                 &fakeGlyphMetrics, nullptr);

  int width = 0, height = 0;
  adapter.epdFont().getTextDimensions("fi", &width, &height);

  EXPECT_EQ(2, width);
  EXPECT_EQ(15, height);
  EXPECT_EQ(1u, raster.metricsCalls);
  EXPECT_EQ(0u, raster.rasterizeCalls);
  EXPECT_EQ(0xFB01u, raster.lastMeasured);
}

TEST(FreeInkRasterEpdAdapter, PreservesEmptyGlyphAdvanceAndRejectsInsufficientWorkspace) {
  FakeRasterFont raster;
  std::array<uint8_t, 2> scratch{};
  FreeInkRasterEpdAdapter adapter(raster, 20, 0, scratch.data(), scratch.size());
  const EpdGlyph* space = adapter.epdFont().getGlyph(' ');
  ASSERT_NE(nullptr, space);
  EXPECT_EQ(0, space->width);
  EXPECT_EQ(48, space->advanceX);
  EXPECT_EQ(nullptr, adapter.data().glyphBitmapHandler(adapter.data().glyphMissCtx, space));

  std::array<uint8_t, 1> tooSmall{};
  FreeInkRasterEpdAdapter constrained(raster, 20, 0, tooSmall.data(), 0);
  EXPECT_EQ(nullptr, constrained.epdFont().getGlyph('A'));
}

TEST(FreeInkRasterEpdAdapter, FontChainRoutesMissingGlyphsToFallbackFace) {
  SelectiveRasterFont primary('A');
  SelectiveRasterFont fallback('V');
  freeink::font::FontChain chain;
  ASSERT_TRUE(chain.add(&primary, freeink::font::StyleNone));
  ASSERT_TRUE(chain.add(&fallback, freeink::font::StyleNone));

  std::array<uint8_t, 2> scratch{};
  FreeInkRasterEpdAdapter adapter(chain, 18, freeink::font::StyleNone, scratch.data(), scratch.size());
  EpdFont& epd = adapter.epdFont();
  EXPECT_TRUE(epd.hasCodepoint('A'));
  EXPECT_TRUE(epd.hasCodepoint('V'));
  EXPECT_FALSE(epd.hasCodepoint('Z'));
  const EpdGlyph* glyph = epd.getGlyph('V');
  ASSERT_NE(nullptr, glyph);
  EXPECT_EQ('V', fallback.lastRasterized);
  EXPECT_EQ(80, glyph->advanceX);
}

TEST(S3NativeGlyphCache, RetainsPackedGlyphMetadataAndSeparatesStyles) {
  std::vector<uint8_t> arena(S3NativeGlyphCache::kArenaBytes);
  S3NativeGlyphCache cache;
  cache.reset(arena.data(), arena.size());
  const std::array<uint8_t, 4> bitmap{{0x12, 0x34, 0x56, 0x78}};
  const EpdGlyph regular{10, 12, 160, 1, 11, 4, 0};
  const EpdGlyph bold{11, 12, 176, 1, 11, 4, 0};

  ASSERT_TRUE(cache.insert('A', freeink::font::StyleNone, regular, bitmap.data(), bitmap.size()));
  ASSERT_TRUE(cache.insert('A', freeink::font::StyleBold, bold, bitmap.data(), bitmap.size()));

  EpdGlyph found{};
  const uint8_t* foundBitmap = nullptr;
  size_t foundBytes = 0;
  ASSERT_TRUE(cache.lookup('A', freeink::font::StyleNone, found, foundBitmap, foundBytes));
  EXPECT_EQ(10, found.width);
  EXPECT_EQ(160, found.advanceX);
  ASSERT_EQ(bitmap.size(), foundBytes);
  EXPECT_EQ(0x12, foundBitmap[0]);
  ASSERT_TRUE(cache.lookup('A', freeink::font::StyleBold, found, foundBitmap, foundBytes));
  EXPECT_EQ(11, found.width);
  EXPECT_EQ(176, found.advanceX);
}

TEST(S3NativeGlyphCache, EvictsLeastRecentlyUsedEntryAndRejectsOversizeGlyphs) {
  std::vector<uint8_t> arena(S3NativeGlyphCache::kArenaBytes);
  S3NativeGlyphCache cache;
  cache.reset(arena.data(), arena.size());
  const std::array<uint8_t, 1> bitmap{{0x5A}};
  const EpdGlyph glyph{1, 1, 16, 0, 1, 1, 0};
  for (uint32_t cp = 0; cp < S3NativeGlyphCache::kEntryCount; ++cp) {
    ASSERT_TRUE(cache.insert(cp, 0, glyph, bitmap.data(), bitmap.size()));
  }

  EpdGlyph found{};
  const uint8_t* foundBitmap = nullptr;
  size_t foundBytes = 0;
  ASSERT_TRUE(cache.lookup(0, 0, found, foundBitmap, foundBytes));  // keep the oldest entry hot
  ASSERT_TRUE(cache.insert(S3NativeGlyphCache::kEntryCount, 0, glyph, bitmap.data(), bitmap.size()));
  EXPECT_TRUE(cache.lookup(0, 0, found, foundBitmap, foundBytes));
  EXPECT_FALSE(cache.lookup(1, 0, found, foundBitmap, foundBytes));
  EXPECT_TRUE(cache.lookup(S3NativeGlyphCache::kEntryCount, 0, found, foundBitmap, foundBytes));
  EXPECT_FALSE(cache.insert(1000, 0, glyph, bitmap.data(), S3NativeGlyphCache::kBytesPerEntry + 1));
  EXPECT_EQ(S3NativeGlyphCache::kEntryCount, cache.stats().occupied);
  EXPECT_EQ(1u, cache.stats().evictions);
}
