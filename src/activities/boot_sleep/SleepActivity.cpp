Warning: truncated output (original token count: 39624)
Total output lines: 3267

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
      // The sample index is uint8_t, so all accesses stay within that buffer.
      // cppcheck-suppress objectIndex
      const uint8_t* p = &draw.pPalette[index * 3];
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
      rende…23624 tokens truncated… = panelX + panelWidth - 34;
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
        renderer.drawText(overlay ? UI_10_FONT_ID : NOTOSERIF_18_FONT_ID, content.x, y, progressText, true,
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
          renderer.drawCenteredText(NOTOSERIF_18_FONT_ID, content.y + 60, data.timeText, true,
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
