#include "SleepActivity.h"

#include <Epub.h>
#include <FsHelpers.h>
#include <GfxRenderer.h>
#include <Epub/blocks/ImageBlock.h>
#include <HalStorage.h>
#include <HalClock.h>
#include <I18n.h>
#include <Memory.h>
#include <PNGdec.h>
#include <PngToBmpConverter.h>
#include <SdCardFontSystem.h>
#include <Txt.h>
#include <WiFi.h>
#include <Xtc.h>
#include <FontCacheManager.h>
#include <esp_heap_caps.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <memory>
#include <new>

#include "CrossPointSettings.h"
#include "CrossPointState.h"
#include "BleInput.h"
#include "RecentBooksStore.h"
#include "StatisticsSnapshot.h"
#include "ToDoStore.h"
#include "activities/RenderLock.h"
#include "activities/reader/ReaderUtils.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "images/MoonIcon.h"
#include "images/NooirLogo360.h"
#include "util/ClipFile.h"
#include "util/HomeSnapshotPolicy.h"
#include "util/HeapLifetimeDiagnostics.h"
#include "util/SleepScreenMode.h"
#include "util/EpubDiagnostics.h"
#include "util/StatisticsCover.h"
#include "util/StatisticsDate.h"

namespace {

enum class OverlayOpenFailure : uint8_t { None, Allocation, Open };
struct OverlayPngIoDiagnostics {
  OverlayOpenFailure openFailure = OverlayOpenFailure::None;
  bool fileOpened = false;
  bool fileSizeKnown = false;
  int32_t fileSize = -1;
  int32_t lastRequestedBytes = 0;
  int32_t lastReadBytes = 0;
  int32_t lastRequestedSeekPosition = 0;
  int32_t lastSeekResult = 0;
  uint32_t readCalls = 0;
  uint32_t shortReadCount = 0;
  uint32_t seekCalls = 0;
  uint32_t seekFailureCount = 0;
};
OverlayPngIoDiagnostics overlayPngIo;
uint8_t sleepAssetLogCount = 0;
constexpr uint8_t MAX_SLEEP_ASSET_LOGS = 18;
constexpr size_t SLEEP_PNG_HEADROOM_BYTES = 16 * 1024;
constexpr size_t SLEEP_PNG_REQUIRED_CONTIGUOUS_BYTES = sizeof(PNG);
constexpr size_t SLEEP_PNG_MINIMUM_FREE_BYTES = SLEEP_PNG_REQUIRED_CONTIGUOUS_BYTES + SLEEP_PNG_HEADROOM_BYTES;
bool sleepPngPreflightComplete = false;
bool sleepPngAllocationAllowed = false;

void logSleepAsset(const char* stage, const char* path, const char* reason = nullptr) {
  if (sleepAssetLogCount >= MAX_SLEEP_ASSET_LOGS) return;
  LOG_INF("SLP", "%s path=%.96s reason=%s free=%u largest=%u", stage, path ? path : "-",
          reason ? reason : "none", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  ++sleepAssetLogCount;
}

const char* overlayPngOpenFailureReason() {
  switch (overlayPngIo.openFailure) {
    case OverlayOpenFailure::Allocation:
      return "file_handle";
    case OverlayOpenFailure::Open:
      return "storage_open";
    case OverlayOpenFailure::None:
      break;
  }
  if (!overlayPngIo.fileOpened) return "storage_open";
  if (overlayPngIo.shortReadCount > 0) return "short_sd_read";
  return "png_header_or_format";
}

void logOverlayPngIoFailure(const char* operation, const char* path, const char* reason, const int result,
                            const int lastError) {
  LOG_INF("SLP",
          "png_io_failure operation=%s path=%.96s reason=%s result=%d last_error=%d file_opened=%d "
          "file_size_known=%d file_size=%d read_calls=%u read_req=%d read_got=%d short_reads=%u "
          "seek_calls=%u seek_pos=%d seek_result=%d seek_failures=%u",
          operation ? operation : "unknown", path ? path : "-", reason ? reason : "unknown", result, lastError,
          overlayPngIo.fileOpened ? 1 : 0, overlayPngIo.fileSizeKnown ? 1 : 0, overlayPngIo.fileSize,
          static_cast<unsigned>(overlayPngIo.readCalls), overlayPngIo.lastRequestedBytes,
          overlayPngIo.lastReadBytes, static_cast<unsigned>(overlayPngIo.shortReadCount),
          static_cast<unsigned>(overlayPngIo.seekCalls), overlayPngIo.lastRequestedSeekPosition,
          overlayPngIo.lastSeekResult, static_cast<unsigned>(overlayPngIo.seekFailureCount));
}

template <typename Release>
void releaseSleepOwner(const char* owner, Release&& release) {
  const size_t beforeFree = ESP.getFreeHeap();
  const size_t beforeLargest = ESP.getMaxAllocHeap();
  release();
  LOG_INF("SLPMEM", "owner=%s free=%u->%u largest=%u->%u", owner ? owner : "unknown",
          static_cast<unsigned>(beforeFree), static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(beforeLargest), static_cast<unsigned>(ESP.getMaxAllocHeap()));
}

void releaseSleepBoundaryCaches(GfxRenderer& renderer) {
#if NOOIR_HEAP_LIFETIME_TRACE
  heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::SleepCleanup);
  heap_lifetime_trace::checkpoint("sleep_cleanup_begin");
#endif
  const size_t startFree = ESP.getFreeHeap();
  const size_t startLargest = ESP.getMaxAllocHeap();
  LOG_INF("SLPMEM", "stage=boundary_begin free=%u largest=%u", static_cast<unsigned>(startFree),
          static_cast<unsigned>(startLargest));

  RenderLock renderLock;
  releaseSleepOwner("renderer_rebuildable_font_cache", [&renderer] {
    if (auto* fontCache = renderer.getFontCacheManager()) fontCache->releaseSdFontCaches();
  });
  releaseSleepOwner("reader_shared_font_cache", [] { sdFontSystem.releaseReaderCaches(); });
  releaseSleepOwner("ui_fallback_glyph_cache", [] { sdFontSystem.releaseUiFallbackCaches(); });
  releaseSleepOwner("interface_font_assets", [] { sdFontSystem.releaseInterfaceFontCaches(); });
  releaseSleepOwner("reader_font_coverage_owner", [&renderer] { sdFontSystem.releaseReaderFontOwner(renderer); });
  releaseSleepOwner("image_render_cache", [] { ImageBlock::releaseRenderCache(); });
  releaseSleepOwner("reader_grayscale_scratch", [&renderer] { renderer.releaseGrayscaleStripScratch(); });

#if NOOIR_HEAP_LIFETIME_TRACE
  renderLock.unlock();
  heap_lifetime_trace::checkpoint("sleep_cleanup_complete");
  heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::Unknown);
#endif
  LOG_INF("SLPMEM", "stage=boundary_ready free=%u->%u largest=%u->%u",
          static_cast<unsigned>(startFree), static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(startLargest), static_cast<unsigned>(ESP.getMaxAllocHeap()));
}

size_t sleepPngLargestBlock() { return heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT); }

size_t sleepPngDefaultFree() { return heap_caps_get_free_size(MALLOC_CAP_DEFAULT); }

bool sleepPngHeapFits() {
  return sleepPngLargestBlock() >= SLEEP_PNG_REQUIRED_CONTIGUOUS_BYTES &&
         sleepPngDefaultFree() >= SLEEP_PNG_MINIMUM_FREE_BYTES;
}

void logSleepPngPreflight(const char* stage) {
  LOG_INF("SLPMEM",
          "stage=%s free=%u largest=%u required_contiguous=%u min_total=%u row_buffer=%u default=%u/%u "
          "internal8=%u/%u remaining_rebuildable=activity_transients:none,reader_parser_epub:none,renderer_fonts_glyphs_image_cache_gray_scratch:none "
          "persistent_reading_state:retained",
          stage ? stage : "sleep_png_preflight", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()),
          static_cast<unsigned>(SLEEP_PNG_REQUIRED_CONTIGUOUS_BYTES),
          static_cast<unsigned>(SLEEP_PNG_MINIMUM_FREE_BYTES), static_cast<unsigned>(PNG_MAX_BUFFERED_PIXELS),
          static_cast<unsigned>(sleepPngDefaultFree()), static_cast<unsigned>(sleepPngLargestBlock()),
          static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
          static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)));
}

void prepareSleepPngDecode(GfxRenderer& renderer) {
  sleepPngPreflightComplete = true;
  logSleepPngPreflight("sleep_png_preflight");
  if (!sleepPngHeapFits()) {
    LOG_INF("SLPMEM", "stage=sleep_png_release_retry action=release_rebuildable_once required_contiguous=%u",
            static_cast<unsigned>(SLEEP_PNG_REQUIRED_CONTIGUOUS_BYTES));
    // The outgoing activity has already been destroyed. This single, fixed
    // pass releases the remaining safe renderer/font/image scratch owners.
    releaseSleepBoundaryCaches(renderer);
    logSleepPngPreflight("sleep_png_preflight_after_release");
  }
  sleepPngAllocationAllowed = sleepPngHeapFits();
  LOG_INF("SLPMEM", "stage=sleep_png_preflight_result allowed=%d free=%u largest=%u required_contiguous=%u",
          sleepPngAllocationAllowed ? 1 : 0, static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()),
          static_cast<unsigned>(SLEEP_PNG_REQUIRED_CONTIGUOUS_BYTES));
}

bool sleepPngDecodeAvailable(const char* path) {
  if (!sleepPngPreflightComplete || !sleepPngAllocationAllowed) {
    logSleepAsset("sleep_asset_alloc_fail", path, "sleep_png_preflight_blocked");
    return false;
  }
  if (!sleepPngHeapFits()) {
    sleepPngAllocationAllowed = false;
    logSleepPngPreflight("sleep_png_heap_became_insufficient");
    logSleepAsset("sleep_asset_alloc_fail", path, "sleep_png_heap_became_insufficient");
    return false;
  }
  return true;
}

struct SleepRenderCompletion {
  GfxRenderer& renderer;
  ~SleepRenderCompletion() {
    LOG_INF("SLP", "sleep_decode_done free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
            static_cast<unsigned>(ESP.getMaxAllocHeap()));
    EpubDiagnostics::phaseRecord("sleep_decode_done");
    LOG_INF("SLP", "sleep_refresh_begin stage=final_wait");
    renderer.waitRefreshComplete();
    LOG_INF("SLP", "sleep_refresh_complete free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
            static_cast<unsigned>(ESP.getMaxAllocHeap()));
    EpubDiagnostics::phaseRecord("sleep_refresh_complete");
    const size_t beforeFree = ESP.getFreeHeap();
    const size_t beforeLargest = ESP.getMaxAllocHeap();
    ImageBlock::releaseRenderCache();
    renderer.releaseGrayscaleStripScratch();
    LOG_INF("SLPMEM", "stage=render_temporaries_released image_cache=0 gray_scratch=0 free=%u->%u largest=%u->%u",
            static_cast<unsigned>(beforeFree), static_cast<unsigned>(ESP.getFreeHeap()),
            static_cast<unsigned>(beforeLargest), static_cast<unsigned>(ESP.getMaxAllocHeap()));
    LOG_INF("SLP", "sleep_final_cleanup free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
            static_cast<unsigned>(ESP.getMaxAllocHeap()));
    EpubDiagnostics::phaseRecord("sleep_final_cleanup");
  }
};

// A page overlay is decoded directly from PNG so transparent pixels leave the
// reader framebuffer untouched. This is deliberately separate from the normal
// PNG-to-BMP sleep path, which flattens transparency against white.
struct OverlayPngContext {
  GfxRenderer* renderer{nullptr};
  int srcWidth{0};
  int srcHeight{0};
  int dstX{0};
  int dstY{0};
  int dstWidth{0};
  int dstHeight{0};
  // PNGdec processes tRNS while decode() is running, not during open().
  // -2 means not initialized, -1 means no color-key transparency, and a
  // non-negative value is the decoder's 0x00RRGGBB/low-byte gray key.
  int32_t transparentColor{-2};
  PNG* pngObj{nullptr};
  bool* transparencyDetected{nullptr};
  GfxRenderer::RenderMode renderMode{GfxRenderer::BW};
  bool drawPixels{true};
};

void* overlayPngOpen(const char* filename, int32_t* size) {
  auto* file = new (std::nothrow) HalFile();
  if (!file) {
    overlayPngIo.openFailure = OverlayOpenFailure::Allocation;
    return nullptr;
  }
  if (!Storage.openFileForRead("SLP", filename, *file)) {
    overlayPngIo.openFailure = OverlayOpenFailure::Open;
    delete file;
    return nullptr;
  }
  *size = file->size();
  overlayPngIo.fileOpened = true;
  overlayPngIo.fileSizeKnown = true;
  overlayPngIo.fileSize = *size;
  return file;
}

void overlayPngClose(void* handle) {
  auto* file = reinterpret_cast<HalFile*>(handle);
  if (file) {
    file->close();
    delete file;
  }
}

int32_t overlayPngRead(PNGFILE* pngFile, uint8_t* buffer, int32_t length) {
  auto* file = reinterpret_cast<HalFile*>(pngFile->fHandle);
  const int32_t bytesRead = file ? file->read(buffer, length) : 0;
  overlayPngIo.lastRequestedBytes = length;
  overlayPngIo.lastReadBytes = bytesRead;
  ++overlayPngIo.readCalls;
  if (length >= 0 && bytesRead < length) ++overlayPngIo.shortReadCount;
  return bytesRead;
}

int32_t overlayPngSeek(PNGFILE* pngFile, int32_t position) {
  auto* file = reinterpret_cast<HalFile*>(pngFile->fHandle);
  const bool succeeded = file && position >= 0 && file->seek(static_cast<size_t>(position));
  overlayPngIo.lastRequestedSeekPosition = position;
  overlayPngIo.lastSeekResult = succeeded ? 1 : 0;
  ++overlayPngIo.seekCalls;
  if (!succeeded) ++overlayPngIo.seekFailureCount;
  return succeeded ? 1 : 0;
}

int overlayBytesPerPixel(int pixelType) {
  switch (pixelType) {
    case PNG_PIXEL_TRUECOLOR:
      return 3;
    case PNG_PIXEL_GRAY_ALPHA:
      return 2;
    case PNG_PIXEL_TRUECOLOR_ALPHA:
      return 4;
    default:
      return 1;
  }
}

int overlayPackedRowBytes(int width, int bitsPerSample) { return (width * bitsPerSample + 7) / 8; }

int overlayRequiredPngBufferBytes(int width, int pixelType, int bitsPerSample) {
  int pitch = width * overlayBytesPerPixel(pixelType);
  if ((pixelType == PNG_PIXEL_GRAYSCALE || pixelType == PNG_PIXEL_INDEXED) && bitsPerSample < 8) {
    pitch = overlayPackedRowBytes(width, bitsPerSample);
  }
  return (pitch + 1) * 2 + 32;
}

bool overlaySupportedBitDepth(int pixelType, int bitsPerSample) {
  if (bitsPerSample == 8) return true;
  if (bitsPerSample != 1 && bitsPerSample != 2 && bitsPerSample != 4) return false;
  return pixelType == PNG_PIXEL_GRAYSCALE || pixelType == PNG_PIXEL_INDEXED;
}

// Match the fast EPUB image quantizer's calibrated four-level thresholds.
// Transparent pixels are skipped before this function is called, so the
// current cover/page remains untouched while visible overlay pixels receive
// the same balanced gray mapping as other images.
uint8_t overlayGrayLevel(const uint8_t gray) {
  if (gray < 50) return 0;
  if (gray < 120) return 1;
  if (gray < 200) return 2;
  return 3;
}

uint8_t overlayReadPackedSample(const uint8_t* pixels, int x, int bitsPerSample) {
  if (bitsPerSample == 8) return pixels[x];
  const int bitOffset = x * bitsPerSample;
  const int shift = 8 - bitsPerSample - (bitOffset & 7);
  const uint8_t mask = static_cast<uint8_t>((1U << bitsPerSample) - 1U);
  return static_cast<uint8_t>((pixels[bitOffset >> 3] >> shift) & mask);
}

uint8_t overlayExpandSample(uint8_t sample, int bitsPerSample) {
  if (bitsPerSample == 8) return sample;
  const uint8_t maxSample = static_cast<uint8_t>((1U << bitsPerSample) - 1U);
  return static_cast<uint8_t>((sample * 255U) / maxSample);
}

bool overlayPixel(OverlayPngContext& ctx, const PNGDRAW& draw, int sourceX, uint8_t& level) {
  const uint8_t* pixels = draw.pPixels;
  uint8_t gray = 255;
  uint8_t alpha = 255;

  // tRNS is parsed just before the first scanline callback. Resolve the
  // color-key at that point so grayscale/truecolor PNGs with a transparent
  // background do not get flattened into an opaque overlay.
  if (ctx.transparentColor == -2) {
    const int pixelType = draw.iPixelType;
    ctx.transparentColor = (draw.iHasAlpha &&
                            (pixelType == PNG_PIXEL_TRUECOLOR || pixelType == PNG_PIXEL_GRAYSCALE))
                               ? static_cast<int32_t>(ctx.pngObj->getTransparentColor())
                               : -1;
  }

  switch (draw.iPixelType) {
    case PNG_PIXEL_GRAYSCALE: {
      const uint8_t sample = overlayReadPackedSample(pixels, sourceX, draw.iBpp);
      gray = overlayExpandSample(sample, draw.iBpp);
      if (ctx.transparentColor >= 0 && sample == static_cast<uint8_t>(ctx.transparentColor & 0xffU)) alpha = 0;
      break;
    }
    case PNG_PIXEL_TRUECOLOR: {
      const uint8_t* p = &pixels[sourceX * 3];
      gray = static_cast<uint8_t>((p[0] * 77U + p[1] * 150U + p[2] * 29U) >> 8);
      if (ctx.transparentColor >= 0 && ((static_cast<uint32_t>(p[0]) << 16) |
                                        (static_cast<uint32_t>(p[1]) << 8) | p[2]) ==
                                           static_cast<uint32_t>(ctx.transparentColor)) {
        alpha = 0;
      }
      break;
    }
    case PNG_PIXEL_INDEXED: {
      const uint8_t index = overlayReadPackedSample(pixels, sourceX, draw.iBpp);
      if (!draw.pPalette) return false;
      // PNGdec 1.1.6 exposes its 1024-byte ucPalette through pPalette: RGB
      // entries occupy [0, 767], and optional alpha occupies [768, 1023].
      // The sample index is uint8_t, so this offset stays in the RGB region.
      const size_t paletteOffset = static_cast<size_t>(index) * 3U;
      const uint8_t* p = draw.pPalette + paletteOffset;
      gray = static_cast<uint8_t>((p[0] * 77U + p[1] * 150U + p[2] * 29U) >> 8);
      if (draw.iHasAlpha) alpha = draw.pPalette[768 + index];
      break;
    }
    case PNG_PIXEL_GRAY_ALPHA:
      gray = pixels[sourceX * 2];
      alpha = pixels[sourceX * 2 + 1];
      break;
    case PNG_PIXEL_TRUECOLOR_ALPHA: {
      const uint8_t* p = &pixels[sourceX * 4];
      gray = static_cast<uint8_t>((p[0] * 77U + p[1] * 150U + p[2] * 29U) >> 8);
      alpha = p[3];
      break;
    }
    default:
      return false;
  }

  // Transparent pixels are never written, so the current reader page remains
  // visible. The PNG's gray value is kept as one of the X4's four levels.
  if (alpha < 255 && ctx.transparencyDetected) *ctx.transparencyDetected = true;
  if (alpha < 128) return false;
  level = overlayGrayLevel(gray);
  return true;
}

int overlayPngDraw(PNGDRAW* draw) {
  auto* ctx = reinterpret_cast<OverlayPngContext*>(draw ? draw->pUser : nullptr);
  if (!ctx || !ctx->renderer || !draw || draw->y < 0 || draw->y >= ctx->srcHeight) return 1;

  int firstDstY = (draw->y * ctx->dstHeight) / ctx->srcHeight;
  int endDstY = ((draw->y + 1) * ctx->dstHeight) / ctx->srcHeight;
  if (endDstY <= firstDstY) endDstY = firstDstY + 1;
  if (firstDstY >= ctx->dstHeight) return 1;
  endDstY = std::min(endDstY, ctx->dstHeight);

  for (int dstY = firstDstY; dstY < endDstY; ++dstY) {
    const int outputY = ctx->dstY + dstY;
    for (int dstX = 0; dstX < ctx->dstWidth; ++dstX) {
      const int sourceX = std::min(ctx->srcWidth - 1, (dstX * ctx->srcWidth) / ctx->dstWidth);
      uint8_t level = 0;
      if (!overlayPixel(*ctx, *draw, sourceX, level)) continue;
      if (!ctx->drawPixels) continue;
      const int x = ctx->dstX + dstX;
      switch (ctx->renderMode) {
        case GfxRenderer::GRAYSCALE_LSB:
          if (level == 1) ctx->renderer->drawPixel(x, outputY, false);
          break;
        case GfxRenderer::GRAYSCALE_MSB:
          if (level == 1 || level == 2) ctx->renderer->drawPixel(x, outputY, false);
          break;
        case GfxRenderer::BW:
        default:
          // Match Bitmap::drawBitmap's four-level mapping: level 3 is white;
          // the other levels are part of the black base frame.
          ctx->renderer->drawPixel(x, outputY, level >= 3 ? false : true);
          break;
      }
    }
  }
  return 1;
}

void preconditionSleepRefresh(GfxRenderer& renderer) {
  // Opaque sleep screens replace the previous activity, so first settle the
  // panel with the stronger balanced waveform. A FAST clear is differential
  // and can leave a dark reader page or menu behind the sleep artwork. HALF
  // is intentionally used instead of FULL: it is the existing e-ink-aware
  // cleanup path (including the X3 resync hook) without adding a full flash.
  renderer.setDarkMode(false);
  renderer.clearScreen();
  renderer.displayBuffer(HalDisplay::HALF_REFRESH);
  renderer.clearScreen();
}

bool runDeferredHomeGhostCleanup(GfxRenderer& renderer, const bool safeBoundary) {
  auto& refreshState = HomeSnapshotPolicy::sharedRefreshState();
  const auto decision = HomeSnapshotPolicy::chooseMaintenanceRefresh(refreshState, safeBoundary);
  if (decision.waveform != HomeSnapshotPolicy::RefreshWaveform::Full) return false;
  LOG_INF("SLEEP", "refresh_policy mode=full cause=%s boundary=sleep_screen completed_fast=%u",
          HomeSnapshotPolicy::refreshReasonName(decision.reason),
          static_cast<unsigned>(refreshState.completedFastUpdates));
  renderer.displayBuffer(HalDisplay::FULL_REFRESH, "periodic_ghost_cleanup_sleep_boundary");
  HomeSnapshotPolicy::recordRefresh(refreshState, decision, 1);
  return true;
}

void refreshOverlayBase(GfxRenderer& renderer, const bool safeBoundary) {
  // Standalone overlays are composited on top of the reader page. Refresh the
  // existing framebuffer in place; clearing it here would turn transparent
  // overlay pixels into a blank white background and hide the reader page.
  renderer.setRenderMode(GfxRenderer::BW);
  if (runDeferredHomeGhostCleanup(renderer, safeBoundary)) return;
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

void displaySleepFrame(GfxRenderer& renderer, HalDisplay::RefreshMode mode, const bool safeBoundary) {
  // Power down the analog driver after the sleep frame so gray/black pixels do
  // not slowly fade while the device is idle. Restore the user's normal value.
  renderer.setFadingFix(true);
  if (!runDeferredHomeGhostCleanup(renderer, safeBoundary)) renderer.displayBuffer(mode);
  renderer.setFadingFix(SETTINGS.fadingFix);
}

bool isFullTwoBitStatisticsCover(const std::string& path) {
  constexpr char suffix[] = "/cover-2bit.bmp";
  constexpr size_t suffixLength = sizeof(suffix) - 1;
  return path.size() >= suffixLength && path.compare(path.size() - suffixLength, suffixLength, suffix) == 0;
}

template <typename DrawFrame>
void displayStatisticsSleepFrame(GfxRenderer& renderer, bool& hasTwoBitCover, DrawFrame&& drawFrame,
                                 const bool safeBoundary) {
  // Stats screens are normally rendered once in black and white. When the
  // already-validated XTCH full cover cache is selected, redraw the complete
  // bounded layout for both grayscale planes. This follows the normal sleep
  // bitmap path and keeps the stats labels and controls present in each plane.
  renderer.setRenderMode(GfxRenderer::BW);
  if (!drawFrame(0xFF)) return;

  if (!hasTwoBitCover) {
    displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, safeBoundary);
    renderer.setRenderMode(GfxRenderer::BW);
    return;
  }

  renderer.displayGrayscaleBase(HalDisplay::HALF_REFRESH);

  renderer.clearScreen(0x00);
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
  if (!drawFrame(0x00)) {
    renderer.setRenderMode(GfxRenderer::BW);
    return;  // Keep the complete BW base visible if the cache cannot be read.
  }
  renderer.copyGrayscaleLsbBuffers();

  renderer.clearScreen(0x00);
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
  if (!drawFrame(0x00)) {
    renderer.setRenderMode(GfxRenderer::BW);
    return;
  }
  renderer.copyGrayscaleMsbBuffers();

  renderer.setFadingFix(true);
  renderer.displayGrayBuffer();
  renderer.setFadingFix(SETTINGS.fadingFix);
  renderer.setRenderMode(GfxRenderer::BW);
}

struct SleepClippingSnapshot {
  bool valid = false;
  std::string path;
  std::string text;
  std::string title;
  uint16_t page = 0;
};

struct SleepBitmapPlacement {
  int x = 0;
  int y = 0;
  float cropX = 0;
  float cropY = 0;
};

SleepBitmapPlacement getSleepBitmapPlacement(const Bitmap& bitmap, const GfxRenderer& renderer) {
  SleepBitmapPlacement placement;
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  float ratio = static_cast<float>(bitmap.getWidth()) / static_cast<float>(bitmap.getHeight());
  const float screenRatio = static_cast<float>(pageWidth) / static_cast<float>(pageHeight);
  if (ratio > screenRatio) {
    if (SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP) {
      placement.cropX = 1.0f - (screenRatio / ratio);
      ratio = (1.0f - placement.cropX) * static_cast<float>(bitmap.getWidth()) /
              static_cast<float>(bitmap.getHeight());
    }
    placement.x = 0;
    placement.y = std::round((static_cast<float>(pageHeight) - static_cast<float>(pageWidth) / ratio) / 2);
  } else {
    if (SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP) {
      placement.cropY = 1.0f - (ratio / screenRatio);
      ratio = static_cast<float>(bitmap.getWidth()) /
              ((1.0f - placement.cropY) * static_cast<float>(bitmap.getHeight()));
    }
    placement.x = std::round((static_cast<float>(pageWidth) - static_cast<float>(pageHeight) * ratio) / 2);
    placement.y = 0;
  }
  return placement;
}

bool recentBookForSleepPath(const std::string& path, RecentBook& result) {
  const auto recentBooks = RECENT_BOOKS.getBooks();
  const auto it = std::find_if(recentBooks.begin(), recentBooks.end(),
                               [&](const RecentBook& book) { return book.path == path; });
  if (it == recentBooks.end()) return false;
  result = *it;
  return true;
}

std::string sleepBookPath() {
  // When sleeping from Reader, keep the book that is actually open. From the
  // bookshelf or another activity, use the most recent book as the cover
  // source so Cover + Overlay and Clipping + Cover remain useful there too.
  if (APP_STATE.lastSleepFromReader && !APP_STATE.openEpubPath.empty()) return APP_STATE.openEpubPath;
  const auto& recent = RECENT_BOOKS.getBooks();
  return recent.empty() ? APP_STATE.openEpubPath : recent.front().path;
}

std::string sleepFilename(const std::string& path) {
  const size_t slash = path.find_last_of('/');
  return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string sleepBookCoverCachePath(const std::string& bookPath) {
  if (bookPath.empty()) return {};
  RecentBook recent;
  if (recentBookForSleepPath(bookPath, recent) && !recent.coverBmpPath.empty() &&
      Storage.exists(recent.coverBmpPath.c_str())) {
    return recent.coverBmpPath;
  }
  if (FsHelpers::hasXtcExtension(bookPath)) {
    Xtc book(bookPath, "/.crosspoint");
    return book.getCoverBmpPath();
  }
  if (FsHelpers::hasTxtExtension(bookPath)) {
    Txt book(bookPath, "/.crosspoint");
    return book.getCoverBmpPath();
  }
  if (FsHelpers::hasEpubExtension(bookPath)) {
    Epub book(bookPath, "/.crosspoint");
    return book.getCoverBmpPath(SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP);
  }
  return {};
}

bool hasCustomSleepImageFast() {
  if (!APP_STATE.favoriteSleepImagePath.empty() && Storage.exists(APP_STATE.favoriteSleepImagePath.c_str())) return true;
  if (!APP_STATE.legacySleepImageDisabled &&
      (Storage.exists("/sleep.bmp") || Storage.exists("/sleep.png"))) return true;
  auto folder = Storage.open("/.sleep");
  if (folder && folder.isDirectory()) return true;
  if (folder) folder.close();
  folder = Storage.open("/sleep");
  return folder && folder.isDirectory();
}

bool hasTransparentSleepPngFast() {
  if (!APP_STATE.favoriteSleepImagePath.empty() && FsHelpers::hasPngExtension(APP_STATE.favoriteSleepImagePath) &&
      Storage.exists(APP_STATE.favoriteSleepImagePath.c_str())) return true;
  if (Storage.exists("/sleep.png")) return true;
  auto folder = Storage.open("/.sleep");
  if (folder && folder.isDirectory()) return true;
  if (folder) folder.close();
  folder = Storage.open("/sleep");
  return folder && folder.isDirectory();
}

void drawSleepDefaultArtwork(GfxRenderer& renderer, const bool invert) {
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const int logoY = pageHeight / 2 - NOOIR_LOGO_HEIGHT / 2 - 24;
  renderer.drawImage(NooirLogo360, (pageWidth - NOOIR_LOGO_WIDTH) / 2, logoY, NOOIR_LOGO_WIDTH, NOOIR_LOGO_HEIGHT);
  renderer.drawCenteredText(SMALL_FONT_ID, pageHeight / 2 + 54, tr(STR_SLEEPING));
  if (invert) renderer.invertScreen();
}

std::string sleepDuration(const uint32_t seconds) {
  const uint32_t minutes = (seconds + 30) / 60;
  if (minutes < 60) return std::to_string(minutes) + " min";
  const uint32_t hours = minutes / 60;
  const uint32_t rest = minutes % 60;
  return rest == 0 ? std::to_string(hours) + " h" : std::to_string(hours) + " h " + std::to_string(rest) + " min";
}

const char* sleepStatusText(const BookStatus status, const uint8_t progress) {
  if (progress >= 100 || status == BookStatus::Finished) return tr(STR_FINISHED);
  if (status == BookStatus::OnHold) return tr(STR_STATS_STATUS_ON_HOLD);
  if (progress > 0 || status == BookStatus::Reading) return tr(STR_STATS_STATUS_READING);
  return tr(STR_STATS_STATUS_NEW);
}

void drawSleepMetric(const GfxRenderer& renderer, const int fontId, const int x, const int y, const int width,
                     const std::string& value, const EpdFontFamily::Style style = EpdFontFamily::BOLD) {
  const int textWidth = renderer.getTextWidth(fontId, value.c_str(), style);
  renderer.drawText(fontId, x + std::max(0, (width - textWidth) / 2), y, value.c_str(), true, style);
}

SleepClippingSnapshot loadSleepClippingSnapshot(const bool selectedBookOnly = false) {
  SleepClippingSnapshot snapshot;
  std::vector<std::string> candidates;
  const auto addCandidate = [&candidates](const std::string& path) {
    if (path.empty() || !FsHelpers::hasEpubExtension(path) ||
        std::find(candidates.begin(), candidates.end(), path) != candidates.end())
      return;
    candidates.push_back(path);
  };
  if (!APP_STATE.openEpubPath.empty()) addCandidate(APP_STATE.openEpubPath);
  if (selectedBookOnly) {
    if (candidates.empty() && !RECENT_BOOKS.getBooks().empty()) addCandidate(RECENT_BOOKS.getBooks().front().path);
  } else {
    for (const auto& recent : RECENT_BOOKS.getBooks()) addCandidate(recent.path);
  }
  if (candidates.empty()) return snapshot;

  // Start at a random recent book, then stop at the first book with saved
  // clippings. The selected clipping and its source path travel together so
  // the matching cover can be rendered underneath it.
  const size_t start = static_cast<size_t>(random(static_cast<long>(candidates.size())));
  for (size_t offset = 0; offset < candidates.size(); ++offset) {
    const std::string& path = candidates[(start + offset) % candidates.size()];
    std::vector<ClippingEntry> clippings;
    if (!ClipFile::load(path, clippings) || clippings.empty()) continue;
    const size_t selected = static_cast<size_t>(random(static_cast<long>(clippings.size())));
    const ClippingEntry& clipping = clippings[std::min(selected, clippings.size() - 1)];
    if (clipping.text.empty()) continue;

    snapshot.valid = true;
    snapshot.path = path;
    // Normalize before the cover renderer receives the clipping. This keeps
    // every later BW/grayscale pass on the same cleaned string and prevents a
    // raw replacement glyph from reaching the sleep card.
    snapshot.text = ClipFile::normalizeText(clipping.text);
    snapshot.page = clipping.page;
    RecentBook recent;
    const bool hasRecent = recentBookForSleepPath(path, recent);
    snapshot.title = hasRecent && !recent.title.empty() ? recent.title : sleepFilename(path);
    break;
  }
  return snapshot;
}

void drawSleepSevenDayChart(GfxRenderer& renderer, const StatisticsSnapshot& snapshot, const int x, const int y,
                            const int width, const int height) {
  uint32_t maximum = 0;
  for (const auto& day : snapshot.overview.week) maximum = std::max(maximum, day.seconds);
  const int gap = std::max(3, width / 70);
  const int barWidth = std::max(5, (width - gap * 6) / 7);
  const int graphHeight = std::max(20, height - 22);
  const int todayWeekday = StatisticsDate::weekdayMondayFirst(snapshot.todayDateKey);
  static constexpr const char* DAY_LABELS[] = {"M", "T", "W", "T", "F", "S", "S"};
  renderer.drawLine(x, y + graphHeight, x + width, y + graphHeight);
  for (int i = 0; i < 7; ++i) {
    const int bx = x + i * (barWidth + gap);
    const int barHeight = maximum == 0
                              ? 0
                              : std::max(2, static_cast<int>(static_cast<uint64_t>(snapshot.overview.week[i].seconds) *
                                                             static_cast<uint64_t>(graphHeight - 4) / maximum));
    if (barHeight > 0) {
      renderer.fillRectDither(bx, y + graphHeight - barHeight, barWidth, barHeight,
                              i == 6 ? Color::Black : Color::DarkGray);
    }
    const int weekday = todayWeekday < 0 ? i : (todayWeekday - 6 + i + 14) % 7;
    const int labelWidth = renderer.getTextWidth(SMALL_FONT_ID, DAY_LABELS[weekday]);
    renderer.drawText(SMALL_FONT_ID, bx + (barWidth - labelWidth) / 2, y + graphHeight + 5,
                      DAY_LABELS[weekday]);
  }
}

void drawClippingSleepCard(GfxRenderer& renderer, const std::string& text, const std::string& title,
                           const uint16_t page) {
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const int panelX = 18;
  const int panelWidth = pageWidth - panelX * 2;
  const int textWidth = panelWidth - 52;
  const int maxPanelHeight = std::max(150, pageHeight / 4);
  const int topPadding = 28;
  const int footerHeight = 38;
  const int bottomPadding = 18;
  const int maxTextHeight = maxPanelHeight - topPadding - footerHeight - bottomPadding;

  // Prefer the readable UI font, then step down once for long clippings. The
  // final wrapped line is ellipsized only when even the small font reaches the
  // one-quarter-screen limit.
  const std::string& displayText = text;
  int textFont = UI_10_FONT_ID;
  int lineHeight = renderer.getLineHeight(textFont);
  const int uiMaxLines = std::max(1, maxTextHeight / lineHeight);
  const auto uiFullLines = renderer.wrappedText(textFont, displayText.c_str(), textWidth, 64);
  if (static_cast<int>(uiFullLines.size()) > uiMaxLines) {
    textFont = SMALL_FONT_ID;
    lineHeight = renderer.getLineHeight(textFont);
  }
  const int maxLines = std::max(1, maxTextHeight / lineHeight);
  const auto lines = renderer.wrappedText(textFont, displayText.c_str(), textWidth, maxLines);
  const int panelHeight = std::min(maxPanelHeight,
                                   topPadding + static_cast<int>(lines.size()) * lineHeight + footerHeight + bottomPadding);
  const int panelY = pageHeight - panelHeight - 20;

  // A quiet quote card keeps the clipping itself as the focus. Its height now
  // follows the content instead of leaving a large empty block for short text.
  renderer.fillRoundedRect(panelX, panelY, panelWidth, panelHeight, 12, Color::White);
  renderer.drawRoundedRect(panelX, panelY, panelWidth, panelHeight, 2, 12, true);
  renderer.drawRoundedRect(panelX + 8, panelY + 8, panelWidth - 16, panelHeight - 16, 1, 8, true);
  renderer.drawLine(panelX + 18, panelY + 26, panelX + 18, panelY + panelHeight - 28);

  const int textX = panelX + 34;
  const int textY = panelY + topPadding;
  for (size_t i = 0; i < lines.size(); ++i) {
    renderer.drawText(textFont, textX, textY + static_cast<int>(i) * lineHeight, lines[i].c_str());
  }

  const int footerY = panelY + panelHeight - 42;
  renderer.drawLine(panelX + 18, footerY - 10, panelX + panelWidth - 18, footerY - 10);
  const std::string& displayTitle = title;
  const std::string attribution = renderer.truncatedText(
      SMALL_FONT_ID,
      ("- " + displayTitle + ", page " + std::to_string(static_cast<unsigned>(page) + 1)).c_str(), textWidth);
  renderer.drawText(SMALL_FONT_ID, textX, footerY, attribution.c_str(), true, EpdFontFamily::BOLD);
}

void drawSleepBookProgressCard(GfxRenderer& renderer, const std::string& title, const uint8_t progress,
                               const uint32_t readingSeconds, const uint16_t sessions) {
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const int panelX = std::max(12, pageWidth / 30);
  const int panelWidth = pageWidth - panelX * 2;
  const int panelHeight = std::max(116, std::min(136, pageHeight / 5));
  const int panelY = pageHeight - panelHeight - 16;
  const int contentX = panelX + 12;
  const int contentWidth = panelWidth - 24;

  renderer.fillRoundedRect(panelX, panelY, panelWidth, panelHeight, 10, Color::White);
  renderer.drawRoundedRect(panelX, panelY, panelWidth, panelHeight, 2, 10, true);
  const std::string displayTitle = renderer.truncatedText(UI_12_FONT_ID, title.c_str(), contentWidth);
  renderer.drawText(UI_12_FONT_ID, contentX, panelY + 10, displayTitle.c_str(), true, EpdFontFamily::BOLD);

  const uint8_t safeProgress = std::min<uint8_t>(progress, 100);
  const std::string progressText = std::to_string(safeProgress) + "%";
  renderer.drawText(UI_10_FONT_ID, contentX, panelY + 36, progressText.c_str(), true, EpdFontFamily::BOLD);

  const std::string readingText = sleepDuration(readingSeconds) + "  ·  " + std::to_string(sessions) + " " +
                                  tr(STR_SESSION_PLURAL);
  const std::string displayReadingText = renderer.truncatedText(SMALL_FONT_ID, readingText.c_str(), contentWidth);
  renderer.drawText(SMALL_FONT_ID, contentX, panelY + 58, displayReadingText.c_str());

  const int barY = panelY + panelHeight - 28;
  const int barWidth = contentWidth;
  renderer.drawRect(contentX, barY, barWidth, 12);
  if (safeProgress > 0) renderer.fillRect(contentX + 2, barY + 2, (barWidth - 4) * safeProgress / 100, 8);
}

}  // namespace

void SleepActivity::onEnter() {
  if (preview) {
    Activity::onEnter();
    previewPreviousDarkMode = renderer.isDarkMode();
    ignoreInitialConfirm = mappedInput.isPressed(MappedInputManager::Button::Confirm) ||
                           mappedInput.wasReleased(MappedInputManager::Button::Confirm);
    previewRandomSequence = {APP_STATE.randomSleepShuffleRemainingMask, APP_STATE.randomSleepShufflePoolMask,
                             APP_STATE.randomSleepSequenceState};
    const auto order = SETTINGS.randomSleepOrder == CrossPointSettings::RANDOM_SLEEP_ORDER_RANDOM
                           ? RandomSleepPool::Order::Random
                           : RandomSleepPool::Order::Shuffle;
    effectiveSleepScreen = previewMode == CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM
                               ? RandomSleepPool::choose(SETTINGS.randomSleepModeMask, order, previewRandomSequence,
                                                        static_cast<uint32_t>(millis()) ^ 0xA511E9B3u)
                               : previewMode;
    if (effectiveSleepScreen >= CrossPointSettings::SLEEP_SCREEN_MODE_COUNT ||
        effectiveSleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM) {
      effectiveSleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::DARK;
    }
    sleepAssetLogCount = 0;
    sleepPngPreflightComplete = false;
    sleepPngAllocationAllowed = false;
    currentBackgroundPreserved = false;
    prepareSleepPngDecode(renderer);
    renderPreviewScreen();
    return;
  }

#if NOOIR_HEAP_LIFETIME_TRACE
  heap_lifetime_trace::setContext(heap_lifetime_trace::CallerId::SleepCleanup);
  heap_lifetime_trace::checkpoint("sleep_activity_enter");
#endif
#if FREEINK_CAP_BLE_HID_HOST
  const bool bleWasRunning = BleHid.isRunning();
  const bool bleWasConnecting = BleHid.isConnecting();
  bleinput::clearReaderBleReturnPending();
  bleinput::clearReAdmissionPending();
  bleinput::stop();
  // Clear again after end() so an old Reader return/admission intent cannot
  // remain armed across the sleep boundary.
  bleinput::clearReaderBleReturnPending();
  bleinput::clearReAdmissionPending();
  LOG_INF("SLEEP", "ble_quiesced running=%d->%d connecting=%d->%d reader_return=%d readmission=%d",
          bleWasRunning ? 1 : 0, BleHid.isRunning() ? 1 : 0, bleWasConnecting ? 1 : 0,
          BleHid.isConnecting() ? 1 : 0, bleinput::readerBleReturnPending() ? 1 : 0,
          bleinput::reAdmissionPending() ? 1 : 0);
#endif
  // The outgoing activity has already performed owner-specific teardown
  // (including Web/DNS/mDNS/socket shutdown). This idempotent boundary check
  // catches any residual station/AP radio state before sleep memory reclaim.
  const int wifiModeBeforeSleep = static_cast<int>(WiFi.getMode());
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.scanDelete();
    WiFi.disconnect(false, false);
#if defined(SIMULATOR)
    WiFi.mode(WIFI_MODE_NULL);
    const bool wifiStopped = WiFi.getMode() == WIFI_MODE_NULL;
#else
    const bool wifiStopped = WiFi.mode(WIFI_MODE_NULL);
#endif
    LOG_INF("SLEEP", "wifi_quiesced result=%d mode=%d previous_mode=%d free=%u largest=%u",
            wifiStopped ? 1 : 0, static_cast<int>(WiFi.getMode()), wifiModeBeforeSleep,
            static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  } else {
    LOG_INF("SLEEP", "wifi_quiesced already_off mode=%d previous_mode=%d", static_cast<int>(WiFi.getMode()),
            wifiModeBeforeSleep);
  }
  EpubDiagnostics::Scope diagnostics("sleep_render_start", "sleep_render_end");
  Activity::onEnter();
  effectiveSleepScreen = SETTINGS.sleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM
                             ? APP_STATE.activeSleepScreenMode
                             : SETTINGS.sleepScreen;
  if (effectiveSleepScreen >= CrossPointSettings::SLEEP_SCREEN_MODE_COUNT ||
      effectiveSleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM) {
    effectiveSleepScreen = CrossPointSettings::SLEEP_SCREEN_MODE::DARK;
  }
  sleepAssetLogCount = 0;
  sleepPngPreflightComplete = false;
  sleepPngAllocationAllowed = false;
  SleepRenderCompletion completion{renderer};
  // Sleep is a hard heap-recovery boundary. Reader::onExit performs its own
  // ordered teardown, but sleep can also be entered from RecentBooks, Settings,
  // or other screens; release only rebuildable renderer/font owners here,
  // before PNGdec requests its large contiguous decoder object.
  releaseSleepBoundaryCaches(renderer);
  prepareSleepPngDecode(renderer);
  LOG_INF("SLP", "sleep_asset_selected mode=%u configured=%u free=%u largest=%u",
          static_cast<unsigned>(effectiveSleepScreen), static_cast<unsigned>(SETTINGS.sleepScreen),
          static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  EpubDiagnostics::phaseRecord("sleep_asset_selected", static_cast<int>(effectiveSleepScreen));

  const bool renderQuickResume =
      effectiveSleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::QUICK_RESUME ||
      (fromTimeout &&
       SETTINGS.quickResumeSleepScreen == CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_AFTER_TIMEOUT);

  // Give immediate feedback before any cover/PNG work starts. Standalone
  // Overlay keeps the current reader/home page as its background, so preserve
  // and restore that framebuffer around the popup; the final sleep frame then
  // replaces the popup instead of leaving it underneath the artwork. Quick
  // Resume needs the same treatment because it intentionally keeps the page.
  const bool flexibleMayUseCurrentPage =
      effectiveSleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::FLEXIBLE_COMPOSITE &&
      (SETTINGS.sleepBackgroundElement == static_cast<uint8_t>(SleepComposerElement::CurrentPage) ||
       SETTINGS.sleepBackgroundElement == static_cast<uint8_t>(SleepComposerElement::Random) ||
       SETTINGS.sleepOverlayAElement == static_cast<uint8_t>(SleepComposerElement::CurrentPage) ||
       SETTINGS.sleepOverlayAElement == static_cast<uint8_t>(SleepComposerElement::Random) ||
       SETTINGS.sleepOverlayBElement == static_cast<uint8_t>(SleepComposerElement::CurrentPage) ||
       SETTINGS.sleepOverlayBElement == static_cast<uint8_t>(SleepComposerElement::Random));
  const bool shouldPreserveCurrentBackground =
      renderQuickResume || effectiveSleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY ||
      (flexibleMayUseCurrentPage && APP_STATE.lastSleepFromReader);
  currentBackgroundPreserved = shouldPreserveCurrentBackground && renderer.hasFrameBuffer() &&
                               renderer.storeBwBuffer();
  const auto previousOrientation = renderer.getOrientation();
  if (APP_STATE.lastSleepFromReader) {
    ReaderUtils::applyOrientation(renderer, SETTINGS.orientation);
    GUI.drawPopup(renderer, tr(STR_ENTERING_SLEEP));
    renderer.setOrientation(renderQuickResume ? previousOrientation : GfxRenderer::Orientation::Portrait);
  } else {
    GUI.drawPopup(renderer, tr(STR_ENTERING_SLEEP));
  }
  if (currentBackgroundPreserved) renderer.restoreBwBuffer();

  int bleRunning = 0;
  int bleConnected = 0;
  int bleConnecting = 0;
#if FREEINK_CAP_BLE_HID_HOST
  bleRunning = BleHid.isRunning() ? 1 : 0;
  bleConnected = BleHid.isConnected() ? 1 : 0;
  bleConnecting = BleHid.isConnecting() ? 1 : 0;
#endif
  LOG_INF("SLEEP", "sleep_final_ready mode=%u order=%s free=%u largest=%u ble=%d ble_connected=%d ble_connecting=%d "
                    "wifi_on=%d wifi_mode=%d outgoing_activity_exit=complete ui_font_assets_resident=%d "
                    "sleep_boundary_reclaim=complete image_cache_released=1 gray_scratch_released=1",
          static_cast<unsigned>(effectiveSleepScreen),
          SETTINGS.randomSleepOrder == CrossPointSettings::RANDOM_SLEEP_ORDER_RANDOM ? "random" : "shuffle",
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()), bleRunning,
          bleConnected, bleConnecting, WiFi.getMode() != WIFI_MODE_NULL ? 1 : 0, static_cast<int>(WiFi.getMode()),
          sdFontSystem.interfaceFontResident() ? 1 : 0);

  renderSelectedSleepScreen();
}

void SleepActivity::onExit() {
  if (preview) {
    renderer.waitRefreshComplete();
    renderer.setRenderMode(GfxRenderer::BW);
    renderer.setDarkMode(previewPreviousDarkMode);
    renderer.setFadingFix(SETTINGS.fadingFix);
    renderer.releaseGrayscaleStripScratch();
    ImageBlock::releaseRenderCache();
    previewRandomSequence = {};
    sleepPngPreflightComplete = false;
    sleepPngAllocationAllowed = false;
    currentBackgroundPreserved = false;
  }
  Activity::onExit();
}

void SleepActivity::loop() {
  if (!preview) return;

  if (ignoreInitialConfirm) {
    if (!mappedInput.isPressed(MappedInputManager::Button::Confirm) &&
        !mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
      ignoreInitialConfirm = false;
    }
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finish();
    return;
  }

  if (!mappedInput.wasReleased(MappedInputManager::Button::Confirm) &&
      !mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    return;
  }

  if (previewMode == CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM) {
    const auto order = SETTINGS.randomSleepOrder == CrossPointSettings::RANDOM_SLEEP_ORDER_RANDOM
                           ? RandomSleepPool::Order::Random
                           : RandomSleepPool::Order::Shuffle;
    effectiveSleepScreen = RandomSleepPool::choose(SETTINGS.randomSleepModeMask, order, previewRandomSequence,
                                                    static_cast<uint32_t>(millis()) ^ 0xA511E9B3u);
  } else if (previewMode != CrossPointSettings::SLEEP_SCREEN_MODE::FLEXIBLE_COMPOSITE ||
             !sleepComposerHasRandomElement(SETTINGS.sleepBackgroundElement, SETTINGS.sleepOverlayAElement,
                                            SETTINGS.sleepOverlayBElement)) {
    return;
  }

  RenderLock lock;
  renderPreviewScreen();
}

void SleepActivity::renderPreviewScreen() {
  sleepAssetLogCount = 0;
  currentBackgroundPreserved = false;
  renderer.setDarkMode(false);
  renderer.setRenderMode(GfxRenderer::BW);
  renderer.setFadingFix(SETTINGS.fadingFix);
  // Opaque modes retain their regular sleep precondition refresh. Starting
  // from a clean framebuffer gives overlay and quick-resume previews a neutral
  // background instead of leaving the Settings screen underneath.
  renderer.clearScreen();
  SleepRenderCompletion completion{renderer};
  renderSelectedSleepScreen();
}

void SleepActivity::drawPreviewControls() const {
  if (!preview) return;
  const bool canAdvance = previewMode == CrossPointSettings::SLEEP_SCREEN_MODE::RANDOM ||
                          (previewMode == CrossPointSettings::SLEEP_SCREEN_MODE::FLEXIBLE_COMPOSITE &&
                           sleepComposerHasRandomElement(SETTINGS.sleepBackgroundElement,
                                                         SETTINGS.sleepOverlayAElement,
                                                         SETTINGS.sleepOverlayBElement));
  const char* advanceLabel = canAdvance ? tr(STR_NEXT_PAGE) : "";
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), advanceLabel, "", advanceLabel);
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
}

void SleepActivity::renderSelectedSleepScreen() const {
  const bool renderQuickResume =
      effectiveSleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::QUICK_RESUME ||
      (!preview && fromTimeout &&
       SETTINGS.quickResumeSleepScreen == CrossPointSettings::QUICK_RESUME_SLEEP_SCREEN::QUICK_RESUME_AFTER_TIMEOUT);
  if (renderQuickResume) return renderLastScreenSleepScreen();

  // Overlay mode intentionally keeps the framebuffer intact so transparent
  // PNG pixels leave the existing background visible.
  if (effectiveSleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY && renderOverlaySleepScreen()) return;
  if (effectiveSleepScreen == CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY) {
    logSleepAsset("sleep_fallback_selected", "default_sleep_screen", "overlay_candidates_failed");
  }

  switch (effectiveSleepScreen) {
    case CrossPointSettings::SLEEP_SCREEN_MODE::BLANK: return renderBlankSleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::CUSTOM: return renderCustomSleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::COVER: return renderCoverSleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_PROGRESS: return renderCoverSleepScreen({}, {}, {}, {}, 0, true);
    case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_CUSTOM:
      if (APP_STATE.lastSleepFromReader) return renderCoverSleepScreen();
      return renderCustomSleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::COVER_OVERLAY: return renderCoverOverlaySleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::OVERLAY: return renderDefaultSleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::READING_STATS_SLEEP: return renderReadingStatsSleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::MINIMAL_STATS: return renderMinimalStatsSleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::CLIPPING_COVER: return renderClippingCoverSleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::TODO_LIST: return renderToDoSleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::READING_CALENDAR_SLEEP: return renderReadingCalendarSleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::READING_SUMMARY_SLEEP: return renderReadingSummarySleepScreen();
    case CrossPointSettings::SLEEP_SCREEN_MODE::FLEXIBLE_COMPOSITE: return renderFlexibleSleepScreen();
    default: return renderDefaultSleepScreen();
  }
}

void SleepActivity::renderCustomSleepScreen() const {
  if (!renderCustomSleepScreenAt(nullptr, nullptr)) renderDefaultSleepScreen();
}

bool SleepActivity::renderCustomSleepScreenAt(const SleepComposerRect* bounds, std::string* selectedPath) const {
  if (bounds && selectedPath && !selectedPath->empty()) {
    return drawCustomImageInBounds(*selectedPath, *bounds, selectedPath);
  }
  const auto renderImage = [this, bounds, selectedPath](const std::string& path) {
    if (!bounds) return renderCustomImage(path);
    std::string reusable = path;
    if (!drawCustomImageInBounds(path, *bounds, &reusable)) return false;
    if (selectedPath) *selectedPath = std::move(reusable);
    return true;
  };
  // A pinned image is checked before scanning the sleep directory. This keeps
  // the common favorite path fast and avoids decoding every candidate just to
  // decide what to show. The BMP cache is generated by the image viewer, so
  // PNG/JPG favorites do not add decode work on each sleep transition.
  if (!APP_STATE.favoriteSleepImagePath.empty() &&
      Storage.exists(APP_STATE.favoriteSleepImagePath.c_str()) &&
      !APP_STATE.favoriteSleepImageBmpPath.empty() &&
      Storage.exists(APP_STATE.favoriteSleepImageBmpPath.c_str()) &&
      renderImage(APP_STATE.favoriteSleepImageBmpPath)) {
    LOG_DBG("SLP", "Rendering favorite sleep image: %s", APP_STATE.favoriteSleepImagePath.c_str());
    return true;
  }
  // Support state files created by an earlier path-only implementation and
  // direct BMP/PNG favorites. Unsupported or missing favorites fall through
  // to the normal random/default selection without blocking sleep.
  if (!APP_STATE.favoriteSleepImagePath.empty() &&
      (FsHelpers::hasBmpExtension(APP_STATE.favoriteSleepImagePath) ||
       FsHelpers::hasPngExtension(APP_STATE.favoriteSleepImagePath)) &&
      Storage.exists(APP_STATE.favoriteSleepImagePath.c_str()) &&
      renderImage(APP_STATE.favoriteSleepImagePath)) {
    LOG_DBG("SLP", "Rendering favorite sleep image: %s", APP_STATE.favoriteSleepImagePath.c_str());
    return true;
  }

  // Migrate the old firmware behavior without deleting the user's file. An
  // existing /sleep.bmp remains the fixed image until the user chooses Clear
  // Favorite; after that action legacySleepImageDisabled makes random mode
  // take precedence even though the old file is still recoverable on SD.
  if (!APP_STATE.legacySleepImageDisabled) {
    if (Storage.exists("/sleep.bmp") && renderImage("/sleep.bmp")) {
      LOG_DBG("SLP", "Rendering legacy fixed sleep image: /sleep.bmp");
      return true;
    }
    if (Storage.exists("/sleep.png") && renderImage("/sleep.png")) {
      LOG_DBG("SLP", "Rendering legacy fixed sleep image: /sleep.png");
      return true;
    }
  }

  // Check if we have a /.sleep (preferred) or /sleep directory. Some devices
  // always have an empty /.sleep directory, so only prefer it when it actually
  // contains an image; otherwise fall through to /sleep.
  const char* sleepDir = nullptr;
  std::vector<std::string> files;
  auto collectImages = [](HalFile& folder, std::vector<std::string>& output) {
    char name[500];
    for (auto dirFile = folder.openNextFile(); dirFile; dirFile = folder.openNextFile()) {
      if (dirFile.isDirectory()) {
        dirFile.close();
        continue;
      }
      dirFile.getName(name, sizeof(name));
      const std::string filename(name);
      if (filename.empty() || filename[0] == '.') {
        dirFile.close();
        continue;
      }
      const bool isBmp = FsHelpers::hasBmpExtension(filename);
      const bool isPng = FsHelpers::hasPngExtension(filename);
      if (!isBmp && !isPng) {
        dirFile.close();
        continue;
      }
      if (isBmp) {
        Bitmap bitmap(dirFile);
        if (bitmap.parseHeaders() != BmpReaderError::Ok) {
          dirFile.close();
          continue;
        }
      }
      output.emplace_back(filename);
      dirFile.close();
    }
  };

  auto dir = Storage.open("/.sleep");
  if (dir && dir.isDirectory()) {
    sleepDir = "/.sleep";
    collectImages(dir, files);
  }
  if (files.empty()) {
    if (dir) dir.close();
    dir = Storage.open("/sleep");
    if (dir && dir.isDirectory()) {
      sleepDir = "/sleep";
      collectImages(dir, files);
    }
  }

  if (sleepDir) {
    const auto numFiles = files.size();
    if (numFiles > 0) {
      // Try a random starting point, then fall through the remaining files if
      // a damaged/unsupported image is encountered. One bad PNG must not make
      // every Custom sleep screen fall back to the default logo.
      const uint16_t fileCount = static_cast<uint16_t>(std::min(numFiles, static_cast<size_t>(UINT16_MAX)));
      const uint8_t window =
          static_cast<uint8_t>(std::min(static_cast<size_t>(APP_STATE.recentSleepFill), numFiles - 1));
      const uint16_t randomStart = static_cast<uint16_t>(random(fileCount));
      for (uint8_t pass = 0; pass < 2; ++pass) {
        for (uint16_t attempt = 0; attempt < fileCount; ++attempt) {
          const uint16_t randomFileIndex = static_cast<uint16_t>((randomStart + attempt) % fileCount);
          if (pass == 0 && APP_STATE.isRecentSleep(randomFileIndex, window)) continue;
          const auto filename = std::string(sleepDir) + "/" + files[randomFileIndex];
          LOG_DBG("SLP", "Trying custom sleep image: %s", filename.c_str());
          if (renderImage(filename)) {
            if (!preview) {
              APP_STATE.pushRecentSleep(randomFileIndex);
              APP_STATE.saveToFile();
            }
            if (dir) dir.close();
            return true;
          }
        }
      }
    }
  }
  if (dir) dir.close();

  // Legacy fixed custom images remain supported, but are intentionally tried
  // after the folder pool so clearing a favorite returns to random images for
  // existing installations that still have an old /sleep.bmp.
  if (!APP_STATE.legacySleepImageDisabled &&
      (renderImage("/sleep.bmp") || renderImage("/sleep.png"))) {
    return true;
  }
  return false;
}

bool SleepActivity::renderCustomImage(const std::string& path) const {
  HalFile imageFile;
  if (!Storage.openFileForRead("SLP", path, imageFile)) return false;

  if (FsHelpers::hasBmpExtension(path)) {
    Bitmap bitmap(imageFile, true);
    if (bitmap.parseHeaders() != BmpReaderError::Ok) {
      LOG_DBG("SLP", "Invalid BMP sleep image: %s", path.c_str());
      return false;
    }
    LOG_DBG("SLP", "Loading BMP: %s", path.c_str());
    renderBitmapSleepScreen(bitmap);
    return true;
  }

  if (!FsHelpers::hasPngExtension(path)) return false;

  // Decode to an SD-backed BMP rather than a full in-memory image. The PNG
  // converter holds scanlines only, which is safe on the X4's 380 KB RAM.
  constexpr const char* PNG_CACHE_PATH = "/.crosspoint/.sleep-image.bmp";
  Storage.mkdir("/.crosspoint");
  HalFile bmpOut;
  if (!Storage.openFileForWrite("SLP", PNG_CACHE_PATH, bmpOut)) return false;

  const bool crop = SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP;
  // Keep an 8-bit grayscale intermediate for custom sleep PNGs. The X4's
  // grayscale waveform performs the final four-level conversion; reducing to
  // 2-bit here makes photographs and soft artwork look unnecessarily harsh.
  const bool converted = PngToBmpConverter::pngFileTo8BitBmpStream(imageFile, bmpOut, crop);
  // Both handles must be closed before reopening the generated BMP.
  imageFile.close();
  bmpOut.close();
  if (!converted) {
    LOG_ERR("SLP", "Failed to decode PNG sleep image: %s", path.c_str());
    Storage.remove(PNG_CACHE_PATH);
    return false;
  }

  HalFile cachedBmp;
  if (!Storage.openFileForRead("SLP", PNG_CACHE_PATH, cachedBmp)) return false;
  Bitmap bitmap(cachedBmp, true);
  if (bitmap.parseHeaders() != BmpReaderError::Ok) {
    LOG_ERR("SLP", "Invalid converted sleep image: %s", path.c_str());
    cachedBmp.close();
    Storage.remove(PNG_CACHE_PATH);
    return false;
  }
  LOG_DBG("SLP", "Loading PNG: %s", path.c_str());
  renderBitmapSleepScreen(bitmap);
  return true;
}

bool SleepActivity::drawCustomImageInBounds(const std::string& path, const SleepComposerRect& bounds,
                                            std::string* reusablePath) const {
  if (bounds.width <= 0 || bounds.height <= 0) return false;
  const auto drawBitmap = [this, &bounds](Bitmap& bitmap) {
    if (bitmap.parseHeaders() != BmpReaderError::Ok || bitmap.getWidth() <= 0 || bitmap.getHeight() <= 0) return false;
    const bool fullFrame = bounds.x == 0 && bounds.y == 0 && bounds.width == renderer.getScreenWidth() &&
                           bounds.height == renderer.getScreenHeight();
    if (fullFrame && SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP) {
      const auto placement = getSleepBitmapPlacement(bitmap, renderer);
      renderer.drawBitmap(bitmap, placement.x, placement.y, bounds.width, bounds.height, placement.cropX,
                          placement.cropY, true);
      return true;
    }
    const SleepComposerRect fit = sleepComposerFitRect(bitmap.getWidth(), bitmap.getHeight(), bounds);
    if (fit.width <= 0 || fit.height <= 0) return false;
    renderer.drawBitmap(bitmap, fit.x, fit.y, fit.width, fit.height, 0, 0, true);
    return true;
  };

  HalFile imageFile;
  if (!Storage.openFileForRead("SLP", path, imageFile)) return false;
  if (FsHelpers::hasBmpExtension(path)) {
    Bitmap bitmap(imageFile, true);
    if (!drawBitmap(bitmap)) return false;
    if (reusablePath) *reusablePath = path;
    return true;
  }
  if (!FsHelpers::hasPngExtension(path)) return false;

  constexpr const char* PNG_CACHE_PATH = "/.crosspoint/.sleep-image.bmp";
  Storage.mkdir("/.crosspoint");
  HalFile bmpOut;
  if (!Storage.openFileForWrite("SLP", PNG_CACHE_PATH, bmpOut)) return false;
  const bool fullFrame = bounds.x == 0 && bounds.y == 0 && bounds.width == renderer.getScreenWidth() &&
                         bounds.height == renderer.getScreenHeight();
  const bool crop = fullFrame && SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP;
  const bool converted = PngToBmpConverter::pngFileTo8BitBmpStream(imageFile, bmpOut, crop);
  imageFile.close();
  bmpOut.close();
  if (!converted) {
    Storage.remove(PNG_CACHE_PATH);
    logSleepAsset("sleep_asset_invalid", path.c_str(), "composer_png_conversion");
    return false;
  }
  HalFile cachedBmp;
  if (!Storage.openFileForRead("SLP", PNG_CACHE_PATH, cachedBmp)) return false;
  Bitmap bitmap(cachedBmp, true);
  if (!drawBitmap(bitmap)) {
    cachedBmp.close();
    Storage.remove(PNG_CACHE_PATH);
    return false;
  }
  if (reusablePath) *reusablePath = PNG_CACHE_PATH;
  return true;
}

bool SleepActivity::drawSleepBookCoverInBounds(const std::string& coverPath, const SleepComposerRect& bounds,
                                               const bool fullFrame) const {
  if (coverPath.empty() || bounds.width <= 0 || bounds.height <= 0) return false;
  HalFile file;
  if (!Storage.openFileForRead("SLP", coverPath, file)) return false;
  Bitmap bitmap(file);
  if (bitmap.parseHeaders() != BmpReaderError::Ok || bitmap.getWidth() <= 0 || bitmap.getHeight() <= 0) return false;
  if (fullFrame && SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP) {
    const auto placement = getSleepBitmapPlacement(bitmap, renderer);
    renderer.drawBitmap(bitmap, placement.x, placement.y, bounds.width, bounds.height, placement.cropX,
                        placement.cropY, true);
  } else {
    const SleepComposerRect fit = sleepComposerFitRect(bitmap.getWidth(), bitmap.getHeight(), bounds);
    if (fit.width <= 0 || fit.height <= 0) return false;
    renderer.drawBitmap(bitmap, fit.x, fit.y, fit.width, fit.height, 0, 0, true);
  }
  return true;
}

bool SleepActivity::renderOverlaySleepScreen() const {
  // Prefer artwork in the sleep folders. The root /sleep.png file is often
  // the stock Nooir sleep image, so it must not win over user artwork merely
  // because it happened to be selected by the random picker.
  // A favorite PNG is eligible for overlay mode, but only after the decoder
  // confirms that it actually contains transparency. Opaque favorites are
  // skipped so they cannot hide the reader page/cover; the random transparent
  // pool remains the fallback.
  if (!sleepPngDecodeAvailable("overlay_candidates")) return false;
  if (!APP_STATE.favoriteSleepImagePath.empty() &&
      FsHelpers::hasPngExtension(APP_STATE.favoriteSleepImagePath) &&
      Storage.exists(APP_STATE.favoriteSleepImagePath.c_str())) {
    logSleepAsset("sleep_asset_candidate", APP_STATE.favoriteSleepImagePath.c_str(), "favorite");
    bool hasTransparency = false;
    if (renderOverlayPngPass(APP_STATE.favoriteSleepImagePath, GfxRenderer::BW, &hasTransparency, false) &&
        hasTransparency) {
      refreshOverlayBase(renderer, !preview);
      if (renderOverlayPng(APP_STATE.favoriteSleepImagePath, false)) {
        logSleepAsset("sleep_asset_selected", APP_STATE.favoriteSleepImagePath.c_str(), "favorite_overlay");
        LOG_DBG("SLP", "Rendering favorite page overlay: %s", APP_STATE.favoriteSleepImagePath.c_str());
        return true;
      }
      logSleepAsset("sleep_asset_render_fail", APP_STATE.favoriteSleepImagePath.c_str(), "favorite_overlay");
    } else {
      logSleepAsset("sleep_asset_invalid", APP_STATE.favoriteSleepImagePath.c_str(), "not_transparent_overlay");
      LOG_DBG("SLP", "Favorite sleep image is not a transparent overlay: %s",
              APP_STATE.favoriteSleepImagePath.c_str());
    }
  }

  if (!sleepPngDecodeAvailable("overlay_candidates")) return false;

  const auto candidates = findOverlayPngCandidates();
  if (candidates.empty()) {
    LOG_DBG("SLP", "No dedicated page overlay PNG found");
    return false;
  }

  std::vector<std::string> folderCandidates;
  std::vector<std::string> fallbackCandidates;
  for (const auto& path : candidates) {
    const bool inSleepFolder = path.rfind("/.sleep/", 0) == 0 || path.rfind("/sleep/", 0) == 0;
    if (inSleepFolder) {
      folderCandidates.emplace_back(path);
    } else {
      fallbackCandidates.emplace_back(path);
    }
  }

  // Try the preferred folder pool first, then explicit/root fallback files.
  // Starting at a random point keeps the sleep image varied without allowing
  // one bad or opaque file to hide all of the valid artwork behind it.
  auto tryCandidates = [&](const std::vector<std::string>& pool) {
    if (pool.empty()) return false;
    const size_t start = static_cast<size_t>(random(static_cast<long>(pool.size())));
    for (size_t offset = 0; offset < pool.size(); ++offset) {
      const auto& path = pool[(start + offset) % pool.size()];
      if (!sleepPngDecodeAvailable(path.c_str())) break;
      logSleepAsset("sleep_asset_candidate", path.c_str(), "overlay_pool");
      bool hasTransparency = false;
      const bool probed = renderOverlayPngPass(path, GfxRenderer::BW, &hasTransparency, false);
      if (!probed) {
        logSleepAsset("sleep_asset_render_fail", path.c_str(), "probe_pass");
        continue;
      }
      if (!hasTransparency) {
        logSleepAsset("sleep_asset_invalid", path.c_str(), "opaque_no_alpha");
        LOG_DBG("SLP", "Skipping opaque page overlay PNG: %s", path.c_str());
        continue;
      }
      refreshOverlayBase(renderer, !preview);
      LOG_DBG("SLP", "Trying transparent page overlay PNG: %s", path.c_str());
      if (renderOverlayPng(path, false)) {
        logSleepAsset("sleep_asset_selected", path.c_str(), "transparent_overlay");
        LOG_DBG("SLP", "Rendering page overlay: %s", path.c_str());
        return true;
      }
      logSleepAsset("sleep_asset_render_fail", path.c_str(), "final_overlay_pass");
      LOG_ERR("SLP", "Skipping failed page overlay PNG: %s", path.c_str());
    }
    return false;
  };

  if (tryCandidates(folderCandidates) || tryCandidates(fallbackCandidates)) return true;

  logSleepAsset("sleep_fallback_selected", "default_sleep_screen", "all_overlay_candidates_failed");
  LOG_ERR("SLP", "All page overlay PNG candidates failed; using default sleep screen");
  return false;
}

std::vector<std::string> SleepActivity::findOverlayPngCandidates() const {
  // Page Overlay shares the same artwork pool as Custom Sleep. This is
  // intentionally a random PNG from the sleep folder, rather than requiring
  // users to rename one file to overlay.png.
  std::vector<std::string> sleepPngs;
  const char* directories[] = {"/.sleep", "/sleep"};
  for (const char* directory : directories) {
    auto folder = Storage.open(directory);
    if (!folder || !folder.isDirectory()) continue;
    char name[500];
    for (auto file = folder.openNextFile(); file; file = folder.openNextFile()) {
      if (!file.isDirectory()) {
        file.getName(name, sizeof(name));
        std::string filename(name);
        if (!filename.empty() && filename[0] != '.' && FsHelpers::hasPngExtension(filename))
          sleepPngs.emplace_back(std::string(directory) + "/" + filename);
      }
      file.close();
    }
    folder.close();
  }

  // Keep the explicit/root forms as a fallback for installations that use a
  // single overlay outside the random sleep-image folders.
  const char* candidates[] = {"/sleep-overlay.png", "/.sleep/overlay.png", "/sleep/overlay.png",
                              "/sleep.png"};
  for (const char* candidate : candidates) {
    if (Storage.exists(candidate) && std::find(sleepPngs.begin(), sleepPngs.end(), candidate) == sleepPngs.end())
      sleepPngs.emplace_back(candidate);
  }
  return sleepPngs;
}

std::string SleepActivity::findOverlayPngPath() const {
  // Prefer a pinned transparent-capable PNG for cover + overlay. The cover
  // overlay renderer still validates transparency and falls back to the
  // random pool if this image is opaque or malformed.
  if (!APP_STATE.favoriteSleepImagePath.empty() &&
      FsHelpers::hasPngExtension(APP_STATE.favoriteSleepImagePath) &&
      Storage.exists(APP_STATE.favoriteSleepImagePath.c_str())) {
    return APP_STATE.favoriteSleepImagePath;
  }
  const auto candidates = findOverlayPngCandidates();
  if (candidates.empty()) return {};
  const size_t index = static_cast<size_t>(random(static_cast<long>(candidates.size())));
  return candidates[std::min(index, candidates.size() - 1)];
}

bool SleepActivity::renderOverlayPngPass(const std::string& path, const GfxRenderer::RenderMode mode,
                                         bool* transparencyDetected, const bool drawPixels,
                                         const SleepComposerRect* destination) const {
  if (!sleepPngDecodeAvailable(path.c_str())) return false;
  auto png = makeUniqueNoThrow<PNG>();
  if (!png) {
    // PNGdec embeds its zlib state, two scanline buffers, palette, and file
    // buffer in PNG itself. `new PNG` therefore needs one large default-cap
    // allocation; generic ESP.getMaxAllocHeap() alone does not show whether
    // the default/internal capability pool is the limiting one.
    LOG_INF("SLP",
            "png_decoder_alloc_fail path=%.96s request=%u row_buffer=%u default=%u/%u internal8=%u/%u "
            "dma8=%u/%u generic=%u",
            path.c_str(), static_cast<unsigned>(sizeof(PNG)), static_cast<unsigned>(PNG_MAX_BUFFERED_PIXELS),
            static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DEFAULT)),
            static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DEFAULT)),
            static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
            static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
            static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_DMA | MALLOC_CAP_8BIT)),
            static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_DMA | MALLOC_CAP_8BIT)),
            static_cast<unsigned>(ESP.getMaxAllocHeap()));
    sleepPngAllocationAllowed = false;
    logSleepAsset("sleep_asset_alloc_fail", path.c_str(), "png_decoder");
    return false;
  }

  overlayPngIo = {};
  const int openResult = png->open(path.c_str(), overlayPngOpen, overlayPngClose, overlayPngRead,
                                   overlayPngSeek, overlayPngDraw);
  const int openLastError = png->getLastError();
  const ScopedCleanup cleanup{[&png]() { png->close(); }};
  // PNGdec's PNG::open returns PNG_SUCCESS (zero) when the file-open callback
  // returns nullptr. Check the callback result separately from the decoder
  // result so a failed SD open cannot be mistaken for a successfully opened
  // (but malformed) PNG.
  if (overlayPngIo.openFailure != OverlayOpenFailure::None || openResult != PNG_SUCCESS) {
    const char* reason = overlayPngOpenFailureReason();
    logOverlayPngIoFailure("open", path.c_str(), reason, openResult, openLastError);
    if (overlayPngIo.openFailure == OverlayOpenFailure::Allocation) {
      logSleepAsset("sleep_asset_alloc_fail", path.c_str(), reason);
    } else if (overlayPngIo.openFailure == OverlayOpenFailure::Open || !overlayPngIo.fileOpened) {
      logSleepAsset("sleep_asset_open_fail", path.c_str(), reason);
    } else if (overlayPngIo.shortReadCount > 0) {
      logSleepAsset("sleep_asset_read_fail", path.c_str(), reason);
    } else {
      logSleepAsset("sleep_asset_invalid", path.c_str(), reason);
    }
    return false;
  }

  const int srcWidth = png->getWidth();
  const int srcHeight = png->getHeight();
  const int pixelType = png->getPixelType();
  const int bitsPerSample = png->getBpp();
  if (srcWidth <= 0 || srcHeight <= 0 || png->isInterlaced() ||
      overlayRequiredPngBufferBytes(srcWidth, pixelType, bitsPerSample) > PNG_MAX_BUFFERED_PIXELS ||
      !overlaySupportedBitDepth(pixelType, bitsPerSample)) {
    logSleepAsset("sleep_asset_dimension_fail", path.c_str(), "unsupported_geometry_or_format");
    LOG_ERR("SLP", "Unsupported page overlay PNG: %s", path.c_str());
    return false;
  }

  const int screenWidth = renderer.getScreenWidth();
  const int screenHeight = renderer.getScreenHeight();
  int dstX = 0;
  int dstY = 0;
  int dstWidth = srcWidth;
  int dstHeight = srcHeight;
  if (destination) {
    const int maxWidth = std::max(1, destination->width);
    const int maxHeight = std::max(1, destination->height);
    if (static_cast<int64_t>(srcWidth) * maxHeight > static_cast<int64_t>(srcHeight) * maxWidth) {
      dstWidth = maxWidth;
      dstHeight = std::max(1, (srcHeight * maxWidth) / srcWidth);
    } else {
      dstHeight = maxHeight;
      dstWidth = std::max(1, (srcWidth * maxHeight) / srcHeight);
    }
    dstX = destination->x + (destination->width - dstWidth) / 2;
    dstY = destination->y + (destination->height - dstHeight) / 2;
  } else {
    dstWidth = std::min(dstWidth, screenWidth);
    dstHeight = std::min(dstHeight, screenHeight);
    if (static_cast<int64_t>(srcWidth) * screenHeight > static_cast<int64_t>(srcHeight) * screenWidth) {
      dstWidth = screenWidth;
      dstHeight = std::max(1, (srcHeight * screenWidth) / srcWidth);
    } else if (srcWidth > screenWidth || srcHeight > screenHeight) {
      dstHeight = screenHeight;
      dstWidth = std::max(1, (srcWidth * screenHeight) / srcHeight);
    }
    dstX = (screenWidth - dstWidth) / 2;
    dstY = (screenHeight - dstHeight) / 2;
  }

  OverlayPngContext context;
  context.renderer = &renderer;
  context.srcWidth = srcWidth;
  context.srcHeight = srcHeight;
  context.dstWidth = dstWidth;
  context.dstHeight = dstHeight;
  context.dstX = dstX;
  context.dstY = dstY;
  context.transparentColor = -2;
  context.pngObj = png.get();
  context.transparencyDetected = transparencyDetected;
  context.renderMode = mode;
  context.drawPixels = drawPixels;

  LOG_DBG("SLP", "Overlay PNG %dx%d -> %dx%d (%s)", srcWidth, srcHeight, dstWidth, dstHeight,
          mode == GfxRenderer::BW ? "BW" : (mode == GfxRenderer::GRAYSCALE_LSB ? "LSB" : "MSB"));
  const int decodeResult = png->decode(&context, 0);
  if (decodeResult != PNG_SUCCESS) {
    const int decodeLastError = png->getLastError();
    const char* reason = overlayPngIo.shortReadCount > 0 ? "short_sd_read" : "png_decode";
    logOverlayPngIoFailure("decode", path.c_str(), reason, decodeResult, decodeLastError);
    logSleepAsset(overlayPngIo.shortReadCount > 0 ? "sleep_asset_read_fail" : "sleep_asset_decode_fail",
                  path.c_str(), reason);
    return false;
  }
  return true;
}

bool SleepActivity::renderOverlayPngInBounds(const std::string& path,
                                             const SleepComposerRect& destination) const {
  if (!sleepPngDecodeAvailable(path.c_str())) return false;
  bool transparencyDetected = false;
  renderer.setRenderMode(GfxRenderer::BW);
  const bool decoded = renderOverlayPngPass(path, GfxRenderer::BW, &transparencyDetected, true, &destination);
  renderer.setRenderMode(GfxRenderer::BW);
  return decoded && transparencyDetected;
}

bool SleepActivity::renderOverlayPng(const std::string& path, const bool allowOpaque) const {
  if (!sleepPngDecodeAvailable(path.c_str())) return false;

  bool transparencyDetected = false;

  renderer.setRenderMode(GfxRenderer::BW);
  if (!renderOverlayPngPass(path, GfxRenderer::BW, &transparencyDetected)) return false;
  if (!transparencyDetected) {
    if (!allowOpaque) {
      // The first pass may have touched the framebuffer, but it has not been
      // sent to the panel yet. The cover compositor can redraw and try another.
      renderer.setRenderMode(GfxRenderer::BW);
      return false;
    }
    // Standalone overlays are allowed to be opaque, but they must still use
    // the same four-level grayscale pipeline as transparent artwork. Do not
    // publish the initial BW probe here; the LSB/MSB passes below will render
    // the complete image cleanly.
  }
  // The BW probe is now the base frame on the panel. The grayscale controller
  // keeps that base while the two detail planes are uploaded, so there is no
  // need to allocate a second full framebuffer just to restore it later.
  drawPreviewControls();
  renderer.displayGrayscaleBase(HalDisplay::HALF_REFRESH);

  // The grayscale planes contain only the overlay's gray detail. Start each
  // pass from an empty plane; retaining the BW probe here would turn every
  // dark pixel into a plane bit and collapse the artwork back to black/white.
  renderer.clearScreen(0x00);
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
  if (!renderOverlayPngPass(path, GfxRenderer::GRAYSCALE_LSB, nullptr)) {
    renderer.setRenderMode(GfxRenderer::BW);
    return true;  // The already displayed BW base remains visible.
  }
  drawPreviewControls();
  renderer.copyGrayscaleLsbBuffers();

  renderer.clearScreen(0x00);
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
  if (!renderOverlayPngPass(path, GfxRenderer::GRAYSCALE_MSB, nullptr)) {
    renderer.setRenderMode(GfxRenderer::BW);
    return true;
  }
  drawPreviewControls();
  renderer.copyGrayscaleMsbBuffers();
  renderer.setFadingFix(true);
  renderer.displayGrayBuffer();
  renderer.setFadingFix(SETTINGS.fadingFix);
  renderer.setRenderMode(GfxRenderer::BW);
  return true;
}

// After the light precondition refresh has cleared the previous frame, the
// actual sleep artwork uses the normal grayscale/half refresh path.
void SleepActivity::renderDefaultSleepScreen() const {
  preconditionSleepRefresh(renderer);
  drawSleepDefaultArtwork(renderer, effectiveSleepScreen != CrossPointSettings::SLEEP_SCREEN_MODE::LIGHT);
  drawPreviewControls();
  displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);
}

void SleepActivity::renderBitmapSleepScreen(const Bitmap& bitmap) const {
  const auto placement = getSleepBitmapPlacement(bitmap, renderer);
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  LOG_DBG("SLP", "bitmap %d x %d, screen %d x %d -> %d,%d", bitmap.getWidth(), bitmap.getHeight(), pageWidth,
          pageHeight, placement.x, placement.y);
  preconditionSleepRefresh(renderer);

  const bool hasGreyscale = bitmap.hasGreyscale() &&
                            SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER;
  renderer.setRenderMode(GfxRenderer::BW);
  renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY, true);
  if (SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::INVERTED_BLACK_AND_WHITE) {
    renderer.invertScreen();
  }

  if (hasGreyscale) {
    drawPreviewControls();
    renderer.displayGrayscaleBase(HalDisplay::HALF_REFRESH);
    bitmap.rewindToData();
    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
    renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY,
                        true);
    drawPreviewControls();
    renderer.copyGrayscaleLsbBuffers();

    bitmap.rewindToData();
    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
    renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY,
                        true);
    drawPreviewControls();
    renderer.copyGrayscaleMsbBuffers();

    renderer.setFadingFix(true);
    renderer.displayGrayBuffer();
    renderer.setFadingFix(SETTINGS.fadingFix);
    renderer.setRenderMode(GfxRenderer::BW);
  } else {
    drawPreviewControls();
    displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);
  }
}

void SleepActivity::renderBitmapSleepScreenWithOverlay(const Bitmap& bitmap, const std::string& overlayPath) const {
  const auto placement = getSleepBitmapPlacement(bitmap, renderer);
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();

  if (!sleepPngDecodeAvailable(overlayPath.c_str())) {
    renderBitmapSleepScreen(bitmap);
    return;
  }

  // Find a usable transparent image before touching the display. This avoids
  // repeatedly refreshing a cover when a random PNG is opaque or invalid.
  auto candidates = findOverlayPngCandidates();
  if (!overlayPath.empty() && std::find(candidates.begin(), candidates.end(), overlayPath) == candidates.end()) {
    candidates.insert(candidates.begin(), overlayPath);
  }
  if (candidates.empty()) {
    renderBitmapSleepScreen(bitmap);
    return;
  }
  size_t start = static_cast<size_t>(random(static_cast<long>(candidates.size())));
  const auto selectedIt = std::find(candidates.begin(), candidates.end(), overlayPath);
  if (selectedIt != candidates.end()) start = static_cast<size_t>(selectedIt - candidates.begin());

  std::string selectedPath;
  for (size_t offset = 0; offset < candidates.size(); ++offset) {
    const std::string& candidate = candidates[(start + offset) % candidates.size()];
    if (!sleepPngDecodeAvailable(candidate.c_str())) break;
    bool transparencyDetected = false;
    if (!renderOverlayPngPass(candidate, GfxRenderer::BW, &transparencyDetected, false) || !transparencyDetected) {
      LOG_DBG("SLP", "Skipping opaque cover overlay PNG: %s", candidate.c_str());
      continue;
    }
    selectedPath = candidate;
    break;
  }

  if (selectedPath.empty()) {
    LOG_DBG("SLP", "No transparent cover overlay available; showing cover only");
    renderBitmapSleepScreen(bitmap);
    return;
  }

  // Draw the complete cover + overlay BW base first. This is also the visible
  // fallback if grayscale buffers cannot be allocated.
  preconditionSleepRefresh(renderer);
  bitmap.rewindToData();
  renderer.setRenderMode(GfxRenderer::BW);
  renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY, true);
  if (SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::INVERTED_BLACK_AND_WHITE) {
    renderer.invertScreen();
  }
  bool renderedTransparency = false;
  if (!renderOverlayPngPass(selectedPath, GfxRenderer::BW, &renderedTransparency) || !renderedTransparency) {
    LOG_ERR("SLP", "Failed to render cover overlay PNG: %s", selectedPath.c_str());
    bitmap.rewindToData();
    renderBitmapSleepScreen(bitmap);
    return;
  }
  drawPreviewControls();
  displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);

  // Follow the same bounded grayscale sequence as the normal sleep-cover
  // renderer. The displayed BW frame is the base, so there is no need to copy
  // a full framebuffer into temporary heap storage before the gray passes.
  // That old copy was the physical X4 fallback point: when its chunks could
  // not be allocated, the intentionally harsh BW frame remained visible.
  drawPreviewControls();
  renderer.displayGrayscaleBase(HalDisplay::HALF_REFRESH);

  bitmap.rewindToData();
  renderer.clearScreen(0x00);
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
  renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY, true);
  if (!renderOverlayPngPass(selectedPath, GfxRenderer::GRAYSCALE_LSB, nullptr)) {
    renderer.setRenderMode(GfxRenderer::BW);
    return;
  }
  drawPreviewControls();
  renderer.copyGrayscaleLsbBuffers();

  bitmap.rewindToData();
  renderer.clearScreen(0x00);
  renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
  renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY, true);
  if (!renderOverlayPngPass(selectedPath, GfxRenderer::GRAYSCALE_MSB, nullptr)) {
    renderer.setRenderMode(GfxRenderer::BW);
    return;
  }
  drawPreviewControls();
  renderer.copyGrayscaleMsbBuffers();

  renderer.setFadingFix(true);
  renderer.displayGrayBuffer();
  renderer.setFadingFix(SETTINGS.fadingFix);
  renderer.setRenderMode(GfxRenderer::BW);
}

void SleepActivity::renderBitmapSleepScreenWithBookProgress(const Bitmap& bitmap, const std::string& title,
                                                            const uint8_t progress, const uint32_t readingSeconds,
                                                            const uint16_t sessions) const {
  const auto placement = getSleepBitmapPlacement(bitmap, renderer);
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const bool hasGreyscale = bitmap.hasGreyscale() &&
                            SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER;

  preconditionSleepRefresh(renderer);
  renderer.setRenderMode(GfxRenderer::BW);
  renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY, true);
  drawSleepBookProgressCard(renderer, title, progress, readingSeconds, sessions);
  if (SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::INVERTED_BLACK_AND_WHITE) {
    renderer.invertScreen();
  }

  if (hasGreyscale) {
    drawPreviewControls();
    renderer.displayGrayscaleBase(HalDisplay::HALF_REFRESH);
    bitmap.rewindToData();
    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
    renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY,
                        true);
    drawSleepBookProgressCard(renderer, title, progress, readingSeconds, sessions);
    drawPreviewControls();
    renderer.copyGrayscaleLsbBuffers();

    bitmap.rewindToData();
    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
    renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY,
                        true);
    drawSleepBookProgressCard(renderer, title, progress, readingSeconds, sessions);
    drawPreviewControls();
    renderer.copyGrayscaleMsbBuffers();

    renderer.setFadingFix(true);
    renderer.displayGrayBuffer();
    renderer.setFadingFix(SETTINGS.fadingFix);
    renderer.setRenderMode(GfxRenderer::BW);
  } else {
    drawPreviewControls();
    displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);
    renderer.setRenderMode(GfxRenderer::BW);
  }
}

void SleepActivity::renderBitmapSleepScreenWithClipping(const Bitmap& bitmap, const std::string& text,
                                                        const std::string& title, const uint16_t page) const {
  const auto placement = getSleepBitmapPlacement(bitmap, renderer);
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const bool hasGreyscale = bitmap.hasGreyscale() &&
                            SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER;
  // Clean clipping/title once before drawing the cover. The same strings are
  // reused for the BW, LSB, and MSB passes, avoiding repeated parsing and
  // ensuring no raw unsupported glyph can enter a later pass.
  const std::string cleanedText = ClipFile::normalizeText(text);
  const std::string cleanedTitle = ClipFile::normalizeText(title);

  preconditionSleepRefresh(renderer);
  renderer.setRenderMode(GfxRenderer::BW);
  renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY, true);
  drawClippingSleepCard(renderer, cleanedText, cleanedTitle, page);
  if (SETTINGS.sleepScreenCoverFilter == CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::INVERTED_BLACK_AND_WHITE) {
    renderer.invertScreen();
  }

  if (hasGreyscale) {
    drawPreviewControls();
    renderer.displayGrayscaleBase(HalDisplay::HALF_REFRESH);
    bitmap.rewindToData();
    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_LSB);
    renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY,
                        true);
    drawClippingSleepCard(renderer, cleanedText, cleanedTitle, page);
    drawPreviewControls();
    renderer.copyGrayscaleLsbBuffers();

    bitmap.rewindToData();
    renderer.clearScreen(0x00);
    renderer.setRenderMode(GfxRenderer::GRAYSCALE_MSB);
    renderer.drawBitmap(bitmap, placement.x, placement.y, pageWidth, pageHeight, placement.cropX, placement.cropY,
                        true);
    drawClippingSleepCard(renderer, cleanedText, cleanedTitle, page);
    drawPreviewControls();
    renderer.copyGrayscaleMsbBuffers();

    renderer.setFadingFix(true);
    renderer.displayGrayBuffer();
    renderer.setFadingFix(SETTINGS.fadingFix);
    renderer.setRenderMode(GfxRenderer::BW);
  } else {
    drawPreviewControls();
    displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);
    renderer.setRenderMode(GfxRenderer::BW);
  }
}

void SleepActivity::renderCoverSleepScreen(const std::string& requestedBookPath, const std::string& overlayPath,
                                           const std::string& clippingText, const std::string& clippingTitle,
                                           const uint16_t clippingPage, const bool showBookProgress) const {
  void (SleepActivity::*renderNoCoverSleepScreen)() const = &SleepActivity::renderDefaultSleepScreen;
  switch (effectiveSleepScreen) {
    case (CrossPointSettings::SLEEP_SCREEN_MODE::COVER):
    case (CrossPointSettings::SLEEP_SCREEN_MODE::COVER_CUSTOM):
      renderNoCoverSleepScreen = &SleepActivity::renderCustomSleepScreen;
      break;
    default:
      break;
  }

  const std::string bookPath = requestedBookPath.empty() ? sleepBookPath() : requestedBookPath;
  if (bookPath.empty()) {
    return (this->*renderNoCoverSleepScreen)();
  }

  std::string bookTitle;
  uint8_t progress = 0;
  uint32_t readingSeconds = 0;
  uint16_t sessions = 0;
  if (showBookProgress) {
    // The active/recent book is normally at the front. Use only that cached
    // entry so this optional mode never scans a potentially large library.
    const auto& recentBooks = RECENT_BOOKS.getBooks();
    const RecentBook* recentBook = !recentBooks.empty() && recentBooks.front().path == bookPath
                                       ? &recentBooks.front()
                                       : nullptr;
    bookTitle = recentBook && !recentBook->title.empty() ? recentBook->title : sleepFilename(bookPath);
    if (recentBook) {
      progress = recentBook->progressPercent;
      readingSeconds = recentBook->readingSeconds;
      sessions = recentBook->readingSessions;
    }
  }

  std::string coverBmpPath;
  bool cropped = SETTINGS.sleepScreenCoverMode == CrossPointSettings::SLEEP_SCREEN_COVER_MODE::CROP;

  // Check if the current book is XTC, TXT, or EPUB
  if (FsHelpers::hasXtcExtension(bookPath)) {
    // Handle XTC file
    Xtc lastXtc(bookPath, "/.crosspoint");
    // The bookshelf normally creates this cache before the device sleeps.
    // Reuse it without reopening/parsing the XTC container; that avoids a
    // noticeable pause when entering sleep after a large book was read.
    coverBmpPath = lastXtc.getCoverBmpPath();
    if (!Storage.exists(coverBmpPath.c_str())) {
      if (showBookProgress) return (this->*renderNoCoverSleepScreen)();
      if (!lastXtc.load()) {
        LOG_ERR("SLP", "Failed to load last XTC");
        return (this->*renderNoCoverSleepScreen)();
      }

      if (!lastXtc.generateCoverBmp()) {
        LOG_ERR("SLP", "Failed to generate XTC cover bmp");
        return (this->*renderNoCoverSleepScreen)();
      }
    }
  } else if (FsHelpers::hasTxtExtension(bookPath)) {
    // Handle TXT file - looks for cover image in the same folder
    Txt lastTxt(bookPath, "/.crosspoint");
    coverBmpPath = lastTxt.getCoverBmpPath();
    if (!Storage.exists(coverBmpPath.c_str())) {
      if (showBookProgress) return (this->*renderNoCoverSleepScreen)();
      if (!lastTxt.load()) {
        LOG_ERR("SLP", "Failed to load last TXT");
        return (this->*renderNoCoverSleepScreen)();
      }

      if (!lastTxt.generateCoverBmp()) {
        LOG_ERR("SLP", "No cover image found for TXT file");
        return (this->*renderNoCoverSleepScreen)();
      }
    }
  } else if (FsHelpers::hasEpubExtension(bookPath)) {
    // Handle EPUB file
    Epub lastEpub(bookPath, "/.crosspoint");
    coverBmpPath = lastEpub.getCoverBmpPath(cropped);
    if (!Storage.exists(coverBmpPath.c_str())) {
      if (showBookProgress) return (this->*renderNoCoverSleepScreen)();
      // Skip loading CSS since we only need metadata here. This path is only
      // reached when the cover cache is genuinely missing.
      if (!lastEpub.load(true, true)) {
        LOG_ERR("SLP", "Failed to load last epub");
        return (this->*renderNoCoverSleepScreen)();
      }

      if (!lastEpub.generateCoverBmp(cropped)) {
        LOG_ERR("SLP", "Failed to generate cover bmp");
        return (this->*renderNoCoverSleepScreen)();
      }
    }
  } else {
    return (this->*renderNoCoverSleepScreen)();
  }

  HalFile file;
  if (Storage.openFileForRead("SLP", coverBmpPath, file)) {
    Bitmap bitmap(file);
    if (bitmap.parseHeaders() == BmpReaderError::Ok) {
      LOG_DBG("SLP", "Rendering sleep cover: %s", coverBmpPath.c_str());
      if (!overlayPath.empty()) {
        // The overlay path is the memory-heavy sleep render.  Release only
        // disposable SD-font glyph state here; coverage, advances, kerning,
        // ligatures, and selected-font metadata remain available for wake.
        if (auto* fontCacheManager = renderer.getFontCacheManager()) {
          fontCacheManager->releaseSdFontCaches();
        }
        renderBitmapSleepScreenWithOverlay(bitmap, overlayPath);
      } else if (!clippingText.empty()) {
        renderBitmapSleepScreenWithClipping(bitmap, clippingText, clippingTitle, clippingPage);
      } else if (showBookProgress) {
        renderBitmapSleepScreenWithBookProgress(bitmap, bookTitle, progress, readingSeconds, sessions);
      } else {
        renderBitmapSleepScreen(bitmap);
      }
      return;
    }
  }

  return (this->*renderNoCoverSleepScreen)();
}

void SleepActivity::renderCoverOverlaySleepScreen() const {
  // Always use the most recent/current book as the background. The overlay is
  // then composited above that cover, whether sleep was entered from Reader
  // or from the bookshelf.
  if (!sleepPngDecodeAvailable("cover_overlay_candidates")) {
    renderCoverSleepScreen();
    return;
  }
  renderCoverSleepScreen({}, findOverlayPngPath());
}

void SleepActivity::renderReadingStatsSleepScreen() const {
  StatisticsSnapshotOptions options;
  options.keepDailyHistory = false;
  options.keepAllBooks = false;
  options.evaluateAchievements = false;
  options.selectedBookPath = APP_STATE.openEpubPath;
  StatisticsSnapshot snapshot = StatisticsSnapshot::build(options);
  StatisticsBookSnapshot* book = nullptr;
  if (!APP_STATE.openEpubPath.empty()) {
    const size_t index = snapshot.ensureFallbackBook(APP_STATE.openEpubPath);
    book = &snapshot.books[index];
  }
  const bool hasCover = book && ensureStatisticsCover(*book);
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const int side = std::max(18, pageWidth / 20);
  const std::string coverPath = hasCover ? selectStatisticsCoverPath(*book) : std::string{};
  const bool usingHq = !coverPath.empty() && coverPath != book->coverPath220;

  preconditionSleepRefresh(renderer);
  bool hasTwoBitCover = false;
  auto drawFrame = [&](const uint8_t clearColor) {
    renderer.clearScreen(clearColor);

    renderer.drawCenteredText(UI_12_FONT_ID, 28, tr(STR_STATS_READING_SLEEP), true, EpdFontFamily::BOLD);
    renderer.drawLine(side, 54, pageWidth - side - 1, 54);

    const int heroTop = 68;
    const int heroHeight = std::max(190, pageHeight / 3 - 30);
    bool coverDrawn = false;
    if (book) {
      const int coverWidth = std::min(118, pageWidth / 4);
      const Rect coverBounds(side, heroTop + 4, coverWidth, heroHeight - 8);
      coverDrawn = !coverPath.empty() && drawStatisticsCover(renderer, coverPath, coverBounds);
      if (renderer.getRenderMode() == GfxRenderer::BW) {
        hasTwoBitCover = coverDrawn && isFullTwoBitStatisticsCover(coverPath) &&
                         SETTINGS.sleepScreenCoverFilter ==
                             CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER;
        if (!coverDrawn && usingHq) coverDrawn = drawStatisticsCover(renderer, book->coverPath220, coverBounds);
        if (hasCover && !coverDrawn) book->coverAvailable = false;
      } else if (hasTwoBitCover && !coverDrawn) {
        return false;
      }
      const int detailX = coverDrawn ? side + coverWidth + 18 : side;
      const int detailWidth = pageWidth - side - detailX;
      const auto titleLines = renderer.wrappedText(UI_12_FONT_ID, book->title.c_str(), detailWidth, 3);
      int textY = heroTop + 12;
      for (const auto& line : titleLines) {
        renderer.drawText(UI_12_FONT_ID, detailX, textY, line.c_str(), true, EpdFontFamily::BOLD);
        textY += renderer.getLineHeight(UI_12_FONT_ID);
      }
      if (!book->author.empty()) {
        renderer.drawText(SMALL_FONT_ID, detailX, textY + 5,
                          renderer.truncatedText(SMALL_FONT_ID, book->author.c_str(), detailWidth).c_str());
        textY += 28;
      }
      renderer.drawText(UI_10_FONT_ID, detailX, textY + 10,
                        (std::to_string(book->progress) + "%  ·  " + sleepStatusText(book->status, book->progress))
                            .c_str(),
                        true, EpdFontFamily::BOLD);
      const int barY = textY + 44;
      renderer.drawRect(detailX, barY, detailWidth, 14);
      if (book->progress > 0) renderer.fillRect(detailX + 2, barY + 2, (detailWidth - 4) * book->progress / 100, 10);
      renderer.drawText(SMALL_FONT_ID, detailX, barY + 26,
                        (sleepDuration(book->readingSeconds) + "  ·  " + std::to_string(book->sessions) + " " +
                         tr(STR_SESSION_PLURAL))
                            .c_str());
    } else {
      renderer.drawCenteredText(UI_12_FONT_ID, heroTop + 48, tr(STR_STATS_NO_BOOK_OPEN), true,
                                EpdFontFamily::BOLD);
      renderer.drawCenteredText(SMALL_FONT_ID, heroTop + 84, tr(STR_STATS_PURE_SUMMARY));
    }

    const int dashboardTop = heroTop + heroHeight + 14;
    renderer.drawLine(side, dashboardTop - 8, pageWidth - side, dashboardTop - 8);
    const int halfWidth = (pageWidth - side * 2) / 2;
    renderer.drawLine(side + halfWidth, dashboardTop + 4, side + halfWidth, dashboardTop + 76);
    renderer.drawText(SMALL_FONT_ID, side, dashboardTop + 4, tr(STR_TODAY), true, EpdFontFamily::BOLD);
    renderer.drawText(SLEEP_NOTOSERIF_18_FONT_ID, side, dashboardTop + 32,
                      sleepDuration(snapshot.overview.todaySeconds).c_str(), true, EpdFontFamily::BOLD);
    renderer.drawText(SMALL_FONT_ID, side + halfWidth, dashboardTop + 4, tr(STR_STATS_CURRENT_STREAK), true,
                      EpdFontFamily::BOLD);
    renderer.drawText(SLEEP_NOTOSERIF_18_FONT_ID, side + halfWidth, dashboardTop + 32,
                      (std::to_string(snapshot.overview.currentStreak) + " d").c_str(), true,
                      EpdFontFamily::BOLD);

    uint32_t weekSeconds = 0;
    for (const auto& day : snapshot.overview.week) weekSeconds += std::min(day.seconds, UINT32_MAX - weekSeconds);
    const int chartTop = dashboardTop + 104;
    renderer.drawText(SMALL_FONT_ID, side, chartTop, tr(STR_STATS_THIS_WEEK), true, EpdFontFamily::BOLD);
    const std::string weekText = sleepDuration(weekSeconds);
    renderer.drawText(SMALL_FONT_ID, pageWidth - side - renderer.getTextWidth(SMALL_FONT_ID, weekText.c_str()), chartTop,
                      weekText.c_str());
    drawSleepSevenDayChart(renderer, snapshot, side, chartTop + 24, pageWidth - side * 2, 146);

    const int footerY = pageHeight - 58;
    renderer.drawLine(side, footerY - 16, pageWidth - side, footerY - 16);
    renderer.drawText(SMALL_FONT_ID, side, footerY,
                      (std::to_string(snapshot.overview.todayPages) + " " + tr(STR_PAGES)).c_str());
    const std::string sessions = std::to_string(snapshot.overview.todaySessions) + " " + tr(STR_SESSION_PLURAL);
    renderer.drawText(SMALL_FONT_ID, pageWidth - side - renderer.getTextWidth(SMALL_FONT_ID, sessions.c_str()), footerY,
                      sessions.c_str());
    drawPreviewControls();
    return true;
  };
  displayStatisticsSleepFrame(renderer, hasTwoBitCover, drawFrame, !preview);
}

void SleepActivity::renderReadingCalendarSleepScreen() const {
  StatisticsSnapshotOptions options;
  options.keepDailyHistory = true;
  options.keepAllBooks = false;
  options.evaluateAchievements = false;
  StatisticsSnapshot snapshot = StatisticsSnapshot::build(options);
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int side = metrics.contentSidePadding;

  preconditionSleepRefresh(renderer);
  renderer.clearScreen();

  int year = 0;
  int month = 0;
  int today = 0;
  if (!StatisticsDate::split(snapshot.todayDateKey, year, month, today)) {
    renderer.drawCenteredText(UI_10_FONT_ID, 120, tr(STR_STATS_CLOCK_UNAVAILABLE), true, EpdFontFamily::BOLD);
    renderer.drawCenteredText(SMALL_FONT_ID, 158, tr(STR_STATS_NO_DATED_HISTORY));
    drawPreviewControls();
    displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);
    return;
  }

  std::array<ReadingDayStat, 31> monthDays{};
  uint32_t monthMaxSeconds = 0;
  uint32_t monthSeconds = 0;
  uint32_t monthPages = 0;
  uint32_t monthSessions = 0;
  uint16_t activeDays = 0;
  for (const auto& entry : snapshot.days) {
    int entryYear = 0;
    int entryMonth = 0;
    int entryDay = 0;
    if (!StatisticsDate::split(entry.dateKey, entryYear, entryMonth, entryDay) || entryYear != year ||
        entryMonth != month)
      continue;
    auto& day = monthDays[static_cast<size_t>(entryDay - 1)];
    day.dateKey = entry.dateKey;
    day.seconds = std::min(entry.seconds, UINT32_MAX - day.seconds) + day.seconds;
    day.sessions = static_cast<uint16_t>(std::min<uint32_t>(UINT16_MAX, day.sessions + entry.sessions));
    day.pagesTurned = std::min(entry.pagesTurned, UINT32_MAX - day.pagesTurned) + day.pagesTurned;
  }
  for (const auto& day : monthDays) {
    if (day.dateKey == 0) continue;
    ++activeDays;
    monthMaxSeconds = std::max(monthMaxSeconds, day.seconds);
    monthSeconds = std::min(day.seconds, UINT32_MAX - monthSeconds) + monthSeconds;
    monthPages = std::min(day.pagesTurned, UINT32_MAX - monthPages) + monthPages;
    monthSessions = std::min<uint32_t>(UINT32_MAX, monthSessions + day.sessions);
  }

  static constexpr const char* WEEKDAYS[] = {"M", "T", "W", "T", "F", "S", "S"};
  const int monthDaysCount = StatisticsDate::daysInMonth(year, month);
  const uint32_t firstDayKey = static_cast<uint32_t>(year * 10000 + month * 100 + 1);
  const int firstWeekdayOfMonth = StatisticsDate::weekdayMondayFirst(firstDayKey);
  const int gridRows = std::max(1, (firstWeekdayOfMonth + monthDaysCount + 6) / 7);
  const int gridWidth = pageWidth - side * 2;
  const int cellWidth = std::max(1, gridWidth / 7);
  const int monthLineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int weekdayLineHeight = renderer.getLineHeight(SMALL_FONT_ID);
  const int metricValueHeight = renderer.getLineHeight(UI_10_FONT_ID);
  const int metricLabelHeight = renderer.getLineHeight(SMALL_FONT_ID);
  constexpr int monthGap = 8;
  constexpr int weekdayGap = 4;
  constexpr int footerGap = 14;
  const int footerHeight = metricValueHeight + 4 + metricLabelHeight;
  const int fixedHeight = monthLineHeight + monthGap + weekdayLineHeight + weekdayGap + footerGap + 1 + footerHeight;
  const int maxCellHeight = std::max(16, (pageHeight - 16 - fixedHeight) / gridRows);
  const int cellHeight = std::min(48, maxCellHeight);
  const int contentHeight = monthLineHeight + monthGap + weekdayLineHeight + weekdayGap + gridRows * cellHeight +
                            footerGap + 1 + footerHeight;
  const int contentTop = std::max(8, (pageHeight - contentHeight) / 2);
  const int monthY = contentTop;
  const int weekdayY = monthY + monthLineHeight + monthGap;
  const int gridTop = weekdayY + weekdayLineHeight + weekdayGap;
  const int footerTop = gridTop + gridRows * cellHeight + footerGap;

  char monthText[16];
  snprintf(monthText, sizeof(monthText), "%04d-%02d", year, month);
  renderer.drawCenteredText(UI_12_FONT_ID, monthY, monthText, true, EpdFontFamily::BOLD);
  for (int col = 0; col < 7; ++col) {
    const int labelWidth = renderer.getTextWidth(SMALL_FONT_ID, WEEKDAYS[col]);
    renderer.drawText(SMALL_FONT_ID, side + col * cellWidth + (cellWidth - labelWidth) / 2, weekdayY,
                      WEEKDAYS[col]);
  }
  for (int dayNumber = 1; dayNumber <= monthDaysCount; ++dayNumber) {
    const int slot = firstWeekdayOfMonth + dayNumber - 1;
    const int row = slot / 7;
    const int col = slot % 7;
    const int x = side + col * cellWidth;
    const int y = gridTop + row * cellHeight;
    const auto& day = monthDays[static_cast<size_t>(dayNumber - 1)];
    bool whiteText = false;
    if (day.seconds > 0 && monthMaxSeconds > 0) {
      const uint32_t intensity = static_cast<uint32_t>(static_cast<uint64_t>(day.seconds) * 100UL / monthMaxSeconds);
      const Color fill = intensity <= 25 ? Color::LightGray : (intensity <= 60 ? Color::DarkGray : Color::Black);
      renderer.fillRectDither(x + 2, y + 2, cellWidth - 4, cellHeight - 4, fill);
      whiteText = fill == Color::Black;
    }
    const bool isToday = dayNumber == today;
    if (isToday) renderer.drawRect(x, y, cellWidth, cellHeight, 2, true);
    const std::string dayLabel = std::to_string(dayNumber);
    const int dayWidth = renderer.getTextWidth(SMALL_FONT_ID, dayLabel.c_str(), EpdFontFamily::BOLD);
    renderer.drawText(SMALL_FONT_ID, x + (cellWidth - dayWidth) / 2, y + 6, dayLabel.c_str(), !whiteText,
                      EpdFontFamily::BOLD);
  }
  renderer.drawLine(side, footerTop - 10, pageWidth - side, footerTop - 10);
  const int metricWidth = std::max(1, gridWidth / 4);
  const std::string values[] = {sleepDuration(monthSeconds), std::to_string(monthPages),
                                std::to_string(monthSessions), std::to_string(activeDays)};
  const char* labels[] = {tr(STR_STATS_READING_TIME), tr(STR_PAGES), tr(STR_SESSIONS), tr(STR_STATS_ACTIVE_DAYS)};
  for (int i = 0; i < 4; ++i) {
    const int x = side + i * metricWidth;
    if (i > 0) renderer.drawLine(x, footerTop, x, footerTop + footerHeight);
    drawSleepMetric(renderer, UI_10_FONT_ID, x, footerTop, metricWidth, values[i]);
    const std::string label = renderer.truncatedText(SMALL_FONT_ID, labels[i], metricWidth - 4);
    drawSleepMetric(renderer, SMALL_FONT_ID, x, footerTop + metricValueHeight + 4, metricWidth, label,
                    EpdFontFamily::REGULAR);
  }
  drawPreviewControls();
  displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);
}

void SleepActivity::renderReadingSummarySleepScreen() const {
  StatisticsSnapshotOptions options;
  options.keepDailyHistory = false;
  options.keepAllBooks = true;
  options.evaluateAchievements = false;
  options.selectedBookPath = APP_STATE.openEpubPath;
  options.maxBooks = 4;
  StatisticsSnapshot snapshot = StatisticsSnapshot::build(options);
  StatisticsBookSnapshot* book = nullptr;
  if (!APP_STATE.openEpubPath.empty()) {
    book = snapshot.findBook(APP_STATE.openEpubPath);
    if (!book) book = &snapshot.books[snapshot.ensureFallbackBook(APP_STATE.openEpubPath)];
  }
  if (!book && !snapshot.books.empty()) book = &snapshot.books.front();
  const bool hasCover = book && ensureStatisticsCover(*book);
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int side = metrics.contentSidePadding;
  const int contentWidth = pageWidth - side * 2;

  int recentCount = 0;
  for (const auto& item : snapshot.books) {
    if ((!book || item.path != book->path) && recentCount < 3) ++recentCount;
  }
  const int titleLineHeight = renderer.getLineHeight(UI_12_FONT_ID);
  const int smallLineHeight = renderer.getLineHeight(SMALL_FONT_ID);
  const int heroHeight = book ? std::min(184, std::max(132, pageHeight / 3)) : 94;
  const int sectionGap = 16;
  const int recentHeaderHeight = smallLineHeight + 10;
  const int recentRowHeight = 52;
  const int emptyRecentHeight = smallLineHeight + 16;
  const int recentHeight = recentHeaderHeight + (recentCount > 0 ? recentCount * recentRowHeight : emptyRecentHeight);
  const int contentHeight = heroHeight + sectionGap + recentHeight;
  const int contentTop = std::max(12, (pageHeight - contentHeight) / 2);
  const int heroTop = contentTop;
  const int recentTop = heroTop + heroHeight + sectionGap;
  const std::string coverPath = hasCover ? selectStatisticsCoverPath(*book) : std::string{};
  const bool usingHq = !coverPath.empty() && coverPath != book->coverPath220;

  preconditionSleepRefresh(renderer);
  bool hasTwoBitCover = false;
  auto drawFrame = [&](const uint8_t clearColor) {
    renderer.clearScreen(clearColor);

    const int coverHeight = heroHeight - 12;
    const int coverWidth = std::min(118, std::max(94, contentWidth / 3));
    const int coverX = side;
    const int coverTop = heroTop + 6;
    bool coverDrawn = false;
    if (book) {
      const Rect coverBounds(coverX, coverTop, coverWidth, coverHeight);
      coverDrawn = !coverPath.empty() && drawStatisticsCover(renderer, coverPath, coverBounds);
      if (renderer.getRenderMode() == GfxRenderer::BW) {
        hasTwoBitCover = coverDrawn && isFullTwoBitStatisticsCover(coverPath) &&
                         SETTINGS.sleepScreenCoverFilter ==
                             CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER;
      }
      if (!coverDrawn && usingHq && renderer.getRenderMode() == GfxRenderer::BW) {
        // Match Carousel's safe fallback if an existing HQ file changes between
        // selection and drawing; do not generate anything during sleep.
        coverDrawn = drawStatisticsCover(renderer, book->coverPath220, coverBounds);
      }
      if (renderer.getRenderMode() == GfxRenderer::BW) {
        if (hasCover && !coverDrawn) book->coverAvailable = false;
      } else if (hasTwoBitCover && !coverDrawn) {
        return false;
      }
      const int detailX = coverDrawn ? coverX + coverWidth + 16 : side;
      const int detailWidth = pageWidth - side - detailX;
      const auto lines = renderer.wrappedText(UI_12_FONT_ID, book->title.c_str(), detailWidth, 2);
      int textY = heroTop + 8;
      for (const auto& line : lines) {
        renderer.drawText(UI_12_FONT_ID, detailX, textY, line.c_str(), true, EpdFontFamily::BOLD);
        textY += titleLineHeight;
      }
      if (!book->author.empty()) {
        renderer.drawText(SMALL_FONT_ID, detailX, textY + 3,
                          renderer.truncatedText(SMALL_FONT_ID, book->author.c_str(), detailWidth).c_str());
        textY += smallLineHeight + 4;
      }
      const int progressY = textY + 5;
      renderer.drawText(UI_10_FONT_ID, detailX, progressY,
                        (std::to_string(book->progress) + "%  ·  " + sleepStatusText(book->status, book->progress))
                            .c_str(),
                        true, EpdFontFamily::BOLD);
      const int barY = progressY + renderer.getLineHeight(UI_10_FONT_ID) + 5;
      renderer.drawRect(detailX, barY, detailWidth, 12);
      if (book->progress > 0) renderer.fillRect(detailX + 2, barY + 2, (detailWidth - 4) * book->progress / 100, 8);
      const std::string metricsText = sleepDuration(book->readingSeconds) + "  ·  " + std::to_string(book->pages) + " " +
                                      tr(STR_PAGES) + "  ·  " + std::to_string(book->sessions) + " " +
                                      tr(STR_SESSION_PLURAL);
      renderer.drawText(SMALL_FONT_ID, detailX, barY + 22,
                        renderer.truncatedText(SMALL_FONT_ID, metricsText.c_str(), detailWidth).c_str());
    } else {
      renderer.drawCenteredText(UI_12_FONT_ID, heroTop + heroHeight / 2 - titleLineHeight / 2,
                                tr(STR_STATS_NO_TRACKED_BOOKS), true,
                                EpdFontFamily::BOLD);
      renderer.drawCenteredText(SMALL_FONT_ID, heroTop + heroHeight / 2 + smallLineHeight,
                                tr(STR_STATS_PURE_SUMMARY));
    }

    renderer.drawLine(side, recentTop - 8, pageWidth - side, recentTop - 8);
    renderer.drawText(SMALL_FONT_ID, side, recentTop, tr(STR_MENU_RECENT_BOOKS), true, EpdFontFamily::BOLD);
    if (recentCount == 0) {
      renderer.drawCenteredText(SMALL_FONT_ID, recentTop + recentHeaderHeight + 2, tr(STR_NO_RECENT_BOOKS));
    }
    int row = 0;
    for (const auto& item : snapshot.books) {
      if (book && item.path == book->path) continue;
      if (row >= 3) break;
      const int y = recentTop + recentHeaderHeight + row * recentRowHeight;
      const std::string progress = std::to_string(item.progress) + "%";
      const int progressWidth = renderer.getTextWidth(SMALL_FONT_ID, progress.c_str());
      const int titleWidth = std::max(1, contentWidth - progressWidth - 20);
      renderer.drawText(UI_10_FONT_ID, side + 8, y + 4,
                        renderer.truncatedText(UI_10_FONT_ID, item.title.c_str(), titleWidth).c_str(), true,
                        EpdFontFamily::REGULAR);
      renderer.drawText(SMALL_FONT_ID, side + contentWidth - progressWidth, y + 6, progress.c_str());
      const std::string meta = sleepDuration(item.readingSeconds) + "  ·  " + std::to_string(item.pages) + " " +
                               tr(STR_PAGES) + "  ·  " + std::to_string(item.sessions) + " " +
                               tr(STR_SESSION_PLURAL);
      renderer.drawText(SMALL_FONT_ID, side + 8, y + 25,
                        renderer.truncatedText(SMALL_FONT_ID, meta.c_str(), contentWidth - 16).c_str());
      if (row + 1 < recentCount) renderer.drawLine(side + 8, y + recentRowHeight - 4, side + contentWidth, y + recentRowHeight - 4);
      ++row;
    }
    drawPreviewControls();
    return true;
  };
  displayStatisticsSleepFrame(renderer, hasTwoBitCover, drawFrame, !preview);
}

void SleepActivity::renderMinimalStatsSleepScreen() const {
  StatisticsSnapshotOptions options;
  options.keepDailyHistory = false;
  options.keepAllBooks = false;
  options.evaluateAchievements = false;
  options.selectedBookPath = APP_STATE.openEpubPath;
  StatisticsSnapshot snapshot = StatisticsSnapshot::build(options);
  StatisticsBookSnapshot* book = nullptr;
  if (!APP_STATE.openEpubPath.empty()) {
    const size_t index = snapshot.ensureFallbackBook(APP_STATE.openEpubPath);
    book = &snapshot.books[index];
  }
  const bool hasCover = book && ensureStatisticsCover(*book);
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const int side = std::max(22, pageWidth / 18);
  const std::string coverPath = hasCover ? selectStatisticsCoverPath(*book) : std::string{};
  const bool usingHq = !coverPath.empty() && coverPath != book->coverPath220;

  bool hasTwoBitCover = false;
  auto drawFrame = [&](const uint8_t clearColor) {
    renderer.clearScreen(clearColor);

    renderer.drawText(SMALL_FONT_ID, side, 32, "FOLIO NOOIR", true, EpdFontFamily::BOLD);
    renderer.drawLine(side, 48, pageWidth - side - 1, 48);

    const int statsY = pageHeight - 190;
    const int heroTop = 70;
    const int infoReserve = 112;
    const int coverHeight = std::min(360, std::max(190, statsY - heroTop - infoReserve));
    const int coverWidth = std::min(220, std::max(120, pageWidth - side * 2));
    const int coverX = (pageWidth - coverWidth) / 2;
    const int coverTop = heroTop;
    bool coverDrawn = false;
    if (book) {
      const Rect coverBounds(coverX, coverTop, coverWidth, coverHeight);
      coverDrawn = !coverPath.empty() && drawStatisticsCover(renderer, coverPath, coverBounds);
      if (renderer.getRenderMode() == GfxRenderer::BW) {
        hasTwoBitCover = coverDrawn && isFullTwoBitStatisticsCover(coverPath) &&
                         SETTINGS.sleepScreenCoverFilter ==
                             CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::NO_FILTER;
        if (!coverDrawn && usingHq) coverDrawn = drawStatisticsCover(renderer, book->coverPath220, coverBounds);
        if (hasCover && !coverDrawn) book->coverAvailable = false;
      } else if (hasTwoBitCover && !coverDrawn) {
        return false;
      }
      const int detailWidth = pageWidth - side * 2;
      const auto lines = renderer.wrappedText(UI_12_FONT_ID, book->title.c_str(), detailWidth, 2);
      int textY = (coverDrawn ? coverTop + coverHeight : heroTop + 22) + 10;
      for (const auto& line : lines) {
        renderer.drawCenteredText(UI_12_FONT_ID, textY, line.c_str(), true, EpdFontFamily::BOLD);
        textY += renderer.getLineHeight(UI_12_FONT_ID);
      }
      const std::string progress = std::to_string(book->progress) + "%";
      renderer.drawCenteredText(UI_12_FONT_ID, textY + 10, progress.c_str(), true, EpdFontFamily::BOLD);
      renderer.drawCenteredText(SMALL_FONT_ID, textY + 40, sleepStatusText(book->status, book->progress));
      const int barWidth = std::min(detailWidth, std::max(120, detailWidth * 3 / 4));
      const int barX = (pageWidth - barWidth) / 2;
      const int barY = textY + 70;
      renderer.drawRect(barX, barY, barWidth, 14);
      if (book->progress > 0) renderer.fillRect(barX + 2, barY + 2, (barWidth - 4) * book->progress / 100, 10);
    } else {
      renderer.drawCenteredText(UI_12_FONT_ID, heroTop + 48, tr(STR_STATS_NO_BOOK_OPEN), true,
                                EpdFontFamily::BOLD);
      renderer.drawCenteredText(SMALL_FONT_ID, heroTop + 86, tr(STR_STATS_PURE_SUMMARY));
    }

    const int halfWidth = (pageWidth - side * 2) / 2;
    renderer.drawLine(side, statsY - 24, pageWidth - side, statsY - 24);
    renderer.drawText(SMALL_FONT_ID, side, statsY, tr(STR_TODAY), true, EpdFontFamily::BOLD);
    renderer.drawText(SLEEP_NOTOSERIF_18_FONT_ID, side, statsY + 34, sleepDuration(snapshot.overview.todaySeconds).c_str(), true,
                      EpdFontFamily::BOLD);
    renderer.drawText(SMALL_FONT_ID, side + halfWidth, statsY, tr(STR_STATS_CURRENT_STREAK), true,
                      EpdFontFamily::BOLD);
    renderer.drawText(SLEEP_NOTOSERIF_18_FONT_ID, side + halfWidth, statsY + 34,
                      (std::to_string(snapshot.overview.currentStreak) + " d").c_str(), true,
                      EpdFontFamily::BOLD);
    renderer.drawImage(MoonIcon, pageWidth - MOONICON_WIDTH - 16, pageHeight - MOONICON_HEIGHT - 12, MOONICON_WIDTH,
                       MOONICON_HEIGHT);
    drawPreviewControls();
    return true;
  };
  preconditionSleepRefresh(renderer);
  displayStatisticsSleepFrame(renderer, hasTwoBitCover, drawFrame, !preview);
}

void SleepActivity::renderClippingCoverSleepScreen() const {
  const auto clipping = loadSleepClippingSnapshot();
  // The clipping is selected from the same current/recent book used by the
  // cover renderer, so its own cover remains behind the quote card.
  if (!clipping.valid) {
    renderCoverSleepScreen();
    LOG_DBG("SLP", "No saved clipping for sleep card; keeping cover/default screen");
    return;
  }
  renderCoverSleepScreen(clipping.path, {}, clipping.text, clipping.title, clipping.page);
}

void SleepActivity::renderToDoSleepScreen() const {
  const auto& all = TODO_STORE.getItems();
  // ToDoStore bounds the persisted list at 128 items. Keep sleep rendering
  // bounded and allocation-free instead of building/sorting a temporary vector.
  constexpr size_t MAX_TODO_ITEMS = 128;
  std::array<const ToDoItem*, MAX_TODO_ITEMS> visible{};
  size_t visibleCount = 0;
  int openCount = 0;
  int completedCount = 0;
  for (const auto& item : all) {
    if (item.completed) ++completedCount;
    else ++openCount;
    const bool include = SETTINGS.todoSleepMode == CrossPointSettings::TODO_COMPLETED
                             ? item.completed
                             : SETTINGS.todoSleepMode == CrossPointSettings::TODO_UNCHECKED ? !item.completed : true;
    if (include && visibleCount < visible.size()) visible[visibleCount++] = &item;
  }

  preconditionSleepRefresh(renderer);
  renderer.clearScreen();
  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  constexpr int OUTER_MARGIN = 16;
  const int panelWidth = std::max(1, pageWidth - OUTER_MARGIN * 2);
  const int panelX = (pageWidth - panelWidth) / 2;
  const int contentX = panelX + 24;
  const int contentWidth = std::max(1, panelWidth - 48);
  size_t start = 0;
  if (SETTINGS.todoSleepMode == CrossPointSettings::TODO_RANDOM && visibleCount > 0) {
    start = static_cast<size_t>(millis() % visibleCount);
  }
  constexpr int HEADER_HEIGHT = 54;
  constexpr int FOOTER_HEIGHT = 34;
  constexpr int INNER_VERTICAL_PADDING = 28;
  constexpr int ROW_GAP = 3;
  constexpr size_t MAX_VISIBLE_ROWS = 8;
  const int maxPanelHeight = std::max(1, pageHeight - OUTER_MARGIN * 2);
  const int rowHeight = std::max(42, renderer.getLineHeight(UI_10_FONT_ID) + 16);
  const int rowStep = rowHeight + ROW_GAP;
  const int rowsAvailable = std::max(
      0, (maxPanelHeight - HEADER_HEIGHT - FOOTER_HEIGHT - INNER_VERTICAL_PADDING + ROW_GAP) / rowStep);
  const size_t maxRows = std::min(MAX_VISIBLE_ROWS, static_cast<size_t>(rowsAvailable));
  const size_t wantedRows = SETTINGS.todoSleepMode == CrossPointSettings::TODO_RANDOM
                                ? std::min<size_t>(1, visibleCount)
                                : visibleCount;
  const size_t rowCount = std::min(wantedRows, maxRows);
  const size_t moreCount = SETTINGS.todoSleepMode == CrossPointSettings::TODO_RANDOM
                                ? 0
                                : visibleCount - rowCount;
  const int rowsHeight = rowCount == 0 ? renderer.getLineHeight(UI_10_FONT_ID) + 12
                                       : static_cast<int>(rowCount) * rowStep - ROW_GAP;
  const int panelHeight = std::min(
      maxPanelHeight, HEADER_HEIGHT + FOOTER_HEIGHT + INNER_VERTICAL_PADDING + rowsHeight);
  const int panelY = std::max(OUTER_MARGIN, (pageHeight - panelHeight) / 2);

  // Centered paper-like card: sharp monochrome frame, simple check rows, and
  // no bitmap assets or additional render buffers.
  renderer.fillRoundedRect(panelX, panelY, panelWidth, panelHeight, 12, Color::White);
  renderer.drawRoundedRect(panelX, panelY, panelWidth, panelHeight, 2, 12, true);
  renderer.drawText(UI_12_FONT_ID, contentX, panelY + 17, "TO-DO", true, EpdFontFamily::BOLD);
  char countSummary[32];
  snprintf(countSummary, sizeof(countSummary), "%d OPEN  /  %d DONE", openCount, completedCount);
  const int countWidth = renderer.getTextWidth(SMALL_FONT_ID, countSummary);
  if (countWidth <= contentWidth - renderer.getTextWidth(UI_12_FONT_ID, "TO-DO") - 16) {
    renderer.drawText(SMALL_FONT_ID, panelX + panelWidth - 24 - countWidth, panelY + 22,
                      countSummary, true, EpdFontFamily::REGULAR);
  }
  renderer.drawLine(contentX, panelY + HEADER_HEIGHT, panelX + panelWidth - 24, panelY + HEADER_HEIGHT);

  const int listTop = panelY + HEADER_HEIGHT + 12;
  if (visibleCount == 0) {
    const int emptyY = listTop + rowsHeight / 2;
    renderer.drawCenteredText(UI_10_FONT_ID, emptyY - 8, all.empty() ? "ALL CLEAR" : "NOTHING TO SHOW", true,
                              EpdFontFamily::BOLD);
    if (all.empty()) {
      renderer.drawCenteredText(SMALL_FONT_ID, emptyY + 18, "Nothing on your list.");
    } else if (SETTINGS.todoSleepMode == CrossPointSettings::TODO_UNCHECKED) {
      renderer.drawCenteredText(SMALL_FONT_ID, emptyY + 18, "No open tasks.");
    } else {
      renderer.drawCenteredText(SMALL_FONT_ID, emptyY + 18, "No completed tasks.");
    }
  } else {
    for (size_t row = 0; row < rowCount; ++row) {
      const ToDoItem& item = *visible[(start + row) % visibleCount];
      const int rowY = listTop + static_cast<int>(row) * rowStep;
      const int checkX = contentX;
      const int checkY = rowY + (rowHeight - 18) / 2;
      renderer.drawRoundedRect(checkX, checkY, 18, 18, 1, 3, true);
      if (item.completed) {
        renderer.drawLine(checkX + 4, checkY + 9, checkX + 7, checkY + 12, 2, true);
        renderer.drawLine(checkX + 7, checkY + 12, checkX + 14, checkY + 5, 2, true);
      }
      const int priorityWidth = item.priority ? 18 : 0;
      const int textX = checkX + 30;
      const int textWidth = std::max(1, panelX + panelWidth - 24 - priorityWidth - textX);
      const EpdFontFamily::Style textStyle = item.completed ? EpdFontFamily::REGULAR : EpdFontFamily::BOLD;
      const char* displayText = item.text.c_str();
      std::string clipped;
      if (renderer.getTextWidth(UI_10_FONT_ID, displayText, textStyle) > textWidth) {
        clipped = renderer.truncatedText(UI_10_FONT_ID, displayText, textWidth, textStyle);
        displayText = clipped.c_str();
      }
      const int textY = rowY + (rowHeight - renderer.getLineHeight(UI_10_FONT_ID)) / 2;
      renderer.drawText(UI_10_FONT_ID, textX, textY, displayText, true, textStyle);
      if (item.priority) {
        const int markX = panelX + panelWidth - 34;
        const int markY = rowY + (rowHeight - renderer.getLineHeight(SMALL_FONT_ID)) / 2 - 1;
        renderer.drawText(SMALL_FONT_ID, markX, markY, "!", true, EpdFontFamily::BOLD);
      }
      if (row + 1 < rowCount) {
        const int separatorY = rowY + rowHeight + ROW_GAP / 2;
        renderer.drawLine(contentX, separatorY, panelX + panelWidth - 24, separatorY);
      }
    }
  }

  if (moreCount > 0) {
    char moreText[24];
    snprintf(moreText, sizeof(moreText), "+ %u MORE", static_cast<unsigned>(moreCount));
    renderer.drawText(SMALL_FONT_ID, contentX, panelY + panelHeight - 25, moreText, true,
                      EpdFontFamily::BOLD);
  } else {
    renderer.drawText(SMALL_FONT_ID, contentX, panelY + panelHeight - 25, "FOLIO NOOIR", true,
                      EpdFontFamily::BOLD);
  }
  drawPreviewControls();
  displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);
}

void SleepActivity::renderFlexibleSleepScreen() const {
  constexpr size_t MAX_TODO_ITEMS = 128;
  struct CalendarData {
    bool valid = false;
    int year = 0;
    int month = 0;
    int today = 0;
    int daysInMonth = 0;
    uint32_t maximumSeconds = 0;
    uint32_t totalSeconds = 0;
    uint32_t totalPages = 0;
    uint32_t totalSessions = 0;
    uint16_t activeDays = 0;
    std::array<ReadingDayStat, 31> days{};
  };
  struct ComposerData {
    std::string bookPath;
    std::string title;
    std::string author;
    std::string coverPath;
    bool hasBook = false;
    uint8_t bookProgressPercent = 0;
    uint32_t bookReadingSeconds = 0;
    uint16_t bookReadingSessions = 0;
    bool hasRecentBook = false;
    StatisticsSnapshot statistics;
    CalendarData calendar;
    SleepClippingSnapshot clipping;
    std::array<const ToDoItem*, MAX_TODO_ITEMS> todos{};
    size_t todoCount = 0;
    int openTodos = 0;
    int completedTodos = 0;
    size_t todoStart = 0;
    uint32_t dateKey = 0;
    char dateText[16] = {};
    char timeText[16] = {};
    std::string customImagePath;
    std::string overlayPath;
  } data;

  const auto configured = normalizeSleepComposerSettings(SETTINGS.sleepBackgroundElement,
                                                          SETTINGS.sleepOverlayAElement,
                                                          SETTINGS.sleepOverlayBElement);
  const std::array<SleepComposerElement, 3> requested = {
      static_cast<SleepComposerElement>(configured.background),
      static_cast<SleepComposerElement>(configured.overlayA),
      static_cast<SleepComposerElement>(configured.overlayB),
  };

  data.bookPath = sleepBookPath();
  data.hasBook = !data.bookPath.empty();
  RecentBook recentBook;
  data.hasRecentBook = data.hasBook && recentBookForSleepPath(data.bookPath, recentBook);
  data.title = data.hasRecentBook && !recentBook.title.empty() ? recentBook.title : sleepFilename(data.bookPath);
  if (data.hasRecentBook) {
    data.author = recentBook.author;
    data.bookProgressPercent = recentBook.progressPercent;
    data.bookReadingSeconds = recentBook.readingSeconds;
    data.bookReadingSessions = recentBook.readingSessions;
  }
  if (data.hasBook) {
    data.coverPath = sleepBookCoverCachePath(data.bookPath);
    if (!Storage.exists(data.coverPath.c_str())) data.coverPath.clear();
  }

  const auto& allTodos = TODO_STORE.getItems();
  for (const auto& item : allTodos) {
    if (item.completed) ++data.completedTodos;
    else ++data.openTodos;
    const bool include = SETTINGS.todoSleepMode == CrossPointSettings::TODO_COMPLETED
                             ? item.completed
                             : SETTINGS.todoSleepMode == CrossPointSettings::TODO_UNCHECKED ? !item.completed : true;
    if (include && data.todoCount < data.todos.size()) data.todos[data.todoCount++] = &item;
  }
  if (SETTINGS.todoSleepMode == CrossPointSettings::TODO_RANDOM && data.todoCount > 0) {
    data.todoStart = static_cast<size_t>(millis() % data.todoCount);
  }

  data.dateKey = halClock.getDateKey();
  int dateYear = 0;
  int dateMonth = 0;
  int dateDay = 0;
  const bool hasDate = StatisticsDate::split(data.dateKey, dateYear, dateMonth, dateDay);
  const bool hasClock = hasDate && halClock.hasUsableTime() &&
                        halClock.formatTime(data.timeText, sizeof(data.timeText), SETTINGS.clockUtcOffsetQ,
                                            SETTINGS.clockFormat == 1);
  if (hasDate) snprintf(data.dateText, sizeof(data.dateText), "%04d-%02d-%02d", dateYear, dateMonth, dateDay);

  bool anyRandom = false;
  bool needsPngPath = false;
  bool needsClipping = false;
  for (const auto element : requested) {
    anyRandom |= element == SleepComposerElement::Random;
    needsPngPath |= element == SleepComposerElement::Random || element == SleepComposerElement::TransparentPng;
    needsClipping |= element == SleepComposerElement::Random || element == SleepComposerElement::ClippingQuote;
  }
  if (needsPngPath) data.overlayPath = findOverlayPngPath();
  if (needsClipping) data.clipping = loadSleepClippingSnapshot(true);

  SleepComposerAvailability available;
  available.customImage = hasCustomSleepImageFast();
  available.bookCover = !data.coverPath.empty();
  available.currentBook = data.hasBook;
  available.currentPage = currentBackgroundPreserved && APP_STATE.lastSleepFromReader;
  available.transparentPng = !data.overlayPath.empty();
  available.readingCalendar = hasDate;
  available.readingSummary = true;
  available.todo = data.todoCount > 0;
  available.clipping = data.clipping.valid;
  available.clockDate = hasClock;

  std::array<SleepComposerElement, 3> elements{};
  elements[0] = resolveSleepComposerElement(requested[0], SleepComposerRole::Base, available,
                                             static_cast<uint32_t>(random(0x7fffffffL)));
  elements[1] = resolveSleepComposerElement(requested[1], SleepComposerRole::OverlayPrimary, available,
                                             static_cast<uint32_t>(random(0x7fffffffL)), elements.data(), 1);
  elements[2] = resolveSleepComposerElement(requested[2], SleepComposerRole::OverlaySecondary, available,
                                             static_cast<uint32_t>(random(0x7fffffffL)), elements.data(), 2);

  const bool needsStatistics = sleepComposerNeedsStatisticsSnapshot(elements.data(), elements.size());
  if (needsStatistics) {
    StatisticsSnapshotOptions options;
    options.keepDailyHistory = elements[0] == SleepComposerElement::ReadingCalendar ||
                               elements[1] == SleepComposerElement::ReadingCalendar ||
                               elements[2] == SleepComposerElement::ReadingCalendar;
    options.keepAllBooks = false;
    options.evaluateAchievements = false;
    options.scanBookStates = false;
    data.statistics = StatisticsSnapshot::build(options);
  }

  const bool hasCalendarLayer = std::find(elements.begin(), elements.end(), SleepComposerElement::ReadingCalendar) !=
                                elements.end();
  if (hasCalendarLayer && needsStatistics) {
    auto& calendar = data.calendar;
    if (StatisticsDate::split(data.statistics.todayDateKey, calendar.year, calendar.month, calendar.today)) {
      calendar.valid = true;
      calendar.daysInMonth = StatisticsDate::daysInMonth(calendar.year, calendar.month);
      for (const auto& entry : data.statistics.days) {
        int entryYear = 0;
        int entryMonth = 0;
        int entryDay = 0;
        if (!StatisticsDate::split(entry.dateKey, entryYear, entryMonth, entryDay) || entryYear != calendar.year ||
            entryMonth != calendar.month) {
          continue;
        }
        auto& day = calendar.days[static_cast<size_t>(entryDay - 1)];
        day.dateKey = entry.dateKey;
        day.seconds = std::min(entry.seconds, UINT32_MAX - day.seconds) + day.seconds;
        day.sessions = static_cast<uint16_t>(std::min<uint32_t>(UINT16_MAX, day.sessions + entry.sessions));
        day.pagesTurned = std::min(entry.pagesTurned, UINT32_MAX - day.pagesTurned) + day.pagesTurned;
      }
      for (const auto& day : calendar.days) {
        if (!day.dateKey) continue;
        ++calendar.activeDays;
        calendar.maximumSeconds = std::max(calendar.maximumSeconds, day.seconds);
        calendar.totalSeconds = std::min(day.seconds, UINT32_MAX - calendar.totalSeconds) + calendar.totalSeconds;
        calendar.totalPages = std::min(day.pagesTurned, UINT32_MAX - calendar.totalPages) + calendar.totalPages;
        calendar.totalSessions = std::min<uint32_t>(UINT32_MAX, calendar.totalSessions + day.sessions);
      }
    }
  }

  const int pageWidth = renderer.getScreenWidth();
  const int pageHeight = renderer.getScreenHeight();
  const SleepComposerRect frame{0, 0, pageWidth, pageHeight};
  const auto drawDefault = [this]() { drawSleepDefaultArtwork(renderer, false); };
  const auto card = [this](const SleepComposerRect& rect, const bool dark = false) {
    if (dark) {
      renderer.fillRoundedRect(rect.x, rect.y, rect.width, rect.height, 10, Color::Black);
      renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, 2, 10, true);
    } else {
      renderer.fillRoundedRect(rect.x, rect.y, rect.width, rect.height, 10, Color::White);
      renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, 2, 10, true);
    }
  };
  const auto inner = [](const SleepComposerRect& rect, const int padding) {
    return SleepComposerRect{rect.x + padding, rect.y + padding, std::max(1, rect.width - padding * 2),
                             std::max(1, rect.height - padding * 2)};
  };
  const auto drawProgress = [this](const SleepComposerRect& rect, const int y, const uint8_t progress) {
    const int value = std::min<uint8_t>(progress, 100);
    renderer.drawRect(rect.x, y, rect.width, 10);
    if (value > 0 && rect.width > 4) renderer.fillRect(rect.x + 2, y + 2, (rect.width - 4) * value / 100, 6);
  };

  const auto drawCalendar = [this, &data, pageWidth, pageHeight](const SleepComposerRect& rect,
                                                                  const SleepComposerRole role) {
    const auto& calendar = data.calendar;
    if (!calendar.valid) return false;
    if (role != SleepComposerRole::Base) {
      char summary[72];
      snprintf(summary, sizeof(summary), "%04d-%02d  %ud  %s", calendar.year, calendar.month,
               static_cast<unsigned>(calendar.activeDays), sleepDuration(calendar.totalSeconds).c_str());
      renderer.drawText(UI_10_FONT_ID, rect.x, rect.y, renderer.truncatedText(UI_10_FONT_ID, summary, rect.width).c_str(),
                        true, EpdFontFamily::BOLD);
      const int barY = rect.y + renderer.getLineHeight(UI_10_FONT_ID) + 8;
      const int gap = std::max(2, rect.width / 100);
      const int barWidth = std::max(2, (rect.width - gap * 6) / 7);
      const int height = std::max(12, rect.height - (barY - rect.y) - 8);
      for (int i = 0; i < 7; ++i) {
        const uint32_t seconds = data.statistics.overview.week[static_cast<size_t>(i)].seconds;
        const int barHeight = calendar.maximumSeconds == 0
                                  ? (seconds > 0 ? height / 2 : 0)
                                  : std::max(1, static_cast<int>(static_cast<uint64_t>(seconds) * height /
                                                                 std::max<uint32_t>(1, calendar.maximumSeconds)));
        if (barHeight > 0) {
          renderer.fillRectDither(rect.x + i * (barWidth + gap), rect.y + rect.height - barHeight, barWidth,
                                  barHeight, i == 6 ? Color::Black : Color::DarkGray);
        }
      }
      return true;
    }

    const int side = std::max(16, pageWidth / 18);
    const int gridWidth = pageWidth - side * 2;
    const int cellWidth = std::max(1, gridWidth / 7);
    const int weekdayHeight = renderer.getLineHeight(SMALL_FONT_ID);
    char monthText[16];
    snprintf(monthText, sizeof(monthText), "%04d-%02d", calendar.year, calendar.month);
    renderer.drawCenteredText(UI_12_FONT_ID, 26, monthText, true, EpdFontFamily::BOLD);
    renderer.drawLine(side, 54, pageWidth - side, 54);
    static constexpr const char* weekdayLabels[] = {"M", "T", "W", "T", "F", "S", "S"};
    for (int col = 0; col < 7; ++col) {
      const int labelWidth = renderer.getTextWidth(SMALL_FONT_ID, weekdayLabels[col]);
      renderer.drawText(SMALL_FONT_ID, side + col * cellWidth + (cellWidth - labelWidth) / 2, 64,
                        weekdayLabels[col]);
    }
    const uint32_t firstDay = static_cast<uint32_t>(calendar.year * 10000 + calendar.month * 100 + 1);
    const int firstWeekday = StatisticsDate::weekdayMondayFirst(firstDay);
    const int rows = std::max(1, (firstWeekday + calendar.daysInMonth + 6) / 7);
    const int footerHeight = renderer.getLineHeight(SMALL_FONT_ID) + renderer.getLineHeight(UI_10_FONT_ID) + 24;
    const int cellHeight = std::max(18, std::min(48, (pageHeight - 118 - footerHeight) / rows));
    const int gridTop = 64 + weekdayHeight + 8;
    for (int dayNumber = 1; dayNumber <= calendar.daysInMonth; ++dayNumber) {
      const int slot = firstWeekday + dayNumber - 1;
      const int x = side + (slot % 7) * cellWidth;
      const int y = gridTop + (slot / 7) * cellHeight;
      const auto& day = calendar.days[static_cast<size_t>(dayNumber - 1)];
      if (day.seconds > 0 && calendar.maximumSeconds > 0) {
        const uint32_t intensity = static_cast<uint32_t>(static_cast<uint64_t>(day.seconds) * 100U /
                                                         calendar.maximumSeconds);
        const Color fill = intensity <= 25 ? Color::LightGray : (intensity <= 60 ? Color::DarkGray : Color::Black);
        renderer.fillRectDither(x + 2, y + 2, cellWidth - 4, cellHeight - 4, fill);
      }
      if (dayNumber == calendar.today) renderer.drawRect(x, y, cellWidth, cellHeight, 2, true);
      const std::string label = std::to_string(dayNumber);
      const int labelWidth = renderer.getTextWidth(SMALL_FONT_ID, label.c_str(), EpdFontFamily::BOLD);
      renderer.drawText(SMALL_FONT_ID, x + (cellWidth - labelWidth) / 2, y + 5, label.c_str(),
                        day.seconds > 0 && calendar.maximumSeconds > 0 &&
                            static_cast<uint64_t>(day.seconds) * 100U / calendar.maximumSeconds > 60,
                        EpdFontFamily::BOLD);
    }
    const int footerY = gridTop + rows * cellHeight + 12;
    renderer.drawLine(side, footerY - 6, pageWidth - side, footerY - 6);
    const std::string summary = sleepDuration(calendar.totalSeconds) + "  ·  " +
                                std::to_string(calendar.activeDays) + " " + tr(STR_STATS_ACTIVE_DAYS);
    renderer.drawText(UI_10_FONT_ID, side, footerY, renderer.truncatedText(UI_10_FONT_ID, summary.c_str(), gridWidth).c_str(),
                      true, EpdFontFamily::BOLD);
    const std::string details = std::to_string(calendar.totalPages) + " " + tr(STR_PAGES) + "  ·  " +
                                std::to_string(calendar.totalSessions) + " " + tr(STR_SESSIONS);
    renderer.drawText(SMALL_FONT_ID, side, footerY + renderer.getLineHeight(UI_10_FONT_ID) + 4,
                      renderer.truncatedText(SMALL_FONT_ID, details.c_str(), gridWidth).c_str());
    return true;
  };

  const auto drawElement = [this, &data, &card, &inner, &drawProgress, &drawCalendar, &drawDefault, pageWidth,
                            pageHeight](const SleepComposerElement element, const SleepComposerRole role,
                                        const SleepComposerRect& rect) {
    const bool overlay = role != SleepComposerRole::Base;
    if (element == SleepComposerElement::None) return true;
    if (element == SleepComposerElement::Dark || element == SleepComposerElement::Light ||
        element == SleepComposerElement::Blank) {
      if (overlay) {
        const bool dark = element == SleepComposerElement::Dark;
        card(rect, dark);
        if (element != SleepComposerElement::Blank) {
          const char* label = dark ? "DARK" : "LIGHT";
          renderer.drawText(UI_10_FONT_ID, rect.x + 14, rect.y + 12, label, dark, EpdFontFamily::BOLD);
        }
      } else if (element == SleepComposerElement::Dark) {
        renderer.invertScreen();
      }
      return true;
    }
    if (element == SleepComposerElement::NooirDefault) {
      if (!overlay) {
        drawDefault();
      } else {
        card(rect);
        const int logoWidth = std::min(rect.width - 20, NOOIR_LOGO_WIDTH);
        const int logoHeight = std::max(1, NOOIR_LOGO_HEIGHT * logoWidth / NOOIR_LOGO_WIDTH);
        renderer.drawImage(NooirLogo360, rect.x + (rect.width - logoWidth) / 2,
                           rect.y + (rect.height - logoHeight) / 2, logoWidth, logoHeight);
      }
      return true;
    }
    if (element == SleepComposerElement::CustomImage) {
      const SleepComposerRect imageBounds = overlay ? inner(rect, 8) : rect;
      if (overlay) card(rect);
      const bool drawn = renderCustomSleepScreenAt(&imageBounds, &data.customImagePath);
      if (!drawn) {
        if (!overlay) drawDefault();
        else {
          card(rect);
          renderer.drawCenteredText(SMALL_FONT_ID, rect.y + rect.height / 2 - 6, "IMAGE UNAVAILABLE");
        }
      } else if (SETTINGS.sleepScreenCoverFilter ==
                 CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::INVERTED_BLACK_AND_WHITE) {
        if (!overlay) renderer.invertScreen();
      }
      return drawn;
    }
    if (element == SleepComposerElement::CurrentBookCover) {
      if (overlay) card(rect);
      const SleepComposerRect imageBounds = overlay ? inner(rect, 8) : rect;
      const bool drawn = drawSleepBookCoverInBounds(data.coverPath, imageBounds, !overlay);
      if (!drawn) {
        if (!overlay) drawDefault();
        else {
          card(rect);
          renderer.drawCenteredText(SMALL_FONT_ID, rect.y + rect.height / 2 - 6, "NO COVER");
        }
      } else if (!overlay && SETTINGS.sleepScreenCoverFilter ==
                                   CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::INVERTED_BLACK_AND_WHITE) {
        renderer.invertScreen();
      }
      return drawn;
    }
    if (element == SleepComposerElement::TransparentPng) {
      if (overlay) card(rect);
      else drawDefault();
      const SleepComposerRect imageBounds = overlay ? inner(rect, 8) : rect;
      const bool drawn = !data.overlayPath.empty() && renderOverlayPngInBounds(data.overlayPath, imageBounds);
      if (!drawn) {
        if (overlay) {
          card(rect);
          renderer.drawCenteredText(SMALL_FONT_ID, rect.y + rect.height / 2 - 6, "PNG UNAVAILABLE");
        } else {
          drawDefault();
        }
      } else if (overlay) {
        renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, 2, 10, true);
      }
      return drawn;
    }

    if (overlay) card(rect);
    const SleepComposerRect content = overlay ? inner(rect, 12)
                                               : SleepComposerRect{24, 28, std::max(1, pageWidth - 48),
                                                                   std::max(1, pageHeight - 56)};
    int y = content.y;
    const int lineHeight = renderer.getLineHeight(SMALL_FONT_ID);
    const int titleLineHeight = renderer.getLineHeight(UI_12_FONT_ID);
    const auto drawClamped = [this](const int font, const int x, const int textY, const int width,
                                    const std::string& text, const bool bold = false) {
      const auto style = bold ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR;
      const std::string clipped = renderer.truncatedText(font, text.c_str(), width, style);
      renderer.drawText(font, x, textY, clipped.c_str(), true, style);
    };

    switch (element) {
      case SleepComposerElement::CurrentPage:
        renderer.drawText(UI_10_FONT_ID, content.x, y, "QUICK RESUME", true, EpdFontFamily::BOLD);
        y += renderer.getLineHeight(UI_10_FONT_ID) + 6;
        drawClamped(UI_12_FONT_ID, content.x, y, content.width, data.title, true);
        if (!overlay && !data.author.empty()) {
          y += titleLineHeight + 4;
          drawClamped(SMALL_FONT_ID, content.x, y, content.width, data.author);
        }
        return true;
      case SleepComposerElement::BookTitleAuthor:
        drawClamped(UI_12_FONT_ID, content.x, y, content.width, data.title, true);
        if (!data.author.empty() && (role != SleepComposerRole::OverlaySecondary)) {
          y += titleLineHeight + 5;
          drawClamped(SMALL_FONT_ID, content.x, y, content.width, data.author);
        }
        return true;
      case SleepComposerElement::BookProgress:
      case SleepComposerElement::BookStats: {
        const uint8_t progress = data.bookProgressPercent;
        const uint32_t seconds = data.bookReadingSeconds;
        const uint16_t sessions = data.bookReadingSessions;
        drawClamped(overlay ? UI_10_FONT_ID : UI_12_FONT_ID, content.x, y, content.width, data.title, true);
        y += (overlay ? renderer.getLineHeight(UI_10_FONT_ID) : titleLineHeight) + 7;
        char progressText[16];
        snprintf(progressText, sizeof(progressText), "%u%%", progress);
        renderer.drawText(overlay ? UI_10_FONT_ID : SLEEP_NOTOSERIF_18_FONT_ID, content.x, y, progressText, true,
                          EpdFontFamily::BOLD);
        if (element == SleepComposerElement::BookStats || role == SleepComposerRole::Base) {
          const std::string metric = sleepDuration(seconds) + "  ·  " + std::to_string(sessions) + " " +
                                     tr(STR_SESSION_PLURAL);
          drawClamped(SMALL_FONT_ID, content.x, y + (overlay ? 24 : 34), content.width, metric);
        }
        const int barY = content.y + content.height - 18;
        drawProgress(SleepComposerRect{content.x, 0, content.width, 0}, barY, progress);
        return true;
      }
      case SleepComposerElement::ReadingCalendar:
        return drawCalendar(content, role);
      case SleepComposerElement::ReadingSummary: {
        if (!overlay) {
          renderer.drawText(UI_12_FONT_ID, content.x, y, tr(STR_READING_SUMMARY_SLEEP), true,
                            EpdFontFamily::BOLD);
          y += titleLineHeight + 10;
          if (!data.title.empty()) {
            drawClamped(UI_10_FONT_ID, content.x, y, content.width, data.title, true);
            y += renderer.getLineHeight(UI_10_FONT_ID) + 8;
          }
          renderer.drawLine(content.x, y, content.x + content.width, y);
          y += 12;
          const std::string today = std::string(tr(STR_TODAY)) + "  " +
                                    sleepDuration(data.statistics.overview.todaySeconds);
          drawClamped(UI_10_FONT_ID, content.x, y, content.width, today, true);
          y += 28;
          uint32_t weekSeconds = 0;
          for (const auto& day : data.statistics.overview.week) {
            weekSeconds = std::min(day.seconds, UINT32_MAX - weekSeconds) + weekSeconds;
          }
          const std::string week = std::string(tr(STR_STATS_THIS_WEEK)) + "  " + sleepDuration(weekSeconds);
          drawClamped(UI_10_FONT_ID, content.x, y, content.width, week, true);
          y += 28;
          const std::string streak = std::string(tr(STR_STATS_CURRENT_STREAK)) + "  " +
                                     std::to_string(data.statistics.overview.currentStreak) + " d";
          drawClamped(UI_10_FONT_ID, content.x, y, content.width, streak, true);
        } else {
          char summary[96];
          snprintf(summary, sizeof(summary), "TODAY %s  ·  %lu d STREAK",
                   sleepDuration(data.statistics.overview.todaySeconds).c_str(),
                   static_cast<unsigned long>(data.statistics.overview.currentStreak));
          renderer.drawText(UI_10_FONT_ID, content.x, y, "READING SUMMARY", true, EpdFontFamily::BOLD);
          y += renderer.getLineHeight(UI_10_FONT_ID) + 8;
          drawClamped(UI_10_FONT_ID, content.x, y, content.width, summary, true);
          if (role == SleepComposerRole::OverlayPrimary) {
            const std::string retained = sleepDuration(data.statistics.overview.retainedSeconds) + " total";
            drawClamped(SMALL_FONT_ID, content.x, y + 28, content.width, retained);
          }
        }
        return true;
      }
      case SleepComposerElement::ToDo: {
        char countText[44];
        snprintf(countText, sizeof(countText), "TO-DO  %d OPEN  /  %d DONE", data.openTodos, data.completedTodos);
        drawClamped(UI_10_FONT_ID, content.x, y, content.width, countText, true);
        y += renderer.getLineHeight(UI_10_FONT_ID) + 8;
        if (data.todoCount == 0) {
          renderer.drawText(SMALL_FONT_ID, content.x, y, "Nothing on your list.");
          return true;
        }
        const size_t maxRows = role == SleepComposerRole::Base ? 7 :
                               role == SleepComposerRole::OverlayPrimary ? 2 : 1;
        const size_t rows = std::min(maxRows, data.todoCount);
        for (size_t row = 0; row < rows; ++row) {
          const ToDoItem& item = *data.todos[(data.todoStart + row) % data.todoCount];
          const int textWidth = std::max(1, content.width - 22);
          renderer.drawRoundedRect(content.x, y + 1, 14, 14, 1, 3, true);
          if (item.completed) {
            renderer.drawLine(content.x + 3, y + 8, content.x + 6, y + 11, 2, true);
            renderer.drawLine(content.x + 6, y + 11, content.x + 12, y + 4, 2, true);
          }
          drawClamped(SMALL_FONT_ID, content.x + 20, y, textWidth, item.text, !item.completed);
          y += std::max(24, lineHeight + 8);
        }
        return true;
      }
      case SleepComposerElement::ClippingQuote: {
        if (data.clipping.valid) {
          renderer.drawText(overlay ? UI_10_FONT_ID : UI_12_FONT_ID, content.x, y,
                            data.clipping.title.empty() ? "A CLIPPING" : "QUOTE", true, EpdFontFamily::BOLD);
          y += (overlay ? renderer.getLineHeight(UI_10_FONT_ID) : titleLineHeight) + 6;
          const int maxLines = role == SleepComposerRole::Base ? 8 : role == SleepComposerRole::OverlayPrimary ? 3 : 2;
          const auto lines = renderer.wrappedText(UI_10_FONT_ID, data.clipping.text.c_str(), content.width, maxLines);
          for (const auto& line : lines) {
            renderer.drawText(UI_10_FONT_ID, content.x, y, line.c_str());
            y += renderer.getLineHeight(UI_10_FONT_ID) + 3;
          }
          const std::string attribution = data.clipping.title + "  ·  p." + std::to_string(data.clipping.page);
          drawClamped(SMALL_FONT_ID, content.x, rect.y + rect.height - lineHeight - 10, content.width,
                      attribution);
          return true;
        }
        return false;
      }
      case SleepComposerElement::ClockDate:
        if (overlay) {
          renderer.drawText(UI_10_FONT_ID, content.x, y, data.timeText, true, EpdFontFamily::BOLD);
          y += renderer.getLineHeight(UI_10_FONT_ID) + 4;
          drawClamped(SMALL_FONT_ID, content.x, y, content.width, data.dateText);
        } else {
          renderer.drawCenteredText(SLEEP_NOTOSERIF_18_FONT_ID, content.y + 60, data.timeText, true,
                                    EpdFontFamily::BOLD);
          renderer.drawCenteredText(UI_12_FONT_ID, content.y + 104, data.dateText, true, EpdFontFamily::REGULAR);
          if (!data.title.empty()) {
            const std::string bookLine = "READING  ·  " + data.title;
            renderer.drawCenteredText(SMALL_FONT_ID, content.y + 150,
                                      renderer.truncatedText(SMALL_FONT_ID, bookLine.c_str(), content.width).c_str());
          }
        }
        return true;
      default:
        return false;
    }
  };

  const bool keepCurrentPage = elements[0] == SleepComposerElement::CurrentPage && currentBackgroundPreserved;
  if (!keepCurrentPage) preconditionSleepRefresh(renderer);
  renderer.setRenderMode(GfxRenderer::BW);
  bool baseDrawn = true;
  if (elements[0] == SleepComposerElement::CurrentBookCover) {
    baseDrawn = drawSleepBookCoverInBounds(data.coverPath, frame, true);
    if (!baseDrawn) drawDefault();
    else if (SETTINGS.sleepScreenCoverFilter ==
             CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::INVERTED_BLACK_AND_WHITE) renderer.invertScreen();
  } else if (elements[0] == SleepComposerElement::CustomImage) {
    baseDrawn = renderCustomSleepScreenAt(&frame, &data.customImagePath);
    if (!baseDrawn) drawDefault();
    else if (SETTINGS.sleepScreenCoverFilter ==
             CrossPointSettings::SLEEP_SCREEN_COVER_FILTER::INVERTED_BLACK_AND_WHITE) renderer.invertScreen();
  } else if (elements[0] == SleepComposerElement::TransparentPng) {
    drawDefault();
    baseDrawn = !data.overlayPath.empty() && renderOverlayPngInBounds(data.overlayPath, frame);
    if (!baseDrawn) drawDefault();
  } else if (elements[0] == SleepComposerElement::CurrentPage) {
    if (!keepCurrentPage) {
      drawDefault();
      baseDrawn = false;
    }
  } else {
    baseDrawn = drawElement(elements[0], SleepComposerRole::Base, frame);
    if (!baseDrawn) drawDefault();
  }

  std::array<SleepComposerRect, 2> occupied{};
  size_t occupiedCount = 0;
  const std::array<SleepComposerRole, 2> overlayRoles = {SleepComposerRole::OverlayPrimary,
                                                          SleepComposerRole::OverlaySecondary};
  for (size_t index = 1; index < elements.size(); ++index) {
    if (elements[index] == SleepComposerElement::None) continue;
    const auto role = overlayRoles[index - 1];
    const auto slot = chooseSleepComposerOverlaySlot(role, pageWidth, pageHeight, occupied.data(), occupiedCount);
    if (slot == SleepComposerSlot::None) continue;
    const auto rect = sleepComposerSlotRect(role, slot, pageWidth, pageHeight);
    occupied[occupiedCount++] = rect;
    bool drawn = false;
    if (elements[index] == SleepComposerElement::CurrentBookCover) {
      card(rect);
      drawn = drawSleepBookCoverInBounds(data.coverPath, inner(rect, 8), false);
      if (!drawn) {
        card(rect);
        renderer.drawCenteredText(SMALL_FONT_ID, rect.y + rect.height / 2 - 6, "NO COVER");
      }
    } else if (elements[index] == SleepComposerElement::CustomImage) {
      card(rect);
      const auto imageBounds = inner(rect, 8);
      drawn = renderCustomSleepScreenAt(&imageBounds, &data.customImagePath);
      if (!drawn) {
        card(rect);
        renderer.drawCenteredText(SMALL_FONT_ID, rect.y + rect.height / 2 - 6, "IMAGE UNAVAILABLE");
      }
    } else if (elements[index] == SleepComposerElement::TransparentPng) {
      card(rect);
      const auto imageBounds = inner(rect, 8);
      drawn = !data.overlayPath.empty() && renderOverlayPngInBounds(data.overlayPath, imageBounds);
      if (!drawn) {
        card(rect);
        renderer.drawCenteredText(SMALL_FONT_ID, rect.y + rect.height / 2 - 6, "PNG UNAVAILABLE");
      } else {
        renderer.drawRoundedRect(rect.x, rect.y, rect.width, rect.height, 2, 10, true);
      }
    } else {
      drawn = drawElement(elements[index], role, rect);
      if (!drawn) {
        card(rect);
        renderer.drawCenteredText(SMALL_FONT_ID, rect.y + rect.height / 2 - 6, "NO DATA");
      }
    }
  }

  renderer.setRenderMode(GfxRenderer::BW);
  drawPreviewControls();
  displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);
}

void SleepActivity::renderLastScreenSleepScreen() const {
  const auto pageHeight = renderer.getScreenHeight();
  renderer.drawImage(MoonIcon, 0, pageHeight - MOONICON_HEIGHT, MOONICON_WIDTH, MOONICON_HEIGHT);
  // Quick Resume deliberately keeps the reader page; use only the driver
  // shutdown fix here, not the full pre-clear sequence.
  drawPreviewControls();
  displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);
}

void SleepActivity::renderBlankSleepScreen() const {
  preconditionSleepRefresh(renderer);
  drawPreviewControls();
  displaySleepFrame(renderer, HalDisplay::HALF_REFRESH, !preview);
}
