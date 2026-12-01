#pragma once

#include <cstddef>
#include <cstdint>

#include "EpdFont.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
#include <Font.h>

// Bridges the pinned FreeInkFont RasterFont contract into Nooir's ordinary
// EpdFont/GfxRenderer path. The owner supplies the packed workspace (normally
// byte-addressable PSRAM on S3) and keeps this adapter and RasterFont alive
// while the registered EpdFontFamily is in use. No allocation or file I/O is
// performed by this adapter.
class FreeInkRasterEpdAdapter {
 public:
  FreeInkRasterEpdAdapter(freeink::font::RasterFont& font, uint16_t pixelSize, uint8_t styleFlags,
                          uint8_t* packedWorkspace, size_t packedWorkspaceCapacity);

  EpdFont& epdFont() { return epdFont_; }
  const EpdFont& epdFont() const { return epdFont_; }
  EpdFontData& data() { return data_; }
  const EpdFontData& data() const { return data_; }
  uint16_t pixelSize() const { return pixelSize_; }
  bool valid() const { return pixelSize_ != 0; }

 private:
  static const EpdGlyph* loadGlyph(void* ctx, uint32_t codepoint);
  static const uint8_t* glyphBitmap(void* ctx, const EpdGlyph* glyph);
  static bool hasCodepoint(void* ctx, uint32_t codepoint);
  static int8_t getKerning(void* ctx, uint32_t leftCodepoint, uint32_t rightCodepoint);
  static uint32_t getLigature(void* ctx, uint32_t leftCodepoint, uint32_t rightCodepoint);

  freeink::font::RasterFont& font_;
  uint16_t pixelSize_;
  uint8_t styleFlags_;
  uint8_t* packedWorkspace_;
  size_t packedWorkspaceCapacity_;
  size_t packedBytes_ = 0;
  EpdGlyph glyph_{};
  EpdFontData data_{};
  EpdFont epdFont_;
};
#endif
