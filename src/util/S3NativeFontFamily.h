#pragma once

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <EpdFontFamily.h>
#include <FtFont.h>
#include <TtfFont.h>

#include <array>
#include <memory>

#include "../../lib/EpdFont/FreeInkRasterEpdAdapter.h"
#include "S3NativeGlyphCache.h"

// Random-access, read-only font bytes whose lifetime is transferred to one
// S3NativeFontFamily. An EPUB/resource adapter can implement this interface
// without changing the common CSS parser or copying the font into RAM. The
// stable identity must distinguish a replaced resource at the same path.
class S3NativeFontSource {
 public:
  virtual ~S3NativeFontSource() = default;
  virtual uint64_t size() const = 0;
  virtual uint32_t stableIdentity() const = 0;
  virtual unsigned long readAt(unsigned long offset, unsigned char* buffer, unsigned long count) = 0;
};

// Owns one SD-streamed scalable family for a single Reader font size. It is
// deliberately S3-only and non-copyable; SdCardFontManager controls its
// registration and release lifetime.
class S3NativeFontFamily {
 public:
  static constexpr size_t kGlyphWorkspaceBytes = 16u * 1024u;
  static constexpr uint64_t kMaximumFontFileBytes = 24u * 1024u * 1024u;
  static constexpr size_t kGsubByteBudget = 64u * 1024u;
  static constexpr size_t kGposByteBudget = 128u * 1024u;

  S3NativeFontFamily() = default;
  ~S3NativeFontFamily();
  S3NativeFontFamily(const S3NativeFontFamily&) = delete;
  S3NativeFontFamily& operator=(const S3NativeFontFamily&) = delete;

  bool load(const char* path, uint8_t pointSize, bool enableGlyphCache = true);
  bool load(std::unique_ptr<S3NativeFontSource> source, uint8_t pointSize, bool enableGlyphCache = true);
  bool ready() const { return ready_; }
  uint8_t pointSize() const { return pointSize_; }
  uint16_t pixelSize() const { return pixelSize_; }
  uint32_t contentFingerprint() const { return contentFingerprint_; }
  EpdFontFamily epdFamily() const;

 private:
  static unsigned long readAt(void* context, unsigned long offset, unsigned char* buffer, unsigned long count);
  static bool loadGlyphMetrics(void* context, freeink::font::RasterFont& font, uint32_t codepoint,
                               uint16_t pixelSize, uint8_t styleFlags, EpdGlyph& metrics);
  static constexpr uint8_t styleForFace(size_t index) {
    return index == 1 ? freeink::font::StyleBold
         : index == 2 ? freeink::font::StyleItalic
         : index == 3 ? static_cast<uint8_t>(freeink::font::StyleBold | freeink::font::StyleItalic)
                      : freeink::font::StyleNone;
  }
  static constexpr int weightForFace(size_t index) { return (index == 1 || index == 3) ? 700 : 400; }
  static constexpr bool italicForFace(size_t index) { return index == 2 || index == 3; }

  std::unique_ptr<S3NativeFontSource> source_;
  std::array<freeink::font::FtFont, 4> faces_{};
  freeink::font::FontChain chain_{};
  std::array<std::unique_ptr<FreeInkRasterEpdAdapter>, 4> adapters_{};
  S3NativeGlyphCache glyphCache_{};
  uint8_t* glyphCacheArena_ = nullptr;
  uint8_t* glyphWorkspace_ = nullptr;
  unsigned long fileSize_ = 0;
  uint8_t pointSize_ = 0;
  uint16_t pixelSize_ = 0;
  uint32_t contentFingerprint_ = 0;
  bool glyphCacheRequested_ = true;
  bool ready_ = false;
};

#endif  // FREEINK_CAP_NATIVE_FONTS
