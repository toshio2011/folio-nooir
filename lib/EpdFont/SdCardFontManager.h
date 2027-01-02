#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "SdCardFontStyleMask.h"

#ifndef NOOIR_SD_FONT_DIAGNOSTICS
#define NOOIR_SD_FONT_DIAGNOSTICS 0
#endif

class GfxRenderer;
class SdCardFont;
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
class S3NativeFontFamily;
class S3NativeFontSource;
#endif
struct SdCardFontFamilyInfo;
struct SdCardFontFileInfo;

class SdCardFontManager {
 public:
  SdCardFontManager() = default;
  explicit SdCardFontManager(uint32_t idSalt) : idSalt_(idSalt) {}
  ~SdCardFontManager();
  SdCardFontManager(const SdCardFontManager&) = delete;
  SdCardFontManager& operator=(const SdCardFontManager&) = delete;

  // Load the font file whose physical point size is closest to the reader
  // fontSizeEnum (SMALL=12, MEDIUM=14, LARGE=16, EXTRA_LARGE=18). Only one
  // .cpfont file is loaded; other sizes remain on disk. This keeps resident
  // interval + kern/ligature tables to one size's worth of memory.
  // Returns true on success.
  bool loadFamily(const SdCardFontFamilyInfo& family, GfxRenderer& renderer, uint8_t fontSizeEnum);
  // Native S3 fonts use the requested physical size. The existing CPFONT path
  // continues to resolve sizes through the established family registry.
  bool loadFamily(const SdCardFontFamilyInfo& family, GfxRenderer& renderer, uint8_t fontSizeEnum,
                  uint8_t physicalPointSize);
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  // Load an embedded fallback through the same streamed renderer and resource
  // lifetime used for native SD families.
  bool loadNativeSource(std::unique_ptr<S3NativeFontSource> source, const char* familyName, GfxRenderer& renderer,
                        uint8_t physicalPointSize, bool enableGlyphCache = false);
#endif

  // Load exact 8/10/12 pt files for a separate interface-font selection.
  bool loadFamilyUiSizes(const SdCardFontFamilyInfo& family, GfxRenderer& renderer);
  bool beginFamilyUiSizes(const SdCardFontFamilyInfo& family, GfxRenderer& renderer);
  bool loadFamilyUiSize(const SdCardFontFamilyInfo& family, GfxRenderer& renderer, uint8_t pointSize,
                        uint8_t styleMask = SdCardFontStyleMask::kAll);

  // Additively load the .cpfont of `family` at the exact physical `pointSize`
  // (used for size-matched CJK UI fallback alongside the reader-size font).
  // Does not unload anything. If a font of that size is already loaded its id
  // is reused. Returns the font id, or 0 if the family has no file at that size
  // or loading failed.
  int loadFamilyExtraSize(const SdCardFontFamilyInfo& family, GfxRenderer& renderer, uint8_t pointSize);

  // Unload everything, unregister from renderer.
  void unloadAll(GfxRenderer& renderer, bool clearRendererFallbacks = true);

  // Release rebuildable caches for size-matched UI fallback fonts while
  // retaining the first loaded font, which is the selected reader-size font.
  // No files are read and the owned font objects remain registered.
  void releaseUiFallbackCaches();

  // Release all rebuildable layout/glyph state for fonts owned by this manager
  // at the Reader exit boundary. Font objects and coverage remain registered.
  void releaseReaderCaches();
  // Detach the selected Reader-sized font after its session unless renderer
  // mappings actually reference it as a UI font. Point size is not ownership.
  void releaseReaderFontOwner(GfxRenderer& renderer);
  void beginAllocationRetryBoundary();

#if NOOIR_SD_FONT_DIAGNOSTICS
  void logMemoryStats(const char* stage) const;
#endif

  // Look up the font ID for the loaded family. Returns 0 if nothing loaded
  // or familyName doesn't match.
  int getFontId(const std::string& familyName) const;

  int getFontIdForPointSize(uint8_t pointSize) const;
  uint8_t getLoadedStyleMaskForPointSize(uint8_t pointSize) const;

  // Get name of currently loaded family (empty if none).
  const std::string& currentFamilyName() const { return loadedFamilyName_; };

  // Point size that was actually loaded.
  // 0 if nothing loaded.
  uint8_t currentPointSize() const { return loadedPointSize_; };

 private:
  struct LoadedFont {
    SdCardFont* font = nullptr;  // heap-allocated, owned
    int fontId;
    uint8_t size;
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
    S3NativeFontFamily* native = nullptr;
#endif
  };
  int computeFontId(uint32_t contentHash, const char* familyName, uint8_t pointSize) const;

  // Load+register a single .cpfont file and append it to loaded_.
  // Returns the font id, or 0 on failure (allocation, read, or id collision).
  // Returns false for file/load errors. A valid file with no requested styles
  // is a successful empty result (fontId=0), which lets optional UI roles fall
  // back independently to built-in faces.
  bool loadFile(const SdCardFontFileInfo& file, const char* familyName, GfxRenderer& renderer, uint8_t styleMask,
                int& fontId, uint8_t* loadedStyleMask = nullptr);
#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS
  bool loadNativePointSize(const SdCardFontFamilyInfo& family, GfxRenderer& renderer, uint8_t pointSize,
                           bool enableGlyphCache = true);
  bool loadNativeStyleSet(const SdCardFontFamilyInfo& family, GfxRenderer& renderer, uint8_t pointSize);
  bool registerNativeFamily(std::unique_ptr<S3NativeFontFamily> native, const char* familyName,
                            const char* sourceDescription, GfxRenderer& renderer, uint8_t pointSize);
#endif

  std::string loadedFamilyName_;
  uint8_t loadedPointSize_ = 0;
  std::vector<LoadedFont> loaded_;
  // Interface and reader managers may load the same family at the same size.
  // Keep their internal renderer IDs distinct without changing the persisted
  // family-name selection or any reader ID.
  uint32_t idSalt_ = 0;
};
