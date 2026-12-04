#include "S3NativeFontFamily.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <new>

#include "FreeInkFontMemory.h"

S3NativeFontFamily::~S3NativeFontFamily() {
  ready_ = false;
  const auto cacheStats = glyphCache_.stats();
  if (glyphCache_.enabled()) {
    LOG_INF("NATFONT", "glyph_cache bytes=%u slots=%u occupied=%u hits=%u misses=%u inserts=%u evictions=%u",
            static_cast<unsigned>(S3NativeGlyphCache::kArenaBytes), static_cast<unsigned>(glyphCache_.capacity()),
            static_cast<unsigned>(cacheStats.occupied), static_cast<unsigned>(cacheStats.hits),
            static_cast<unsigned>(cacheStats.misses), static_cast<unsigned>(cacheStats.inserts),
            static_cast<unsigned>(cacheStats.evictions));
  }
  for (auto& adapter : adapters_) adapter.reset();
  for (auto& face : faces_) face.deinit();
  freeink_memory::releaseGlyphWorkspace(glyphWorkspace_);
  glyphWorkspace_ = nullptr;
  glyphCache_.reset();
  freeink_memory::releaseGlyphBitmapCache(glyphCacheArena_);
  glyphCacheArena_ = nullptr;
  if (source_) source_->close();
}

unsigned long S3NativeFontFamily::readAt(void* context, const unsigned long offset, unsigned char* buffer,
                                        const unsigned long count) {
  auto* self = static_cast<S3NativeFontFamily*>(context);
  if (!self || !self->source_ || !self->source_->isOpen() || !buffer || offset >= self->fileSize_) return 0;
  const unsigned long remaining = self->fileSize_ - offset;
  const unsigned long boundedCount = count < remaining ? count : remaining;
  if (!self->source_->seek64(offset)) return 0;
  const int bytesRead = self->source_->read(buffer, boundedCount);
  return bytesRead > 0 ? static_cast<unsigned long>(bytesRead) : 0;
}

bool S3NativeFontFamily::loadGlyphMetrics(void*, freeink::font::RasterFont& font, const uint32_t codepoint,
                                          const uint16_t pixelSize, uint8_t, EpdGlyph& out) {
  // Every face registered in this chain is an FtFont owned by this class.
  // FreeType's outline metrics provide bearings and advance without rendering
  // or packing the bitmap, which keeps EPUB line breaking from rasterizing each
  // character repeatedly.
  auto& face = static_cast<freeink::font::FtFont&>(font);
  freeink::font::FtFont::GlyphMetrics metrics{};
  if (!face.metrics26_6(codepoint, static_cast<uint32_t>(pixelSize) * 64u, metrics) ||
      metrics.width > std::numeric_limits<uint8_t>::max() ||
      metrics.height > std::numeric_limits<uint8_t>::max()) {
    return false;
  }

  const int64_t advanceFixed = std::max<int64_t>(0, (static_cast<int64_t>(metrics.advance26_6) + 2) / 4);
  out.width = static_cast<uint8_t>(metrics.width);
  out.height = static_cast<uint8_t>(metrics.height);
  out.advanceX = static_cast<uint16_t>(std::min<int64_t>(advanceFixed, std::numeric_limits<uint16_t>::max()));
  out.left = metrics.left;
  out.top = metrics.top;
  out.dataLength = 0;
  out.dataOffset = 0;
  return true;
}

bool S3NativeFontFamily::load(const char* path, const uint8_t pointSize, const bool enableGlyphCache) {
  ready_ = false;
  if (!path || !*path || pointSize == 0 || !freeink_memory::reserveAwareAllocatorInstalled()) return false;
  glyphCacheRequested_ = enableGlyphCache;

  source_.reset(new (std::nothrow) HalFile(Storage.open(path)));
  if (!source_ || !source_->isOpen()) {
    LOG_ERR("NATFONT", "Unable to open native font file");
    return false;
  }

  const uint64_t size64 = source_->fileSize64();
  if (size64 < 12 || size64 > kMaximumFontFileBytes ||
      size64 > std::numeric_limits<unsigned long>::max()) {
    LOG_ERR("NATFONT", "Rejected native font size=%llu max=%llu", static_cast<unsigned long long>(size64),
            static_cast<unsigned long long>(kMaximumFontFileBytes));
    return false;
  }
  fileSize_ = static_cast<unsigned long>(size64);

  freeink::font::FtFont::FaceInfo info{};
  char familyName[64]{};
  const auto inspected = freeink::font::FtFont::inspectStream(&S3NativeFontFamily::readAt, this, fileSize_, info,
                                                              familyName, sizeof(familyName));
  if (inspected != freeink::font::FtFont::InspectResult::Ok) {
    LOG_ERR("NATFONT", "Unsupported or unreadable native font (%u)", static_cast<unsigned>(inspected));
    return false;
  }

  // Cheap stable cache identity: include the family path, file size, FAT time,
  // and both ends of the file without rescanning a potentially large CJK font.
  uint16_t modifiedDate = 0;
  uint16_t modifiedTime = 0;
  source_->getModifyDateTime(&modifiedDate, &modifiedTime);
  uint8_t sample[512]{};
  uint32_t hash = 2166136261u;
  const auto hashBytes = [&hash](const uint8_t* bytes, const size_t count) {
    for (size_t i = 0; i < count; ++i) {
      hash ^= bytes[i];
      hash *= 16777619u;
    }
  };
  hashBytes(reinterpret_cast<const uint8_t*>(path), std::strlen(path));
  hashBytes(reinterpret_cast<const uint8_t*>(&size64), sizeof(size64));
  hashBytes(reinterpret_cast<const uint8_t*>(&modifiedDate), sizeof(modifiedDate));
  hashBytes(reinterpret_cast<const uint8_t*>(&modifiedTime), sizeof(modifiedTime));
  if (source_->seek64(0)) {
    const int bytes = source_->read(sample, sizeof(sample));
    if (bytes > 0) hashBytes(sample, static_cast<size_t>(bytes));
  }
  if (size64 > sizeof(sample) && source_->seek64(size64 - sizeof(sample))) {
    const int bytes = source_->read(sample, sizeof(sample));
    if (bytes > 0) hashBytes(sample, static_cast<size_t>(bytes));
  }
  contentFingerprint_ = hash;

  // The existing Nooir converter treats font names as points at 150 DPI.
  // FreeInk takes pixels, so retain that physical-size convention while using
  // one scalable face for Reader's four built-in size choices.
  const uint32_t pixelSize = (static_cast<uint32_t>(pointSize) * 150u + 36u) / 72u;
  if (pixelSize == 0 || pixelSize > std::numeric_limits<uint16_t>::max()) return false;
  pointSize_ = pointSize;
  pixelSize_ = static_cast<uint16_t>(pixelSize);

  glyphWorkspace_ = static_cast<uint8_t*>(freeink_memory::allocateGlyphWorkspace(kGlyphWorkspaceBytes));
  if (!glyphWorkspace_) {
    LOG_ERR("NATFONT", "No bounded glyph workspace; retaining built-in/cpfont fallback");
    return false;
  }

  for (size_t i = 0; i < faces_.size(); ++i) {
    auto& face = faces_[i];
    face.setGsubByteBudget(kGsubByteBudget);
    face.setGposByteBudget(kGposByteBudget);
    if (!face.initStream(&S3NativeFontFamily::readAt, this, fileSize_, pixelSize_, weightForFace(i), italicForFace(i))) {
      LOG_ERR("NATFONT", "FreeType face initialization failed style=%u error=%d",
              static_cast<unsigned>(styleForFace(i)), face.lastInitError());
      return false;
    }
    if (!chain_.add(&face, styleForFace(i))) {
      LOG_ERR("NATFONT", "Could not register FreeInk face style=%u", static_cast<unsigned>(styleForFace(i)));
      return false;
    }
  }

  glyphCacheArena_ = glyphCacheRequested_
      ? static_cast<uint8_t*>(freeink_memory::allocateGlyphBitmapCache(S3NativeGlyphCache::kArenaBytes))
      : nullptr;
  glyphCache_.reset(glyphCacheArena_, glyphCacheArena_ ? S3NativeGlyphCache::kArenaBytes : 0);
  if (glyphCache_.enabled()) {
    LOG_INF("NATFONT", "glyph_cache enabled bytes=%u slots=%u",
            static_cast<unsigned>(S3NativeGlyphCache::kArenaBytes),
            static_cast<unsigned>(glyphCache_.capacity()));
  } else if (glyphCacheRequested_) {
    LOG_INF("NATFONT", "glyph_cache disabled reason=psram_reserve_unavailable");
  } else {
    LOG_INF("NATFONT", "glyph_cache disabled reason=low_frequency_ui_role");
  }

  for (size_t i = 0; i < adapters_.size(); ++i) {
    adapters_[i].reset(new (std::nothrow) FreeInkRasterEpdAdapter(
        chain_, pixelSize_, styleForFace(i), glyphWorkspace_, kGlyphWorkspaceBytes,
        &S3NativeFontFamily::loadGlyphMetrics, this, glyphCache_.enabled() ? &glyphCache_ : nullptr));
    if (!adapters_[i]) return false;
  }

  ready_ = true;
  LOG_INF("NATFONT", "Loaded family=%s point=%u pixel=%u bytes=%lu styles=4 gsub_budget=%u gpos_budget=%u",
          familyName, static_cast<unsigned>(pointSize_), static_cast<unsigned>(pixelSize_), fileSize_,
          static_cast<unsigned>(kGsubByteBudget), static_cast<unsigned>(kGposByteBudget));
  return true;
}

EpdFontFamily S3NativeFontFamily::epdFamily() const {
  if (!ready_) return EpdFontFamily(nullptr);
  return EpdFontFamily(&adapters_[0]->epdFont(), &adapters_[1]->epdFont(), &adapters_[2]->epdFont(),
                       &adapters_[3]->epdFont());
}

#endif  // FREEINK_CAP_NATIVE_FONTS
