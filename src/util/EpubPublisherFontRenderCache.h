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

struct RenderCacheSourceIdentity {
  uint16_t schemaVersion = 1;
  uint8_t profileFlags = 0;
  uint8_t fontPointSize = 0;
  FamilyId persistedFamilyId = 0;
  uint64_t publicationContentIdentity = 0;
  uint64_t publicationGeneration = 0;
  uint64_t catalogGeneration = 0;
};

// FaceId is deliberately excluded: this is the stable layout/cache identity.
// Every ReaderRenderSpec input that affects pagination participates in equality.
struct ReaderFontCacheIdentity {
  uint16_t schemaVersion = 1;
  uint8_t profileFlags = 0;
  uint8_t fontPointSize = 0;
  FamilyId persistedFamilyId = 0;
  int32_t bitmapFontId = 0;
  uint16_t viewportWidth = 0;
  uint16_t viewportHeight = 0;
  uint32_t lineCompressionBits = 0;
  uint8_t readerFlags = 0;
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

  static ReaderFontCacheIdentity fromReaderRenderSpec(const ReaderRenderSpec& spec,
                                                       const RenderCacheSourceIdentity& source) {
    ReaderFontCacheIdentity identity;
    identity.schemaVersion = source.schemaVersion;
    identity.profileFlags = source.profileFlags;
    identity.fontPointSize = source.fontPointSize;
    identity.persistedFamilyId = source.persistedFamilyId;
    identity.bitmapFontId = spec.fontId;
    identity.viewportWidth = spec.viewportWidth;
    identity.viewportHeight = spec.viewportHeight;
    identity.lineCompressionBits = stableFloatBits(spec.lineCompression);
    identity.readerFlags =
        static_cast<uint8_t>((spec.extraParagraphSpacing ? 1u : 0u) | (spec.hyphenationEnabled ? 2u : 0u) |
                             (spec.embeddedStyle ? 4u : 0u) | (spec.focusReadingEnabled ? 8u : 0u) |
                             (spec.forceParagraphIndents ? 16u : 0u));
    identity.paragraphAlignment = spec.paragraphAlignment;
    identity.imageRendering = spec.imageRendering;
    identity.wordSpacing = spec.wordSpacing;
    identity.characterSpacing = spec.characterSpacing;
    identity.publicationContentIdentity = source.publicationContentIdentity;
    identity.publicationGeneration = source.publicationGeneration;
    identity.catalogGeneration = source.catalogGeneration;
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
using GlyphClusterCoverage =
    bool (*)(void* context, FaceId faceId, const char* utf8, size_t bytes, GlyphScript script);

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
