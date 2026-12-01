#include <array>
#include <cstdint>

#include <gtest/gtest.h>

#include "EpdFont/FreeInkRasterEpdAdapter.h"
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
 private:
  std::array<uint8_t, 4> coverage{{0, 85, 170, 255}};
  freeink::font::GlyphBitmap glyph{};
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
