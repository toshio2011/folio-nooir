#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

#include "Epub/ReaderRenderSpec.h"
#include "EpubPublisherFontDeviceAdapter.h"
#include "ReaderRenderBudget.h"

namespace epub_publisher_font_catalog {

// These limits are tied to the current Reader budget, not guessed per feature:
// 16-byte spans x 64 = 1 KiB; 64 block ranges (384 B) and 64 transient
// FaceIds (512 B) keep the lazy page cache below the existing 2 KiB allocation
// reserve. One block that exceeds its 8-run limit falls back as a whole.
inline constexpr size_t kPublisherCssRunsPerBlock = 8;
inline constexpr size_t kPublisherCssRunsPerPage = 64;
inline constexpr size_t kPublisherCssBlocksPerPage = 64;
inline constexpr size_t kPublisherCssSpanStorageBytes = kPublisherCssRunsPerPage * 16;
inline constexpr size_t kPublisherCssResolvedFaceBytes = kPublisherCssRunsPerPage * sizeof(FaceId);
inline constexpr size_t kPublisherCssBlockRangeBytes = kPublisherCssBlocksPerPage * 6;

struct CssRunSpan {
  FamilyId familyId = 0;
  uint16_t firstWord = 0;
  uint16_t wordCount = 0;
  uint16_t cssWeight = 400;
  uint8_t cssStyle = 0;
  uint8_t reserved = 0;
};
static_assert(sizeof(CssRunSpan) == 16, "CSS run spans must remain compact");

struct CssBlockRunRange {
  uint16_t blockId = 0;
  uint16_t firstSpan = 0;
  uint16_t spanCount = 0;
};

// FaceId is deliberately excluded: this is the stable layout/cache identity.
// Publication and catalog generations/content identity invalidate cached runs;
// schema/profile/family/layout changes invalidate layout itself.
inline constexpr uint8_t kPublisherNativeFontProfile = 1u << 0;

struct ReaderFontCacheIdentity {
  uint16_t schemaVersion = 1;
  uint8_t profileFlags = 0;
  uint8_t fontPointSize = 0;
  FamilyId persistedFamilyId = 0;
  int32_t bitmapFontId = 0;
  uint16_t viewportWidth = 0;
  uint16_t viewportHeight = 0;
  uint32_t lineCompressionBits = 0;
  uint8_t readerFlags = 0;  // extra paragraph, hyphenation, embedded CSS, focus, forced indents
  uint8_t paragraphAlignment = 0;
  uint8_t imageRendering = 0;
  uint8_t wordSpacing = 0;
  int8_t characterSpacing = 0;
  uint64_t publicationContentIdentity = 0;
  uint64_t publicationGeneration = 0;
  uint64_t catalogGeneration = 0;

  static uint32_t stableFloatBits(float value) {
    uint32_t bits = 0;
    static_assert(sizeof(bits) == sizeof(value), "line compression must be a 32-bit float");
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
  }

  static ReaderFontCacheIdentity fromReaderRenderSpec(uint16_t schema, uint8_t profile, uint8_t pointSize,
                                                       FamilyId familyId, uint64_t publicationIdentity,
                                                       uint64_t publicationGeneration, uint64_t catalogGeneration,
                                                       const ReaderRenderSpec& spec) {
    ReaderFontCacheIdentity identity;
    identity.schemaVersion = schema;
    identity.profileFlags = profile;
    identity.fontPointSize = pointSize;
    identity.persistedFamilyId = familyId;
    identity.bitmapFontId = spec.fontId;
    identity.viewportWidth = spec.viewportWidth;
    identity.viewportHeight = spec.viewportHeight;
    identity.lineCompressionBits = stableFloatBits(spec.lineCompression);
    identity.readerFlags = static_cast<uint8_t>((spec.extraParagraphSpacing ? 1u : 0u) |
                                                 (spec.hyphenationEnabled ? 2u : 0u) |
                                                 (spec.embeddedStyle ? 4u : 0u) |
                                                 (spec.focusReadingEnabled ? 8u : 0u) |
                                                 (spec.forceParagraphIndents ? 16u : 0u));
    identity.paragraphAlignment = spec.paragraphAlignment;
    identity.imageRendering = spec.imageRendering;
    identity.wordSpacing = spec.wordSpacing;
    identity.characterSpacing = spec.characterSpacing;
    identity.publicationContentIdentity = publicationIdentity;
    identity.publicationGeneration = publicationGeneration;
    identity.catalogGeneration = catalogGeneration;
    return identity;
  }

  bool operator==(const ReaderFontCacheIdentity& other) const {
    return schemaVersion == other.schemaVersion && profileFlags == other.profileFlags &&
           fontPointSize == other.fontPointSize && persistedFamilyId == other.persistedFamilyId &&
           bitmapFontId == other.bitmapFontId && viewportWidth == other.viewportWidth &&
           viewportHeight == other.viewportHeight && lineCompressionBits == other.lineCompressionBits &&
           readerFlags == other.readerFlags && paragraphAlignment == other.paragraphAlignment &&
           imageRendering == other.imageRendering && wordSpacing == other.wordSpacing &&
           characterSpacing == other.characterSpacing &&
           publicationContentIdentity == other.publicationContentIdentity &&
           publicationGeneration == other.publicationGeneration && catalogGeneration == other.catalogGeneration;
  }
  bool operator!=(const ReaderFontCacheIdentity& other) const { return !(*this == other); }
}

// Allocate this object only after a publisher-style span is discovered and
// only when the device adapter reports native-font capability. The C3 bitmap
// path therefore constructs no run cache or per-word CSS metadata.
class PageCssRunTable {
 public:
  bool appendBlock(uint16_t blockId, const CssRunSpan* spans, size_t count) {
    if (!spans || count == 0 || count > kPublisherCssRunsPerBlock || blockCount_ >= kPublisherCssBlocksPerPage ||
        spanCount_ + count > kPublisherCssRunsPerPage || findBlock(blockId) != kInvalidIndex) {
      return false;  // Caller keeps this entire block on the legacy bitmap style.
    }
    for (size_t i = 0; i < count; ++i) {
      if (spans[i].familyId == 0 || spans[i].wordCount == 0 || spans[i].cssWeight > 1000 ||
          spans[i].cssStyle > 2) {
        return false;
      }
      const uint32_t previousEnd = i == 0 ? 0 : static_cast<uint32_t>(spans[i - 1].firstWord) +
                                                          spans[i - 1].wordCount;
      if (i > 0 && previousEnd != spans[i].firstWord) {
        return false;
      }
    }
    const auto first = spanCount_;
    std::memcpy(spans_.data() + first, spans, count * sizeof(CssRunSpan));
    ranges_[blockCount_++] = {blockId, first, static_cast<uint16_t>(count)};
    spanCount_ = static_cast<uint16_t>(spanCount_ + count);
    return true;
  }

  size_t spanCount() const { return spanCount_; }
  size_t blockCount() const { return blockCount_; }

  const CssRunSpan* blockSpans(uint16_t blockId, size_t& count) const {
    const auto index = findBlock(blockId);
    if (index == kInvalidIndex) {
      count = 0;
      return nullptr;
    }
    const auto& range = ranges_[index];
    count = range.spanCount;
    return spans_.data() + range.firstSpan;
  }

  // Resolve once per page layout identity. Both measurement and drawing read
  // these exact runtime FaceIds; they are never written into section/page files.
  bool resolve(const Catalog& catalog, const DeviceAdapterCallbacks& adapter,
               const ReaderFontCacheIdentity& identity) {
    if (!adapter.available() || !(identity.profileFlags & kPublisherNativeFontProfile) || identity.persistedFamilyId == 0 ||
        identity.catalogGeneration == 0 || !catalog.find(identity.persistedFamilyId)) {
      invalidateResolution();
      return false;
    }
    if (resolved_ && identity != resolvedIdentity_) invalidateResolution();
    for (uint16_t i = 0; i < spanCount_; ++i) {
      const auto& span = spans_[i];
      if (span.familyId != identity.persistedFamilyId || !catalog.find(span.familyId)) {
        invalidateResolution();
        return false;
      }
      resolvedFaces_[i] = adapter.selectCssFace(catalog, span.familyId, span.cssWeight, span.cssStyle);
    }
    resolvedIdentity_ = identity;
    resolved_ = true;
    return true;
  }

  FaceId resolvedFace(size_t spanIndex, const ReaderFontCacheIdentity& identity) const {
    if (!resolved_ || identity != resolvedIdentity_ || spanIndex >= spanCount_) return 0;
    return resolvedFaces_[spanIndex];
  }

  void invalidateResolution() {
    resolved_ = false;
    resolvedIdentity_ = {};
    resolvedFaces_.fill(0);
  }

 private:
  static constexpr uint16_t kInvalidIndex = UINT16_MAX;
  std::array<CssRunSpan, kPublisherCssRunsPerPage> spans_{};
  std::array<CssBlockRunRange, kPublisherCssBlocksPerPage> ranges_{};
  std::array<FaceId, kPublisherCssRunsPerPage> resolvedFaces_{};
  ReaderFontCacheIdentity resolvedIdentity_{};
  uint16_t spanCount_ = 0;
  uint16_t blockCount_ = 0;
  bool resolved_ = false;

  uint16_t findBlock(uint16_t blockId) const {
    for (uint16_t i = 0; i < blockCount_; ++i) {
      if (ranges_[i].blockId == blockId) return i;
    }
    return kInvalidIndex;
  }
};

// The owning wrapper is small on every profile; its bounded 2 KiB table is
// created only after a native-capable caller submits the first valid CSS run.
// Capability-disabled C3 callers leave table_ null and allocate no CSS metadata.
class LazyPageCssRunCache {
 public:
  explicit LazyPageCssRunCache(bool nativeFontsEnabled) : enabled_(nativeFontsEnabled) {}
  LazyPageCssRunCache(const LazyPageCssRunCache&) = delete;
  LazyPageCssRunCache& operator=(const LazyPageCssRunCache&) = delete;

  bool appendBlock(uint16_t blockId, const CssRunSpan* spans, size_t count) {
    if (!enabled_ || !spans || count == 0 || count > kPublisherCssRunsPerBlock) return false;
    if (!table_) table_.reset(new (std::nothrow) PageCssRunTable());
    return table_ && table_->appendBlock(blockId, spans, count);
  }
  bool allocated() const { return static_cast<bool>(table_); }
  const PageCssRunTable* get() const { return table_.get(); }
  PageCssRunTable* get() { return table_.get(); }

 private:
  bool enabled_ = false;
  std::unique_ptr<PageCssRunTable> table_;
};
static_assert(sizeof(PageCssRunTable) <= reader_memory::kAllocationReserve,
              "lazy CSS run cache must fit the existing Reader allocation reserve");

// S3's reviewed adapter baseline owns one 16 KiB internal glyph workspace and
// may reserve one 64 KiB PSRAM arena. Keep residency at one face and one staged
// file; provider resource bytes retain their existing 8 MiB validation cap.
inline constexpr size_t kMaxResidentPublisherFaces = 1;
inline constexpr size_t kMaxStagedPublisherFontFiles = 1;
inline constexpr size_t kPublisherFaceInternalRamBudget = 16 * 1024;
inline constexpr size_t kPublisherFacePsramBudget = 64 * 1024;

struct NativeFaceRequest {
  FaceId faceId = 0;
  size_t internalRamBytes = 0;
  size_t psramBytes = 0;
  size_t stagedFiles = 0;
};

constexpr bool nativeFaceRequestFits(const NativeFaceRequest& request) {
  return request.faceId != 0 && request.internalRamBytes <= kPublisherFaceInternalRamBudget &&
         request.psramBytes <= kPublisherFacePsramBudget && request.stagedFiles <= kMaxStagedPublisherFontFiles;
}

// Glyph fallback is opt-in and one-hop. Coverage is queried for the whole
// shaping cluster, so Arabic joining/marks and CJK clusters stay together.
enum class GlyphScript : uint8_t { Common, Arabic, Cjk, Other };
enum class GlyphSource : uint8_t { Primary, Fallback, Bitmap };
struct GlyphClusterResolution {
  FaceId faceId = 0;
  GlyphSource source = GlyphSource::Bitmap;
};
using GlyphClusterCoverage = bool (*)(void* context, FaceId faceId, const char* utf8,
                                      size_t bytes, GlyphScript script);

inline GlyphClusterResolution resolveGlyphCluster(FaceId primary, FaceId fallback, bool fallbackEnabled,
                                                  const char* utf8, size_t bytes, GlyphScript script,
                                                  GlyphClusterCoverage hasWholeCluster, void* context) {
  if (primary == 0 || !utf8 || bytes == 0 || !hasWholeCluster) return {};
  if (hasWholeCluster(context, primary, utf8, bytes, script)) {
    return {primary, GlyphSource::Primary};
  }
  if (fallbackEnabled && fallback != 0 && fallback != primary &&
      hasWholeCluster(context, fallback, utf8, bytes, script)) {
    return {fallback, GlyphSource::Fallback};
  }
  return {};
}

}  // namespace epub_publisher_font_catalog
