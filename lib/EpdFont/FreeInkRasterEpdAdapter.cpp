#include "FreeInkRasterEpdAdapter.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
#include <algorithm>
#include <limits>

#include "../../src/util/S3RasterGlyphAdapter.h"

namespace {
uint8_t boundedLineHeight(const int16_t lineHeight) {
  if (lineHeight <= 0) return 0;
  return static_cast<uint8_t>(std::min<int32_t>(lineHeight, std::numeric_limits<uint8_t>::max()));
}
int16_t boundedBearing(const int32_t value) {
  return static_cast<int16_t>(std::max<int32_t>(std::numeric_limits<int16_t>::min(),
      std::min<int32_t>(value, std::numeric_limits<int16_t>::max())));
}
uint16_t fixedAdvance(const int16_t advance) {
  if (advance <= 0) return 0;
  return static_cast<uint16_t>(std::min<int32_t>(static_cast<int32_t>(advance) * 16,
                                                std::numeric_limits<uint16_t>::max()));
}
int8_t fixedKerning(const int16_t kerningPx) {
  const int32_t fixed = static_cast<int32_t>(kerningPx) * 16;
  return static_cast<int8_t>(std::max<int32_t>(std::numeric_limits<int8_t>::min(),
      std::min<int32_t>(fixed, std::numeric_limits<int8_t>::max())));
}
}  // namespace

FreeInkRasterEpdAdapter::FreeInkRasterEpdAdapter(freeink::font::RasterFont& font, const uint16_t pixelSize,
                                                 const uint8_t styleFlags, uint8_t* packedWorkspace,
                                                 const size_t packedWorkspaceCapacity)
    : font_(font),
      pixelSize_(pixelSize),
      styleFlags_(styleFlags & static_cast<uint8_t>(freeink::font::StyleBold | freeink::font::StyleItalic)),
      packedWorkspace_(packedWorkspace),
      packedWorkspaceCapacity_(packedWorkspaceCapacity),
      epdFont_(&data_) {
  const int16_t lineHeight = font_.lineHeight(pixelSize_);
  data_.advanceY = boundedLineHeight(lineHeight);
  data_.ascender = std::max<int16_t>(0, font_.ascent(pixelSize_));
  data_.descender = std::max<int16_t>(0, static_cast<int16_t>(data_.advanceY - data_.ascender));
  data_.is2Bit = true;
  data_.glyphMissHandler = &FreeInkRasterEpdAdapter::loadGlyph;
  data_.glyphMissCtx = this;
  data_.coverageHandler = &FreeInkRasterEpdAdapter::hasCodepoint;
  data_.glyphBitmapHandler = &FreeInkRasterEpdAdapter::glyphBitmap;
  data_.kerningHandler = &FreeInkRasterEpdAdapter::getKerning;
  data_.ligatureHandler = &FreeInkRasterEpdAdapter::getLigature;
}

const EpdGlyph* FreeInkRasterEpdAdapter::loadGlyph(void* ctx, const uint32_t codepoint) {
  auto& self = *static_cast<FreeInkRasterEpdAdapter*>(ctx);
  self.packedBytes_ = 0;
  self.glyph_ = {};
  if (!self.valid() || !self.font_.hasGlyph(codepoint)) return nullptr;

  const freeink::font::GlyphBitmap* raster =
      self.font_.rasterize(codepoint, self.pixelSize_);
  if (!raster || raster->width > std::numeric_limits<uint8_t>::max() ||
      raster->height > std::numeric_limits<uint8_t>::max()) return nullptr;

  size_t packedBytes = 0;
  if (!s3_font::packCoverageToEpd2Bit(raster->pixels, raster->width, raster->height, self.packedWorkspace_,
                                      self.packedWorkspaceCapacity_, &packedBytes)) return nullptr;
  if (packedBytes > std::numeric_limits<uint16_t>::max()) return nullptr;

  self.glyph_.width = static_cast<uint8_t>(raster->width);
  self.glyph_.height = static_cast<uint8_t>(raster->height);
  self.glyph_.advanceX = fixedAdvance(raster->advance);
  self.glyph_.left = raster->xoff;
  self.glyph_.top = boundedBearing(-static_cast<int32_t>(raster->yoff));
  self.glyph_.dataLength = static_cast<uint16_t>(packedBytes);
  self.glyph_.dataOffset = 0;
  self.packedBytes_ = packedBytes;
  return &self.glyph_;
}

const uint8_t* FreeInkRasterEpdAdapter::glyphBitmap(void* ctx, const EpdGlyph* glyph) {
  const auto& self = *static_cast<const FreeInkRasterEpdAdapter*>(ctx);
  if (glyph != &self.glyph_ || self.packedBytes_ == 0 || !self.packedWorkspace_) return nullptr;
  return self.packedWorkspace_;
}

bool FreeInkRasterEpdAdapter::hasCodepoint(void* ctx, const uint32_t codepoint) {
  return static_cast<const FreeInkRasterEpdAdapter*>(ctx)->font_.hasGlyph(codepoint);
}

int8_t FreeInkRasterEpdAdapter::getKerning(void* ctx, const uint32_t leftCodepoint,
                                           const uint32_t rightCodepoint) {
  const auto& self = *static_cast<const FreeInkRasterEpdAdapter*>(ctx);
  return fixedKerning(self.font_.kerning(leftCodepoint, rightCodepoint, self.pixelSize_, self.styleFlags_));
}

uint32_t FreeInkRasterEpdAdapter::getLigature(void* ctx, const uint32_t leftCodepoint,
                                              const uint32_t rightCodepoint) {
  const auto& self = *static_cast<const FreeInkRasterEpdAdapter*>(ctx);
  return self.font_.ligature(leftCodepoint, rightCodepoint, self.styleFlags_);
}
#endif
