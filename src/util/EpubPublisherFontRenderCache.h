#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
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
  uint8_t cssPointSize = 0;  // Zero inherits the reader font size.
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

  static ReaderFontCacheIdentity from(const ReaderRenderSpec& spec, const RenderCacheSourceIdentity& source) {
    ReaderFontCacheIdentity identity;
    identity.schemaVersion = source.schemaVersion;
    identity.profileFlags = source.profileFlags;
    identity.fontPointSize = source.fontPointSize;
    identity.persistedFamilyId = source.persistedFamilyId;
    identity.bitmapFontId = spec.fontId;
    identity.viewportWidth = spec.viewportWidth;
    identity.viewportHeight = spec.viewportHeight;
    identity.lineCompressionBits = stableFloatBits(spec.lineCompression);
    if (spec.extraParagraphSpacing) identity.readerFlags |= 1u;
    if (spec.hyphenationEnabled) identity.readerFlags |= 2u;
    if (spec.embeddedStyle) identity.readerFlags |= 4u;
    if (spec.focusReadingEnabled) identity.readerFlags |= 8u;
    if (spec.forceParagraphIndents) identity.readerFlags |= 16u;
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
};

// A page plan stores CSS spans only for blocks that actually use publisher
// faces. Admission is atomic per block so an over-budget block remains entirely
// on the legacy path. Face IDs are transient and belong only to this page plan.
class PageCssRunTable {
 public:
  bool appendBlock(uint16_t blockId, const CssRunSpan* spans, size_t count) {
    if (!spans || count == 0 || count > kPublisherCssRunsPerBlock) return false;
    if (count > kPublisherCssRunsPerPage - spanCount_) return false;
    if (blockCount_ >= kPublisherCssBlocksPerPage) return false;
    if (findBlock(blockId) != kPublisherCssBlocksPerPage) return false;
    for (size_t i = 0; i < count; ++i) {
      const CssRunSpan& span = spans[i];
      const uint32_t wordEnd = static_cast<uint32_t>(span.firstWord) + span.wordCount;
      if (span.familyId == 0 || span.wordCount == 0) return false;
      if (wordEnd > 0xFFFFu) return false;
      if (span.cssWeight < 1 || span.cssWeight > 1000 || span.cssStyle > 2) return false;
    }

    CssBlockRunRange& range = blocks_[blockCount_++];
    range = {blockId, spanCount_, static_cast<uint16_t>(count)};
    std::copy(spans, spans + count, spans_.begin() + spanCount_);
    spanCount_ = static_cast<uint16_t>(spanCount_ + count);
    invalidateResolution();
    return true;
  }

  const CssRunSpan* blockSpans(uint16_t blockId, size_t& count) const {
    const size_t index = findBlock(blockId);
    if (index == kPublisherCssBlocksPerPage) {
      count = 0;
      return nullptr;
    }
    const auto& range = blocks_[index];
    count = range.spanCount;
    return spans_.data() + range.firstSpan;
  }

  bool resolve(const Catalog& catalog, const DeviceAdapterCallbacks& adapter, const ReaderFontCacheIdentity& identity) {
    if (!adapter.available()) {
      invalidateResolution();
      return false;
    }
    if (resolved_ && identity_ == identity) return true;

    std::array<FaceId, kPublisherCssRunsPerPage> next{};
    for (uint16_t i = 0; i < spanCount_; ++i) {
      const CssRunSpan& span = spans_[i];
      next[i] = adapter.selectCssFace(catalog, span.familyId, span.cssWeight, span.cssStyle);
    }
    resolvedFaces_ = next;
    identity_ = identity;
    resolved_ = true;
    return true;
  }

  FaceId resolvedFace(size_t spanIndex, const ReaderFontCacheIdentity& identity) const {
    if (!resolved_ || identity_ != identity || spanIndex >= spanCount_) return 0;
    return resolvedFaces_[spanIndex];
  }

  void invalidateResolution() {
    resolvedFaces_.fill(0);
    identity_ = {};
    resolved_ = false;
  }

  size_t spanCount() const { return spanCount_; }
  size_t blockCount() const { return blockCount_; }

 private:
  size_t findBlock(uint16_t blockId) const {
    for (size_t i = 0; i < blockCount_; ++i) {
      if (blocks_[i].blockId == blockId) return i;
    }
    return kPublisherCssBlocksPerPage;
  }

  std::array<CssRunSpan, kPublisherCssRunsPerPage> spans_{};
  std::array<CssBlockRunRange, kPublisherCssBlocksPerPage> blocks_{};
  std::array<FaceId, kPublisherCssRunsPerPage> resolvedFaces_{};
  ReaderFontCacheIdentity identity_{};
  uint16_t spanCount_ = 0;
  uint16_t blockCount_ = 0;
  bool resolved_ = false;
};

static_assert(sizeof(PageCssRunTable) <= reader_memory::kAllocationReserve,
              "CSS spans, block ranges and resolved faces must fit the 2 KiB Reader allocation reserve");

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

using LoadNativeFace = bool (*)(void* context, const NativeFaceRequest& request);
using ReleaseNativeFace = void (*)(void* context, FaceId faceId);

// Owns at most one committed streamed face. Load callbacks must use the
// ReadOnlyFontResourceProvider staging transaction; failed loads receive an
// idempotent release callback so partial registration/staging is cleaned up.
class NativeFaceSession {
 public:
  NativeFaceSession(void* context, LoadNativeFace load, ReleaseNativeFace release)
      : context_(context), load_(load), release_(release) {}
  NativeFaceSession(const NativeFaceSession&) = delete;
  NativeFaceSession& operator=(const NativeFaceSession&) = delete;
  ~NativeFaceSession() { reset(); }

  bool activate(const NativeFaceRequest& request) {
    if (!nativeFaceRequestFits(request) || !load_ || !release_) return false;
    if (residentFace_ == request.faceId) return true;
    if (residentFace_ != 0) return false;
    if (!load_(context_, request)) {
      release_(context_, request.faceId);
      return false;
    }
    residentFace_ = request.faceId;
    return true;
  }

  void reset() {
    if (residentFace_ != 0) release_(context_, residentFace_);
    residentFace_ = 0;
  }
  FaceId residentFace() const { return residentFace_; }

 private:
  void* context_ = nullptr;
  LoadNativeFace load_ = nullptr;
  ReleaseNativeFace release_ = nullptr;
  FaceId residentFace_ = 0;
};

// Glyph fallback is opt-in and one-hop. Coverage is queried for the whole
// shaping cluster, so Arabic joining/marks and CJK clusters stay together.
enum class GlyphScript : uint8_t { Common, Arabic, Cjk, Other };
enum class GlyphSource : uint8_t { Primary, Fallback, Bitmap };
struct GlyphClusterResolution {
  FaceId faceId = 0;
  GlyphSource source = GlyphSource::Bitmap;
};
using GlyphClusterCoverage = bool (*)(void* context, FaceId faceId, const char* utf8, size_t bytes, GlyphScript script);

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
