#include "S3NativeFontFamily.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <utility>

#include "FreeInkFontMemory.h"
#include "SdCardFontRegistry.h"

namespace {
class HalStorageFontSource final : public S3NativeFontSource {
 public:
  explicit HalStorageFontSource(const char* path) : path_(path ? path : "") {
    if (path_.empty()) return;
    file_.reset(new (std::nothrow) HalFile(Storage.open(path_.c_str())));
    if (!file_ || !file_->isOpen()) {
      file_.reset();
      return;
    }
    size_ = file_->fileSize64();
    uint16_t modifiedDate = 0;
    uint16_t modifiedTime = 0;
    file_->getModifyDateTime(&modifiedDate, &modifiedTime);
    identity_ = 2166136261u;
    const auto hashBytes = [this](const uint8_t* bytes, const size_t count) {
      for (size_t i = 0; i < count; ++i) {
        identity_ ^= bytes[i];
        identity_ *= 16777619u;
      }
    };
    hashBytes(reinterpret_cast<const uint8_t*>(path_.data()), path_.size());
    hashBytes(reinterpret_cast<const uint8_t*>(&size_), sizeof(size_));
    hashBytes(reinterpret_cast<const uint8_t*>(&modifiedDate), sizeof(modifiedDate));
    hashBytes(reinterpret_cast<const uint8_t*>(&modifiedTime), sizeof(modifiedTime));
  }

  bool valid() const { return file_ && file_->isOpen(); }
  uint64_t size() const override { return size_; }
  uint32_t stableIdentity() const override { return identity_; }
  unsigned long readAt(const unsigned long offset, unsigned char* buffer, const unsigned long count) override {
    if (!valid() || !buffer || offset >= size_) return 0;
    const unsigned long remaining = static_cast<unsigned long>(size_ - offset);
    const unsigned long boundedCount = count < remaining ? count : remaining;
    if (!file_->seek64(offset)) return 0;
    const int bytesRead = file_->read(buffer, boundedCount);
    return bytesRead > 0 ? static_cast<unsigned long>(bytesRead) : 0;
  }

 private:
  std::string path_;
  std::unique_ptr<HalFile> file_;
  uint64_t size_ = 0;
  uint32_t identity_ = 0;
};

bool matchesStaticStyleFamilyName(const char* expectedFamilyName, const char* actualFamilyName, const size_t style,
                                  bool& italicFromLegacyFamilySuffix) {
  italicFromLegacyFamilySuffix = false;
  if (!expectedFamilyName || !actualFamilyName) return false;
  if (std::strcmp(expectedFamilyName, actualFamilyName) == 0) return true;

  // Some static faces put their style suffix in the legacy OpenType family
  // name (name ID 1) while retaining the common typographic family (name ID
  // 16). FreeType exposes the legacy name here, so accept only the suffix that
  // matches the already validated face slot and weight/italic metadata below.
  constexpr const char* kStyleSuffixes[] = {nullptr, " Bold", " Italic", " Bold Italic"};
  const char* suffix = style < 4 ? kStyleSuffixes[style] : nullptr;
  if (!suffix || std::string(expectedFamilyName) + suffix != actualFamilyName) return false;
  italicFromLegacyFamilySuffix = style == 2 || style == 3;
  return true;
}
}  // namespace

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
  activeStaticFace_.deinit();
  source_.reset();
  freeink_memory::releaseGlyphWorkspace(glyphWorkspace_);
  glyphWorkspace_ = nullptr;
  glyphCache_.reset();
  freeink_memory::releaseGlyphBitmapCache(glyphCacheArena_);
  glyphCacheArena_ = nullptr;
}

unsigned long S3NativeFontFamily::readAt(void* context, const unsigned long offset, unsigned char* buffer,
                                         const unsigned long count) {
  auto* self = static_cast<S3NativeFontFamily*>(context);
  if (!self || !self->source_) return 0;
  return self->source_->readAt(offset, buffer, count);
}

bool S3NativeFontFamily::loadGlyphMetrics(void* context, freeink::font::RasterFont& font, const uint32_t codepoint,
                                          const uint16_t pixelSize, uint8_t, EpdGlyph& out) {
  // Static multi-file families route each style proxy to the one active
  // streamed face. Single-source variable fonts retain their four-face chain.
  auto* self = static_cast<S3NativeFontFamily*>(context);
  freeink::font::FtFont* face = nullptr;
  if (self && self->staticStyleSet_) {
    auto& proxy = static_cast<StaticStyleProxy&>(font);
    if (!self->activateStaticStyle(proxy.style())) return false;
    face = &self->activeStaticFace_;
  } else {
    face = &static_cast<freeink::font::FtFont&>(font);
  }
  freeink::font::FtFont::GlyphMetrics metrics{};
  if (!face->metrics26_6(codepoint, static_cast<uint32_t>(pixelSize) * 64u, metrics) ||
      metrics.width > std::numeric_limits<uint8_t>::max() || metrics.height > std::numeric_limits<uint8_t>::max()) {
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
  auto source = std::unique_ptr<HalStorageFontSource>(new (std::nothrow) HalStorageFontSource(path));
  if (!source || !source->valid()) {
    LOG_ERR("NATFONT", "Unable to open native font file");
    return false;
  }
  return load(std::move(source), pointSize, enableGlyphCache);
}

bool S3NativeFontFamily::load(std::unique_ptr<S3NativeFontSource> source, const uint8_t pointSize,
                              const bool enableGlyphCache) {
  ready_ = false;
  if (!source || pointSize == 0 || !freeink_memory::reserveAwareAllocatorInstalled()) return false;
  glyphCacheRequested_ = enableGlyphCache;
  source_ = std::move(source);
  const uint64_t size64 = source_->size();
  if (size64 < 12 || size64 > kMaximumFontFileBytes || size64 > std::numeric_limits<unsigned long>::max()) {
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
  uint8_t sample[512]{};
  uint32_t hash = 2166136261u;
  const auto hashBytes = [&hash](const uint8_t* bytes, const size_t count) {
    for (size_t i = 0; i < count; ++i) {
      hash ^= bytes[i];
      hash *= 16777619u;
    }
  };
  const uint32_t sourceIdentity = source_->stableIdentity();
  hashBytes(reinterpret_cast<const uint8_t*>(&sourceIdentity), sizeof(sourceIdentity));
  hashBytes(reinterpret_cast<const uint8_t*>(&size64), sizeof(size64));
  const unsigned long startBytes = source_->readAt(0, sample, sizeof(sample));
  if (startBytes > 0) hashBytes(sample, static_cast<size_t>(startBytes));
  if (size64 > sizeof(sample)) {
    const unsigned long endBytes =
        source_->readAt(static_cast<unsigned long>(size64 - sizeof(sample)), sample, sizeof(sample));
    if (endBytes > 0) hashBytes(sample, static_cast<size_t>(endBytes));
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
    if (!face.initStream(&S3NativeFontFamily::readAt, this, fileSize_, pixelSize_, weightForFace(i),
                         italicForFace(i))) {
      LOG_ERR("NATFONT", "FreeType face initialization failed style=%u error=%d",
              static_cast<unsigned>(styleForFace(i)), face.lastInitError());
      return false;
    }
    if (!chain_.add(&face, styleForFace(i))) {
      LOG_ERR("NATFONT", "Could not register FreeInk face style=%u", static_cast<unsigned>(styleForFace(i)));
      return false;
    }
  }

  glyphCacheArena_ =
      glyphCacheRequested_
          ? static_cast<uint8_t*>(freeink_memory::allocateGlyphBitmapCache(S3NativeGlyphCache::kArenaBytes))
          : nullptr;
  glyphCache_.reset(glyphCacheArena_, glyphCacheArena_ ? S3NativeGlyphCache::kArenaBytes : 0);
  if (glyphCache_.enabled()) {
    LOG_INF("NATFONT", "glyph_cache enabled bytes=%u slots=%u", static_cast<unsigned>(S3NativeGlyphCache::kArenaBytes),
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
  LOG_INF("NATFONT", "Loaded family=%s point=%u pixel=%u bytes=%lu styles=4 gsub_budget=%u gpos_budget=%u", familyName,
          static_cast<unsigned>(pointSize_), static_cast<unsigned>(pixelSize_), fileSize_,
          static_cast<unsigned>(kGsubByteBudget), static_cast<unsigned>(kGposByteBudget));
  return true;
}

bool S3NativeFontFamily::initializeGlyphResources(const uint8_t pointSize, const bool enableGlyphCache) {
  if (pointSize < 8 || pointSize > 22 || !freeink_memory::reserveAwareAllocatorInstalled()) return false;
  glyphCacheRequested_ = enableGlyphCache;
  const uint32_t pixelSize = (static_cast<uint32_t>(pointSize) * 150u + 36u) / 72u;
  if (pixelSize == 0 || pixelSize > std::numeric_limits<uint16_t>::max()) return false;
  pointSize_ = pointSize;
  pixelSize_ = static_cast<uint16_t>(pixelSize);

  glyphWorkspace_ = static_cast<uint8_t*>(freeink_memory::allocateGlyphWorkspace(kGlyphWorkspaceBytes));
  if (!glyphWorkspace_) {
    LOG_ERR("NATFONT", "No bounded glyph workspace; retaining built-in/cpfont fallback");
    return false;
  }
  glyphCacheArena_ =
      glyphCacheRequested_
          ? static_cast<uint8_t*>(freeink_memory::allocateGlyphBitmapCache(S3NativeGlyphCache::kArenaBytes))
          : nullptr;
  glyphCache_.reset(glyphCacheArena_, glyphCacheArena_ ? S3NativeGlyphCache::kArenaBytes : 0);
  if (glyphCache_.enabled()) {
    LOG_INF("NATFONT", "glyph_cache enabled bytes=%u slots=%u", static_cast<unsigned>(S3NativeGlyphCache::kArenaBytes),
            static_cast<unsigned>(glyphCache_.capacity()));
  } else if (glyphCacheRequested_) {
    LOG_INF("NATFONT", "glyph_cache disabled reason=psram_reserve_unavailable");
  } else {
    LOG_INF("NATFONT", "glyph_cache disabled reason=low_frequency_ui_role");
  }
  return true;
}

bool S3NativeFontFamily::initializeStaticStyleSet(const std::array<std::string, 4>& paths) {
  staticStylePaths_ = paths;
  uint32_t fingerprint = 2166136261u;
  const auto hashBytes = [&fingerprint](const uint8_t* bytes, const size_t count) {
    for (size_t i = 0; i < count; ++i) {
      fingerprint ^= bytes[i];
      fingerprint *= 16777619u;
    }
  };
  uint8_t sample[512]{};
  char expectedFamilyName[64]{};
  for (size_t style = 0; style < staticStylePaths_.size(); ++style) {
    if (staticStylePaths_[style].empty()) return false;
    auto source = std::unique_ptr<HalStorageFontSource>(new (std::nothrow)
                                                            HalStorageFontSource(staticStylePaths_[style].c_str()));
    if (!source || !source->valid()) return false;
    const uint64_t size = source->size();
    if (size < 12 || size > kMaximumFontFileBytes || size > std::numeric_limits<unsigned long>::max()) return false;
    freeink::font::FtFont::FaceInfo info{};
    char actualFamilyName[sizeof(expectedFamilyName)]{};
    const auto inspect = freeink::font::FtFont::inspectStream(
        [](void* context, unsigned long offset, unsigned char* buffer, unsigned long count) {
          return static_cast<HalStorageFontSource*>(context)->readAt(offset, buffer, count);
        },
        source.get(), static_cast<unsigned long>(size), info, actualFamilyName, sizeof(actualFamilyName));
    if (inspect != freeink::font::FtFont::InspectResult::Ok) return false;
    if (info.familyLength >= sizeof(expectedFamilyName)) return false;
    bool italicFromLegacyFamilySuffix = false;
    if (style == 0) {
      std::copy_n(actualFamilyName, sizeof(expectedFamilyName), expectedFamilyName);
    } else if (!matchesStaticStyleFamilyName(expectedFamilyName, actualFamilyName, style,
                                             italicFromLegacyFamilySuffix)) {
      LOG_ERR("NATFONT", "Native style family name mismatch style=%u path=%s", static_cast<unsigned>(style),
              staticStylePaths_[style].c_str());
      return false;
    }
    const bool shouldBold = style == 1 || style == 3;
    const bool shouldItalic = style == 2 || style == 3;
    const size_t slash = staticStylePaths_[style].find_last_of('/');
    const char* filename = staticStylePaths_[style].c_str() + (slash == std::string::npos ? 0 : slash + 1);
    const bool filenameConfirmsStyle =
        sd_card_font_registry::nativeStyleIndex(expectedFamilyName, filename) == static_cast<int>(style);
    const bool italicMatches =
        info.italic == shouldItalic || (shouldItalic && (italicFromLegacyFamilySuffix || filenameConfirmsStyle));
    if ((info.weight >= 600) != shouldBold || !italicMatches) {
      LOG_ERR("NATFONT", "Native style file metadata mismatch style=%u path=%s weight=%u italic=%u",
              static_cast<unsigned>(style), staticStylePaths_[style].c_str(), static_cast<unsigned>(info.weight),
              static_cast<unsigned>(info.italic));
      return false;
    }
    const uint32_t identity = source->stableIdentity();
    const uint8_t styleIndex = static_cast<uint8_t>(style);
    hashBytes(&styleIndex, sizeof(styleIndex));
    hashBytes(reinterpret_cast<const uint8_t*>(&identity), sizeof(identity));
    hashBytes(reinterpret_cast<const uint8_t*>(&size), sizeof(size));
    const unsigned long startRead = source->readAt(0, sample, sizeof(sample));
    if (startRead != sizeof(sample)) return false;
    hashBytes(sample, startRead);
    if (size > sizeof(sample)) {
      const unsigned long endRead =
          source->readAt(static_cast<unsigned long>(size - sizeof(sample)), sample, sizeof(sample));
      if (endRead != sizeof(sample)) return false;
      hashBytes(sample, endRead);
    }
  }
  contentFingerprint_ = fingerprint;
  staticStyleSet_ = true;
  for (size_t style = 0; style < staticStyleProxies_.size(); ++style) {
    staticStyleProxies_[style] = StaticStyleProxy(this, static_cast<uint8_t>(style));
  }
  return true;
}

bool S3NativeFontFamily::loadStyleSet(const std::array<std::string, 4>& paths, const uint8_t pointSize,
                                      const bool enableGlyphCache) {
  ready_ = false;
  if (!initializeGlyphResources(pointSize, enableGlyphCache) || !initializeStaticStyleSet(paths) ||
      !activateStaticStyle(0)) {
    return false;
  }
  for (size_t style = 0; style < adapters_.size(); ++style) {
    adapters_[style].reset(new (std::nothrow) FreeInkRasterEpdAdapter(
        staticStyleProxies_[style], pixelSize_, styleForFace(style), glyphWorkspace_, kGlyphWorkspaceBytes,
        &S3NativeFontFamily::loadGlyphMetrics, this, glyphCache_.enabled() ? &glyphCache_ : nullptr));
    if (!adapters_[style]) return false;
  }
  ready_ = true;
  LOG_INF("NATFONT", "Loaded static style family point=%u resident_faces=1 styles=4 cache_bytes=%u",
          static_cast<unsigned>(pointSize_),
          static_cast<unsigned>(glyphCache_.enabled() ? S3NativeGlyphCache::kArenaBytes : 0));
  return true;
}

bool S3NativeFontFamily::activateStaticStyle(const uint8_t style) {
  if (!staticStyleSet_ || style >= staticStylePaths_.size()) return false;
  if (activeStaticStyle_ == style && activeStaticFace_.ready()) return true;
  activeStaticFace_.deinit();
  source_.reset();
  activeStaticStyle_ = 0xFF;
  auto source =
      std::unique_ptr<HalStorageFontSource>(new (std::nothrow) HalStorageFontSource(staticStylePaths_[style].c_str()));
  if (!source || !source->valid()) return false;
  const uint64_t size = source->size();
  if (size < 12 || size > kMaximumFontFileBytes || size > std::numeric_limits<unsigned long>::max()) return false;
  source_ = std::move(source);
  fileSize_ = static_cast<unsigned long>(size);
  activeStaticFace_.setGsubByteBudget(kGsubByteBudget);
  activeStaticFace_.setGposByteBudget(kGposByteBudget);
  if (!activeStaticFace_.initStream(&S3NativeFontFamily::readAt, this, fileSize_, pixelSize_, 400, false)) {
    source_.reset();
    return false;
  }
  activeStaticStyle_ = style;
  return true;
}

bool S3NativeFontFamily::StaticStyleProxy::hasGlyph(const uint32_t codepoint) const {
  return owner_ && owner_->activateStaticStyle(style_) && owner_->activeStaticFace_.hasGlyph(codepoint);
}

int16_t S3NativeFontFamily::StaticStyleProxy::advance(const uint32_t codepoint, const uint16_t sizePx, const uint8_t) {
  return owner_ && owner_->activateStaticStyle(style_)
             ? owner_->activeStaticFace_.advance(codepoint, sizePx, freeink::font::StyleNone)
             : 0;
}

int16_t S3NativeFontFamily::StaticStyleProxy::lineHeight(const uint16_t sizePx) {
  return owner_ && owner_->activateStaticStyle(style_) ? owner_->activeStaticFace_.lineHeight(sizePx) : sizePx;
}

int16_t S3NativeFontFamily::StaticStyleProxy::ascent(const uint16_t sizePx) {
  return owner_ && owner_->activateStaticStyle(style_) ? owner_->activeStaticFace_.ascent(sizePx) : sizePx;
}

int16_t S3NativeFontFamily::StaticStyleProxy::kerning(const uint32_t left, const uint32_t right, const uint16_t sizePx,
                                                      const uint8_t) {
  return owner_ && owner_->activateStaticStyle(style_)
             ? owner_->activeStaticFace_.kerning(left, right, sizePx, freeink::font::StyleNone)
             : 0;
}

uint32_t S3NativeFontFamily::StaticStyleProxy::ligature(const uint32_t left, const uint32_t right, const uint8_t) {
  return owner_ && owner_->activateStaticStyle(style_)
             ? owner_->activeStaticFace_.ligature(left, right, freeink::font::StyleNone)
             : 0;
}

const freeink::font::GlyphBitmap* S3NativeFontFamily::StaticStyleProxy::rasterize(const uint32_t codepoint,
                                                                                  const uint16_t sizePx) {
  return owner_ && owner_->activateStaticStyle(style_) ? owner_->activeStaticFace_.rasterize(codepoint, sizePx)
                                                       : nullptr;
}

EpdFontFamily S3NativeFontFamily::epdFamily() const {
  if (!ready_) return EpdFontFamily(nullptr);
  return EpdFontFamily(&adapters_[0]->epdFont(), &adapters_[1]->epdFont(), &adapters_[2]->epdFont(),
                       &adapters_[3]->epdFont());
}

#endif  // FREEINK_CAP_NATIVE_FONTS
