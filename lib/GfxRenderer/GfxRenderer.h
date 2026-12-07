#pragma once

#include <EpdFontFamily.h>
#include <HalDisplay.h>

namespace BidiUtils {
// Paragraph base direction for the Unicode BiDi algorithm (UAX#9).
// AUTO: scan text for first strong directional character (P2/P3 rules)
// LTR:  force left-to-right paragraph embedding level
// RTL:  force right-to-left paragraph embedding level
enum class BidiBaseDir : signed char { AUTO = -1, LTR = 0, RTL = 1 };
}  // namespace BidiUtils

class FontCacheManager;
class SdCardFont;

#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <new>
#include <atomic>
#include <string>
#include <vector>

#include "Bitmap.h"
#include "TextDarkness.h"

// Color representation: uint8_t mapped to 4x4 Bayer matrix dithering levels
// 0 = transparent, 1-16 = gray levels (white to black)
enum Color : uint8_t { Clear = 0x00, White = 0x01, LightGray = 0x05, DarkGray = 0x0A, Black = 0x10 };

class GfxRenderer {
 public:
  enum RenderMode { BW, GRAYSCALE_LSB, GRAYSCALE_MSB };

  // Logical screen orientation from the perspective of callers
  enum Orientation {
    Portrait,                  // 480x800 logical coordinates (current default)
    LandscapeClockwise,        // 800x480 logical coordinates, rotated 180° (swap top/bottom)
    PortraitInverted,          // 480x800 logical coordinates, inverted
    LandscapeCounterClockwise  // 800x480 logical coordinates, native panel orientation
  };

 private:
  static constexpr size_t BW_BUFFER_CHUNK_SIZE = 8000;  // 8KB chunks to allow for non-contiguous memory

  HalDisplay& display;
  RenderMode renderMode;
  Orientation orientation;
  bool fadingFix;
  mutable std::atomic<uint32_t> displayUpdateSequence{0};
  mutable std::atomic<int> nextRefreshModeOverride{-1};
  // UI scale changes select the nearest built-in UI font size. Reader fonts
  // (Noto Serif/Sans 12–18 pt) remain controlled by the separate reader font
  // size setting.
  uint8_t uiScalePercent = 100;
  bool uiScaleTextEnabled = true;
  // Reader polarity. When enabled, BW and four-level grayscale rendering
  // map source white to black and source black to white. Activities toggle
  // this only for their page render and restore it on exit.
  bool darkMode = false;
  uint8_t textDarkness_ = 0;
  uint8_t* frameBuffer = nullptr;
  uint16_t panelWidth = HalDisplay::DISPLAY_WIDTH;
  uint16_t panelHeight = HalDisplay::DISPLAY_HEIGHT;
  uint16_t panelWidthBytes = HalDisplay::DISPLAY_WIDTH_BYTES;
  uint32_t frameBufferSize = HalDisplay::BUFFER_SIZE;
  std::vector<uint8_t*> bwBufferChunks;
  std::map<int, EpdFontFamily> fontMap;
  // Mutable because ensureSdCardFontReady() is const (called from layout code
  // that holds a const GfxRenderer&) but triggers SD card reads and heap
  // allocation inside the SdCardFont objects. Same pragmatic compromise as
  // fontCacheManager_ below.
  mutable std::map<int, SdCardFont*> sdCardFonts_;

  // Mutable because drawText() is const but needs to delegate scan-mode
  // recording to the (non-const) FontCacheManager. Same pragmatic compromise
  // as before, concentrated in a single pointer instead of four fields.
  mutable FontCacheManager* fontCacheManager_ = nullptr;

  // Tiled grayscale strip target. When active, drawPixel()/clearScreen()
  // operate on a caller-owned scratch holding one horizontal band of physical
  // rows [_stripY0, _stripY0 + _stripRows) (panelWidthBytes wide) instead of
  // the shared framebuffer, clipping pixels outside the band. Lets grayscale
  // planes render band-by-band straight to the controller without destroying
  // the BW framebuffer (no storeBwBuffer). Mutable because the render path is
  // const. See beginStripTarget()/endStripTarget().
  mutable uint8_t* _stripBuf = nullptr;
  mutable int _stripY0 = 0;
  mutable int _stripRows = 0;
  mutable bool _stripActive = false;

  // Reusable X4 grayscale strip scratch. The reader reserves this while BLE
  // is already stopped for heavy setup, so steady-state cached-page renders
  // do not allocate/free an 8 KB block while NimBLE is resident.
  std::unique_ptr<uint8_t[]> grayscaleStripScratch_;
  size_t grayscaleStripScratchSize_ = 0;

  // CJK UI font fallback map: primary (built-in, Latin-only) UI font id -> a
  // size-matched SD-card font id that carries CJK glyphs. When a string drawn
  // or measured with a mapped primary font contains a CJK codepoint the primary
  // cannot render, the whole string is routed to the mapped fallback so it
  // appears at the same point size as the surrounding UI text. Populated by the
  // app-level SD font setup when an SD family is loaded. See resolveTextFontId().
  std::map<int, int> fallbackFontMap_;

  // Built-in UI ID -> lazily loaded SD interface-font ID. Kept separate from
  // reader/CJK fallback mapping so reader typography is unaffected.
  std::map<int, int> uiFontOverrideMap_;
  // SD styles that should be prepared for each UI override. Roles provided by
  // the built-in fallback face need no SD reads or decompression.
  std::map<int, uint8_t> uiFontOverrideStyleMask_;
  // Bound route diagnostics to one line per logical UI role/style after each
  // override change. This is reset with the mappings and retains no strings.
  mutable uint16_t uiFontRouteDiagnosticMask_ = 0;
  struct UiPreparedText {
    uint32_t hash = 0;
    int fontId = 0;
    uint8_t styleMask = 0;
    bool prepared = false;
  };
  // Small preparation-key cache only; this does not retain rendered strings
  // or glyph bitmaps.
  static constexpr uint8_t UI_PREPARED_TEXT_CAP = 24;
  mutable UiPreparedText uiPreparedText_[UI_PREPARED_TEXT_CAP] = {};
  mutable uint8_t uiPreparedTextCount_ = 0;
  mutable uint8_t uiPreparedTextNext_ = 0;

  // Arabic reader fallback map. Unlike the CJK UI fallback above, this is
  // resolved per codepoint so Latin and Arabic can share one text run.
  std::map<int, int> arabicFallbackFontMap_;
  std::map<uint8_t, int> arabicFallbackByPointSize_;
  std::map<int, uint8_t> fontPointSizes_;

  void diagnoseUiFontRoute(int requestedFontId, int mappedFontId, EpdFontFamily::Style style) const;
  int resolveArabicFallbackFontId(int fontId, uint32_t cp, EpdFontFamily::Style style) const;
  int resolveArabicGlyphFontId(int primaryFontId, int currentFontId, uint32_t cp,
                               EpdFontFamily::Style style) const;
  bool hasArabicFallbackCandidate(int fontId, const char* text, EpdFontFamily::Style style) const;
  int getRenderedTextAdvanceX(int fontId, const char* renderedText, EpdFontFamily::Style style,
                              int8_t characterSpacing = 0, int8_t wordSpacingExtra = 0) const;
  int scaleUiFontRoleId(int fontId) const;
  int scaleUiFontId(int fontId) const;
  void prepareUiTextIfNeeded(int fontId, const char* text, EpdFontFamily::Style style) const;
  int getSmallCapsTextAdvanceX(int fontId, const char* text, EpdFontFamily::Style style,
                               int8_t characterSpacing = 0, int8_t wordSpacingExtra = 0) const;
  void drawSmallCapsText(int fontId, int x, int y, const char* text, bool black,
                         EpdFontFamily::Style style, int8_t characterSpacing = 0, int8_t wordSpacingExtra = 0) const;

  void renderChar(const EpdFontFamily& fontFamily, uint32_t cp, int* x, int* y, bool pixelState,
                  EpdFontFamily::Style style) const;
  void freeBwBufferChunks();
  template <Color color>
  void drawPixelDither(int x, int y) const;
  template <Color color>
  void fillArc(int maxRadius, int cx, int cy, int xDir, int yDir) const;
  // Byte-aligned, orientation-specialized rectangle fill. Rotates the rect's
  // two opposing corners into physical-framebuffer space once, then walks each
  // physical row with head-mask / middle memset / tail-mask byte writes — no
  // per-pixel rotation, no per-pixel RMW.
  template <Color color>
  void fillRectImpl(int x, int y, int width, int height) const;

 public:
  explicit GfxRenderer(HalDisplay& halDisplay)
      : display(halDisplay), renderMode(BW), orientation(Portrait), fadingFix(false) {}
  ~GfxRenderer() { freeBwBufferChunks(); }

  static constexpr int VIEWABLE_MARGIN_TOP = 9;
  static constexpr int VIEWABLE_MARGIN_RIGHT = 3;
  static constexpr int VIEWABLE_MARGIN_BOTTOM = 3;
  static constexpr int VIEWABLE_MARGIN_LEFT = 3;

  // Setup
  void begin();  // must be called right after display.begin()
  void insertFont(int fontId, EpdFontFamily font);
  // Replace an existing renderer family without touching its SD-font owner,
  // point-size registration, or Arabic fallback bindings.
  bool replaceFontFamily(int fontId, EpdFontFamily font) {
    const auto it = fontMap.find(fontId);
    if (it == fontMap.end()) return false;
    it->second = font;
    return true;
  }
  // Clears both the flash-font map and any SD-font registration for fontId.
  // Coupled to avoid dangling SdCardFont* in sdCardFonts_ when callers free
  // the underlying SdCardFont and forget the SD-side unregister.
  void removeFont(int fontId) {
    fontMap.erase(fontId);
    sdCardFonts_.erase(fontId);
    fontPointSizes_.erase(fontId);
    arabicFallbackFontMap_.erase(fontId);
    for (auto it = fallbackFontMap_.begin(); it != fallbackFontMap_.end();) {
      if (it->first == fontId || it->second == fontId) {
        it = fallbackFontMap_.erase(it);
      } else {
        ++it;
      }
    }
    for (auto it = arabicFallbackFontMap_.begin(); it != arabicFallbackFontMap_.end();) {
      if (it->second == fontId) {
        it = arabicFallbackFontMap_.erase(it);
      } else {
        ++it;
      }
    }
    for (auto it = arabicFallbackByPointSize_.begin(); it != arabicFallbackByPointSize_.end();) {
      if (it->second == fontId) {
        it = arabicFallbackByPointSize_.erase(it);
      } else {
        ++it;
      }
    }
    for (auto it = uiFontOverrideMap_.begin(); it != uiFontOverrideMap_.end();) {
      if (it->second == fontId) {
        uiFontOverrideStyleMask_.erase(it->second);
        it = uiFontOverrideMap_.erase(it);
      } else {
        ++it;
      }
    }
  }
  void setFontCacheManager(FontCacheManager* m) { fontCacheManager_ = m; }
  FontCacheManager* getFontCacheManager() const { return fontCacheManager_; }
  bool isFontCacheScanning() const;
  const std::map<int, EpdFontFamily>& getFontMap() const { return fontMap; }
  void registerSdCardFont(int fontId, SdCardFont* font) { sdCardFonts_[fontId] = font; }
  void unregisterSdCardFont(int fontId) { removeFont(fontId); }
  void clearSdCardFonts() { sdCardFonts_.clear(); }
  const std::map<int, SdCardFont*>& getSdCardFonts() const { return sdCardFonts_; }
  bool isSdCardFont(int fontId) const { return sdCardFonts_.count(fontId) > 0; }
  bool isUiFontOverride(int fontId) const {
    for (const auto& entry : uiFontOverrideMap_) {
      if (entry.second == fontId) return true;
    }
    return false;
  }
  // Return the font ID that UI rendering uses for this logical role. Also used
  // by Home's spine glyph preflight so it checks the same face drawText uses.
  int resolveUiFontId(int fontId) const;
  // Return the actual face used to render a text run, including UI scaling and
  // registered CJK fallback routing. Geometry-sensitive UI text must measure
  // the same face that drawText uses.
  int resolveTextFontId(int fontId, const char* text, EpdFontFamily::Style style) const;
  // Point size alone does not make a Reader font a UI owner. Latin-only
  // families never acquire a CJK fallback mapping, even at 8/10/12 pt.
  bool isUiFontReferenced(int fontId) const {
    if (isUiFontOverride(fontId)) return true;
    for (const auto& entry : fallbackFontMap_) {
      if (entry.second == fontId) return true;
    }
    return false;
  }
  // Register/clear size-matched CJK UI fallbacks (see fallbackFontMap_).
  // setFallbackFont maps a primary UI font id to an SD font id of the same size.
  void setFallbackFont(int primaryFontId, int fallbackFontId) { fallbackFontMap_[primaryFontId] = fallbackFontId; }
  void clearFallbackFonts() { fallbackFontMap_.clear(); }
  void setUiFontOverride(int builtinFontId, int sdFontId, int arabicFallbackFontId = 0,
                         uint8_t sdStyleMask = 0x0F) {
    uiFontOverrideMap_[builtinFontId] = sdFontId;
    uiFontOverrideStyleMask_[sdFontId] = sdStyleMask;
    if (arabicFallbackFontId != 0) arabicFallbackFontMap_[sdFontId] = arabicFallbackFontId;
    uiFontRouteDiagnosticMask_ = 0;
  }
  void clearUiFontOverrides() {
    for (const auto& entry : uiFontOverrideMap_) arabicFallbackFontMap_.erase(entry.second);
    uiFontOverrideMap_.clear();
    uiFontOverrideStyleMask_.clear();
    uiFontRouteDiagnosticMask_ = 0;
    uiPreparedTextCount_ = 0;
    uiPreparedTextNext_ = 0;
  }
  void clearUiTextPreparation() const {
    uiPreparedTextCount_ = 0;
    uiPreparedTextNext_ = 0;
  }
  // Register a glyph-level Arabic fallback for one primary reader font.
  void setArabicFallbackFont(int primaryFontId, int fallbackFontId) {
    arabicFallbackFontMap_[primaryFontId] = fallbackFontId;
  }
  // Register the fallback used by a reader font at a given physical point size.
  // SD-card reader fonts use this because their IDs are content-derived.
  void setArabicFallbackForPointSize(uint8_t pointSize, int fallbackFontId) {
    arabicFallbackByPointSize_[pointSize] = fallbackFontId;
  }
  // Bind a dynamically loaded reader font to the closest configured built-in
  // Arabic family. The direct binding avoids relying on a later point-size
  // lookup while an SD font is being used as the primary font.
  void bindArabicFallbackForPointSize(int primaryFontId, uint8_t pointSize);
  void registerFontPointSize(int fontId, uint8_t pointSize) { fontPointSizes_[fontId] = pointSize; }
  // Ensure SD card font glyph data is loaded for the given text. Called from layout code
  // (which holds a const GfxRenderer&) before measuring word widths. Safe to call on non-SD fonts (no-op).
  // styleMask: bitmask of styles to prepare (bit 0=regular, 1=bold, 2=italic, 3=bold-italic).
  void ensureSdCardFontReady(int fontId, const char* utf8Text, uint8_t styleMask = 0x0F) const;
  void ensureSdCardFontReady(int fontId, const std::deque<std::string>& words, bool includeHyphen,
                             uint8_t styleMask = 0x0F) const;

  // Orientation control (affects logical width/height and coordinate transforms)
  void setOrientation(const Orientation o) { orientation = o; }
  Orientation getOrientation() const { return orientation; }

  // Fading fix control
  void setFadingFix(const bool enabled) { fadingFix = enabled; }

  // Apply the Settings > Display > UI Scale value to UI text only. This is
  // deliberately separate from ThemeMetrics so layout geometry stays stable.
  void setUiScalePercent(const uint8_t percent) { uiScalePercent = percent; }
  void setUiScaleTextEnabled(const bool enabled) { uiScaleTextEnabled = enabled; }

  void setDarkMode(const bool enabled) { darkMode = enabled; }
  bool isDarkMode() const { return darkMode; }
  void setTextDarkness(const uint8_t level) { textDarkness_ = level <= 2 ? level : 0; }
  uint8_t getTextDarkness() const { return textDarkness_; }
  class TextDarknessScope {
   public:
    TextDarknessScope(GfxRenderer& renderer, const uint8_t level)
        : renderer_(renderer), previous_(renderer.textDarkness_) {
      renderer_.setTextDarkness(level);
    }
    ~TextDarknessScope() { renderer_.textDarkness_ = previous_; }
    TextDarknessScope(const TextDarknessScope&) = delete;
    TextDarknessScope& operator=(const TextDarknessScope&) = delete;

   private:
    GfxRenderer& renderer_;
    uint8_t previous_;
  };

  // Screen ops
  int getScreenWidth() const;
  int getScreenHeight() const;
  void tapToLogical(float nx, float ny, int& outX, int& outY) const;
  void beginDiagnosticFrame() const;
  void displayBuffer(HalDisplay::RefreshMode refreshMode = HalDisplay::FAST_REFRESH,
                     const char* diagnosticReason = nullptr) const;
  void requestNextRefreshMode(HalDisplay::RefreshMode refreshMode) const {
    nextRefreshModeOverride.store(static_cast<int>(refreshMode), std::memory_order_release);
  }
  void clearNextRefreshModeOverride() const { nextRefreshModeOverride.store(-1, std::memory_order_release); }
  uint32_t getDisplayUpdateSequence() const {
    return displayUpdateSequence.load(std::memory_order_acquire);
  }
  // Non-blocking refresh: starts the waveform and returns so CPU work (e.g.
  // grayscale strip rendering) can overlap the panel's refresh time. The
  // framebuffer must stay untouched until waitRefreshComplete(). Falls back to
  // a blocking refresh when fadingFix is enabled or the panel lacks deferral
  // support. See HalDisplay::displayBufferAsync for the baseline contract.
  void displayBufferAsync(HalDisplay::RefreshMode refreshMode = HalDisplay::FAST_REFRESH) const;
  void waitRefreshComplete() const;
  // True when displayBufferAsync() genuinely overlaps: panel defers and
  // fadingFix isn't forcing the blocking path. Callers can skip overlap
  // scaffolding (e.g. whole-plane grayscale buffers) when false.
  bool supportsAsyncRefresh() const;
  // EXPERIMENTAL: Windowed update - display only a rectangular region
  // void displayWindow(int x, int y, int width, int height) const;
  void invertScreen() const;
  void clearScreen(uint8_t color = 0xFF) const;
  void getOrientedViewableTRBL(int* outTop, int* outRight, int* outBottom, int* outLeft) const;

  // Tiled grayscale strip target. While active, drawPixel() and clearScreen()
  // operate on `scratch` (panelWidthBytes * stripRows bytes, holding physical
  // rows [stripY0, stripY0 + stripRows)) instead of the framebuffer; pixels
  // whose physical row falls outside the band are clipped. The clip is applied
  // after the orientation rotate, so it is orientation-agnostic. Used to render
  // grayscale planes band-by-band without a full second buffer.
  void beginStripTarget(uint8_t* scratch, int stripY0, int stripRows) const;
  void endStripTarget() const;

  // Band culling for tiled grayscale. Takes a glyph bounding box in logical
  // screen coords and returns false only when a strip is active AND the box's
  // physical y-extent lies entirely outside the active band, letting callers
  // skip an expensive bitmap decode. Returns true when no strip is active.
  // Corners are rotated to physical, so it is orientation-aware.
  bool glyphIntersectsStrip(int x0, int y0, int x1, int y1) const;

  // Active pixel-write target for raw writers (DirectPixelWriter) that bypass
  // drawPixel for speed. When a strip target is active these return the band
  // scratch plus its physical-row origin and extent; otherwise the full
  // framebuffer ([0, panelHeight)). Writers subtract the origin and clip to the
  // extent, so they honor tiled-grayscale banding without per-pixel method calls.
  uint8_t* getWriteTarget() const { return _stripActive ? _stripBuf : frameBuffer; }
  int getWriteOriginY() const { return _stripActive ? _stripY0 : 0; }
  int getWriteRows() const { return _stripActive ? _stripRows : panelHeight; }

  // Drawing
  void drawPixel(int x, int y, bool state = true) const;
  // Read the raw framebuffer state at a logical coordinate. This is used by
  // streamed two-plane readers when a later plane needs to toggle a pixel
  // written by an earlier plane, without allocating another full plane.
  bool isPixelBlack(int x, int y) const;
  void drawLine(int x1, int y1, int x2, int y2, bool state = true) const;
  void drawLine(int x1, int y1, int x2, int y2, int lineWidth, bool state) const;
  void drawArc(int maxRadius, int cx, int cy, int xDir, int yDir, int lineWidth, bool state) const;
  void drawRect(int x, int y, int width, int height, bool state = true) const;
  void drawRect(int x, int y, int width, int height, int lineWidth, bool state) const;
  void drawRoundedRect(int x, int y, int width, int height, int lineWidth, int cornerRadius, bool state) const;
  void drawRoundedRect(int x, int y, int width, int height, int lineWidth, int cornerRadius, bool roundTopLeft,
                       bool roundTopRight, bool roundBottomLeft, bool roundBottomRight, bool state) const;
  void maskRoundedRectOutsideCorners(int x, int y, int width, int height, int radius, Color color = Color::White) const;
  void fillRect(int x, int y, int width, int height, bool state = true) const;
  void fillRectDither(int x, int y, int width, int height, Color color) const;
  void fillRoundedRect(int x, int y, int width, int height, int cornerRadius, Color color) const;
  void fillRoundedRect(int x, int y, int width, int height, int cornerRadius, bool roundTopLeft, bool roundTopRight,
                       bool roundBottomLeft, bool roundBottomRight, Color color) const;
  void drawImage(const uint8_t bitmap[], int x, int y, int width, int height) const;
  void drawIcon(const uint8_t bitmap[], int x, int y, int size) const;
  void drawBitmap(const Bitmap& bitmap, int x, int y, int maxWidth, int maxHeight, float cropX = 0,
                  float cropY = 0, bool allowUpscale = false) const;
  // Cover artwork is authored with its own foreground/background polarity.
  // These helpers preserve that source appearance while the surrounding UI
  // remains in Dark Mode.
  void drawBitmapPreservingPolarity(const Bitmap& bitmap, int x, int y, int maxWidth, int maxHeight,
                                    float cropX = 0, float cropY = 0, bool allowUpscale = false) const;
  void fillRectPreservingPolarity(int x, int y, int width, int height, bool state = false) const;
  bool drawPerspectiveBitmap(const Bitmap& bitmap, int x, int y, int width, int leftHeight,
                             int rightHeight) const;
  bool drawPerspectiveBitmapPreservingPolarity(const Bitmap& bitmap, int x, int y, int width,
                                               int leftHeight, int rightHeight) const;
  void drawTextPreservingPolarity(int fontId, int x, int y, const char* text, bool black = true,
                                  EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;
  void drawBitmap1Bit(const Bitmap& bitmap, int x, int y, int maxWidth, int maxHeight,
                      bool allowUpscale = false) const;
  void fillPolygon(const int* xPoints, const int* yPoints, int numPoints, bool state = true) const;

  // Snapshot / restore a screen-coordinate framebuffer region (byte-aligned in
  // panel memory). readFramebufferRegion returns the bytes written to dst, or
  // 0 when the region is empty, offscreen, or exceeds dstCapacity. Pass the
  // same rectangle to writeFramebufferRegion to restore the saved pixels.
  // Enables partial-repaint patterns (e.g. moving a selection highlight)
  // without re-rendering the whole page.
  size_t readFramebufferRegion(int x, int y, int w, int h, uint8_t* dst, size_t dstCapacity) const;
  void writeFramebufferRegion(int x, int y, int w, int h, const uint8_t* src);

  // Text
  int getTextWidth(int fontId, const char* text, EpdFontFamily::Style style = EpdFontFamily::REGULAR,
                   BidiUtils::BidiBaseDir baseDir = BidiUtils::BidiBaseDir::AUTO,
                   int8_t characterSpacing = 0, int8_t wordSpacingExtra = 0) const;
  void drawCenteredText(int fontId, int y, const char* text, bool black = true,
                        EpdFontFamily::Style style = EpdFontFamily::REGULAR,
                        BidiUtils::BidiBaseDir baseDir = BidiUtils::BidiBaseDir::AUTO) const;
  void drawText(int fontId, int x, int y, const char* text, bool black = true,
                EpdFontFamily::Style style = EpdFontFamily::REGULAR,
                BidiUtils::BidiBaseDir baseDir = BidiUtils::BidiBaseDir::AUTO,
                int8_t characterSpacing = 0, int8_t wordSpacingExtra = 0) const;
  int getSpaceWidth(int fontId, EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;
  /// Returns the total inter-word advance: fp4::toPixel(spaceAdvance + kern(leftCp,' ') + kern(' ',rightCp)).
  /// Using a single snap avoids the +/-1 px rounding error that arises when space advance and kern are
  /// snapped separately and then added as integers.
  int getSpaceAdvance(int fontId, uint32_t leftCp, uint32_t rightCp, EpdFontFamily::Style style) const;
  /// Returns the kerning adjustment between two adjacent codepoints.
  int getKerning(int fontId, uint32_t leftCp, uint32_t rightCp, EpdFontFamily::Style style,
                 int8_t characterSpacing = 0) const;
  int getCharacterSpacingAdvance(uint32_t leftCp, uint32_t rightCp, int8_t characterSpacing) const;
  int getTextAdvanceX(int fontId, const char* text, EpdFontFamily::Style style,
                      int8_t characterSpacing = 0, int8_t wordSpacingExtra = 0) const;
  int getFontAscenderSize(int fontId) const;
  int getLineHeight(int fontId) const;
  int getLineHeight(int fontId, float compression) const;
  // Measure the actual selected Arabic-fallback bitmap envelope relative to
  // drawText's line origin. This follows the same bidi, fallback, shaping,
  // and combining-mark placement path as drawText, but does not decode
  // bitmaps. Returns false when no fallback glyph is present.
  bool getTextFallbackVerticalBounds(int fontId, const char* text, EpdFontFamily::Style style, int* minY, int* maxY,
                                     BidiUtils::BidiBaseDir baseDir = BidiUtils::BidiBaseDir::AUTO) const;
  // Resolve a requested EPUB point size to the nearest registered reader font
  // in the same family. Returns the original font when no alternate size is
  // available (for example, a single-size SD-card family).
  int resolveFontIdForPointSize(int fontId, uint8_t pointSize) const;
  uint8_t getFontPointSize(int fontId) const;
  std::string truncatedText(int fontId, const char* text, int maxWidth,
                            EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;
  /// Word-wrap \p text into at most \p maxLines lines, each no wider than
  /// \p maxWidth pixels. Overflowing words and excess lines are UTF-8-safely
  /// truncated with an ellipsis (U+2026).
  std::vector<std::string> wrappedText(int fontId, const char* text, int maxWidth, int maxLines,
                                       EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;

  // Helper for drawing rotated text (90 degrees clockwise, for side buttons)
  void drawTextRotated90CW(int fontId, int x, int y, const char* text, bool black = true,
                           EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;
  int getTextHeight(int fontId) const;

  // Grayscale functions
  void setRenderMode(const RenderMode mode) { this->renderMode = mode; }
  RenderMode getRenderMode() const { return renderMode; }
  // Grayscale preconditioning settle pass (no-op on X4). The rect overload
  // takes the gray region in LOGICAL screen coordinates and rotates it to the
  // panel; the no-arg overload settles the full frame. Call after the BW base
  // frame is displayed and before the grayscale planes are written.
  void preconditionGrayscale() const;
  void preconditionGrayscale(int x, int y, int w, int h) const;
  // Display the framebuffer as the base frame for a grayscale overlay that
  // follows (X3: OEM differential base waveform; others: plain display with
  // `fallback`).
  void displayGrayscaleBase(HalDisplay::RefreshMode fallback = HalDisplay::HALF_REFRESH) const;
  void copyGrayscaleLsbBuffers() const;
  void copyGrayscaleMsbBuffers() const;
  void displayGrayBuffer() const;
  // Remove grayscale-plane coverage from a BW-only overlay after the page has
  // been rendered. The intact BW frame remains visible through the overlay.
  void clearGrayscaleMaskRect(int x, int y, int width, int height) const;

  // Tiled grayscale (X4): stream one band of a plane straight to controller RAM
  // from `scratch` (panelWidthBytes * numRows, physical rows [yStart, yStart+
  // numRows)), bypassing the framebuffer. supportsStripGrayscale() gates use.
  void writeGrayscalePlaneStrip(bool lsbPlane, const uint8_t* scratch, int yStart, int numRows) const;
  bool supportsStripGrayscale() const;
  bool reserveGrayscaleStripScratch(size_t bytes);
  uint8_t* getGrayscaleStripScratch(size_t bytes) const;
  void releaseGrayscaleStripScratch();
  bool storeBwBuffer();    // Returns true if buffer was stored successfully
  void restoreBwBuffer();  // Restore and free the stored buffer
  void cleanupGrayscaleWithFrameBuffer() const;

  // Font helpers
  const uint8_t* getGlyphBitmap(const EpdFontData* fontData, const EpdGlyph* glyph) const;

  // Lend the 48 KB framebuffer's bytes to a memory-hungry phase (chapter
  // builds) WITHOUT freeing the allocation, so it never moves and repeated
  // loans cannot fragment the heap. Between release and restore NOTHING may
  // draw or display — the panel keeps showing its last refreshed image. The
  // lent bytes are published via buildscratch::claim() for consumers like
  // InflateStream. restore returns the buffer white, so the caller must
  // redraw the full screen; it cannot fail (no allocation involved).
  void releaseFrameBufferForBuild();
  bool restoreFrameBufferAfterBuild();
  bool hasFrameBuffer() const { return frameBuffer != nullptr; }

  // RAII form of the loan above, for blocking build regions with early-return
  // error paths: restores on scope exit (or explicitly via end()). Display the
  // popup/screen the panel should hold BEFORE constructing one. Constructing
  // while the framebuffer is already lent yields an inert loan (nesting-safe).
  class FrameBufferLoan {
   public:
    explicit FrameBufferLoan(GfxRenderer& renderer);
    ~FrameBufferLoan() { end(); }
    void end();
    FrameBufferLoan(const FrameBufferLoan&) = delete;
    FrameBufferLoan& operator=(const FrameBufferLoan&) = delete;

   private:
    GfxRenderer& renderer_;
    bool active_ = false;
  };

  // Low level functions
  uint8_t* getFrameBuffer() const;
  size_t getBufferSize() const;
  uint16_t getDisplayWidth() const { return panelWidth; }
  uint16_t getDisplayHeight() const { return panelHeight; }
  uint16_t getDisplayWidthBytes() const { return panelWidthBytes; }

  // Region cache: take a logical (orientation-aware) rect, hit the framebuffer
  // bytes that the rect can have touched, and pump them in or out of a caller-
  // supplied buffer. Used by HomeActivity to snapshot just the cover tile
  // (~16 KB in Portrait) instead of cloning the entire 48 KB framebuffer.
  //
  // getRegionByteSize: required buffer length for the rect at current orientation.
  // copyRegionToBuffer / copyBufferToRegion: false if `bufSize` is smaller than that.
  size_t getRegionByteSize(int logicalX, int logicalY, int logicalW, int logicalH) const;
  bool copyRegionToBuffer(int logicalX, int logicalY, int logicalW, int logicalH, uint8_t* buf, size_t bufSize) const;
  bool copyBufferToRegion(int logicalX, int logicalY, int logicalW, int logicalH, const uint8_t* buf,
                          size_t bufSize) const;
};
