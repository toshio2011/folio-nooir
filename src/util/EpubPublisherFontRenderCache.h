#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string_view>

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
  uint64_t providerGeneration = 0;
};

// FaceId is deliberately excluded: this is the stable layout/cache identity.
// Every ReaderRenderSpec input that affects pagination participates in equality.
struct ReaderFontCacheIdentity {
  uint16_t schemaVersion = 1;
  uint8_t profileFlags = 0;
  uint8_t fontPointSize = 0;
  FamilyId persistedFamilyId = 0;
  bool publisherCssRunsEnabled = false;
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
  uint64_t providerGeneration = 0;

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
    identity.persistedFamilyId = spec.publisherFamilyId != 0 ? spec.publisherFamilyId : source.persistedFamilyId;
    identity.publisherCssRunsEnabled = spec.publisherCssRunsEnabled;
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
    identity.providerGeneration = source.providerGeneration;
    return identity;
  }

  bool operator==(const ReaderFontCacheIdentity& other) const {
    return schemaVersion == other.schemaVersion && profileFlags == other.profileFlags &&
           fontPointSize == other.fontPointSize && persistedFamilyId == other.persistedFamilyId &&
           publisherCssRunsEnabled == other.publisherCssRunsEnabled && bitmapFontId == other.bitmapFontId &&
           viewportWidth == other.viewportWidth && viewportHeight == other.viewportHeight &&
           lineCompressionBits == other.lineCompressionBits && readerFlags == other.readerFlags &&
           paragraphAlignment == other.paragraphAlignment && imageRendering == other.imageRendering &&
           wordSpacing == other.wordSpacing && characterSpacing == other.characterSpacing &&
           publicationContentIdentity == other.publicationContentIdentity &&
           publicationGeneration == other.publicationGeneration && catalogGeneration == other.catalogGeneration &&
           providerGeneration == other.providerGeneration;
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

  bool spanIndexForWord(uint16_t blockId, uint16_t wordIndex, size_t& spanIndex) const {
    const size_t blockIndex = findBlock(blockId);
    if (blockIndex == kPublisherCssBlocksPerPage) return false;
    const auto& range = blocks_[blockIndex];
    for (size_t i = 0; i < range.spanCount; ++i) {
      const size_t candidate = static_cast<size_t>(range.firstSpan) + i;
      const auto& span = spans_[candidate];
      if (wordIndex >= span.firstWord && wordIndex < static_cast<uint32_t>(span.firstWord) + span.wordCount) {
        spanIndex = candidate;
        return true;
      }
    }
    return false;
  }

  bool spanIndexForStyle(const CssRunSpan& requested, size_t& spanIndex) const {
    for (size_t i = 0; i < spanCount_; ++i) {
      const auto& span = spans_[i];
      if (span.familyId == requested.familyId && span.cssWeight == requested.cssWeight &&
          span.cssStyle == requested.cssStyle && span.cssPointSize == requested.cssPointSize) {
        spanIndex = i;
        return true;
      }
    }
    return false;
  }

  bool containsStyle(const CssRunSpan& requested) const {
    size_t ignored = 0;
    return spanIndexForStyle(requested, ignored);
  }

  bool resolve(const Catalog& catalog, const DeviceAdapterCallbacks& adapter, const ReaderFontCacheIdentity& identity) {
    if (!adapter.available()) {
      invalidateResolution();
      return false;
    }
    if (resolved_ && identity_ == identity) return true;

    resolved_ = false;
    resolvedFaces_.fill(0);
    for (uint16_t i = 0; i < spanCount_; ++i) {
      const CssRunSpan& span = spans_[i];
      resolvedFaces_[i] = adapter.selectCssFace(catalog, span.familyId, span.cssWeight, span.cssStyle);
    }
    identity_ = identity;
    resolved_ = true;
    return true;
  }

  FaceId resolvedFace(size_t spanIndex, const ReaderFontCacheIdentity& identity) const {
    if (!resolved_ || identity_ != identity || spanIndex >= spanCount_) return 0;
    return resolvedFaces_[spanIndex];
  }

  // Apply activation before either layout measurement or painting. A rejected
  // request becomes a cached bitmap decision (FaceId 0) for both consumers.
  bool applyActivationResult(size_t spanIndex, const ReaderFontCacheIdentity& identity, FaceId requestedFace,
                             bool activated) {
    if (!resolved_ || identity_ != identity || spanIndex >= spanCount_ || resolvedFaces_[spanIndex] != requestedFace) {
      return false;
    }
    if (!activated) resolvedFaces_[spanIndex] = 0;
    return true;
  }

  // Measurement and drawing derive the effective size from the same immutable
  // span and cache identity. Zero in CSS inherits the Reader's point size.
  uint8_t resolvedPointSize(size_t spanIndex, const ReaderFontCacheIdentity& identity) const {
    if (!resolved_ || identity_ != identity || spanIndex >= spanCount_) return 0;
    const uint8_t cssSize = spans_[spanIndex].cssPointSize;
    return cssSize == 0 ? identity.fontPointSize : cssSize;
  }

  // Measurement and drawing both consume the same finalized FaceId/point-size
  // pair. Implementations must accept or reject the complete UTF-8 run; a
  // rejected run stays on the caller's legacy bitmap path (including Arabic
  // shaping clusters and Quran marks).
  class TextAdapter {
   public:
    virtual ~TextAdapter() = default;
    virtual bool supportsWholeText(FaceId faceId, uint8_t pointSize, std::string_view text) const = 0;
    virtual bool measure(FaceId faceId, uint8_t pointSize, std::string_view text, uint8_t bitmapStyle,
                         int& width) const = 0;
    virtual bool draw(FaceId faceId, uint8_t pointSize, std::string_view text, uint8_t bitmapStyle, int x, int y,
                      bool black) const = 0;
  };

  bool measureRun(size_t spanIndex, const ReaderFontCacheIdentity& identity, const TextAdapter& adapter,
                  std::string_view text, uint8_t bitmapStyle, int& width) const {
    const FaceId faceId = resolvedFace(spanIndex, identity);
    const uint8_t pointSize = resolvedPointSize(spanIndex, identity);
    if (faceId == 0 || pointSize == 0 || !adapter.supportsWholeText(faceId, pointSize, text)) return false;
    return adapter.measure(faceId, pointSize, text, bitmapStyle, width);
  }

  bool drawRun(size_t spanIndex, const ReaderFontCacheIdentity& identity, const TextAdapter& adapter,
               std::string_view text, uint8_t bitmapStyle, int x, int y, bool black) const {
    const FaceId faceId = resolvedFace(spanIndex, identity);
    const uint8_t pointSize = resolvedPointSize(spanIndex, identity);
    if (faceId == 0 || pointSize == 0 || !adapter.supportsWholeText(faceId, pointSize, text)) return false;
    return adapter.draw(faceId, pointSize, text, bitmapStyle, x, y, black);
  }

  bool supportsWholeText(size_t spanIndex, const ReaderFontCacheIdentity& identity, const TextAdapter& adapter,
                         std::string_view text) const {
    const FaceId faceId = resolvedFace(spanIndex, identity);
    const uint8_t pointSize = resolvedPointSize(spanIndex, identity);
    return faceId != 0 && pointSize != 0 && adapter.supportsWholeText(faceId, pointSize, text);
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

// Optional consumer seam shared by layout and paint. The caller owns one
// finalized page plan and supplies the same block key, identity, and adapter
// to both phases. A null context leaves the existing bitmap path untouched.
struct CssRunTextContext {
  PageCssRunTable* plan = nullptr;
  const Catalog* catalog = nullptr;
  const DeviceAdapterCallbacks* selector = nullptr;
  const ReaderFontCacheIdentity* identity = nullptr;
  const PageCssRunTable::TextAdapter* adapter = nullptr;
  mutable uint16_t blockId = 0;
  void* pagePassContext = nullptr;
  PagePassCallback beginPagePass = nullptr;
  PagePassCallback endPagePass = nullptr;

  void beginPass() const {
    if (beginPagePass) beginPagePass(pagePassContext);
  }
  void endPass() const {
    if (endPagePass) endPagePass(pagePassContext);
  }

  bool registerBlock(const CssRunSpan* spans, size_t count) const {
    if (!plan || !catalog || !selector || !identity || !adapter || !spans || count == 0) return false;
    if (blockId == UINT16_MAX) return false;
    const uint16_t currentBlockId = blockId++;
    return plan->appendBlock(currentBlockId, spans, count) && plan->resolve(*catalog, *selector, *identity);
  }

  bool measureStyle(const CssRunSpan& style, std::string_view text, uint8_t bitmapStyle, int& width) const {
    if (!plan || !identity || !adapter) return false;
    size_t spanIndex = 0;
    return plan->spanIndexForStyle(style, spanIndex) &&
           plan->measureRun(spanIndex, *identity, *adapter, text, bitmapStyle, width);
  }

  bool supportsStyle(const CssRunSpan& style, std::string_view text) const {
    if (!plan || !identity || !adapter) return false;
    size_t spanIndex = 0;
    return plan->spanIndexForStyle(style, spanIndex) && plan->supportsWholeText(spanIndex, *identity, *adapter, text);
  }

  bool drawStyle(const CssRunSpan& style, std::string_view text, uint8_t bitmapStyle, int x, int y, bool black) const {
    if (!plan || !identity || !adapter) return false;
    size_t spanIndex = 0;
    return plan->spanIndexForStyle(style, spanIndex) &&
           plan->drawRun(spanIndex, *identity, *adapter, text, bitmapStyle, x, y, black);
  }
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

  void enable() { enabled_ = true; }

  PageCssRunTable* ensure() {
    if (!enabled_) return nullptr;
    if (!table_) table_.reset(new (std::nothrow) PageCssRunTable());
    return table_.get();
  }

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
  // Renderer residency identity is intentionally richer than FaceId. CSS may
  // select the same catalog face at several effective point sizes, and a new
  // publication/catalog/content generation must never reuse stale metrics.
  uint8_t pointSize = 0;
  uint64_t publicationContentIdentity = 0;
  uint64_t publicationGeneration = 0;
  uint64_t catalogGeneration = 0;
  uint64_t fontContentIdentity = 0;

  bool sameResidency(const NativeFaceRequest& other) const {
    return faceId == other.faceId && pointSize == other.pointSize &&
           publicationContentIdentity == other.publicationContentIdentity &&
           publicationGeneration == other.publicationGeneration && catalogGeneration == other.catalogGeneration &&
           fontContentIdentity == other.fontContentIdentity;
  }

  bool sameResource(const NativeFaceRequest& other) const {
    return faceId == other.faceId && publicationContentIdentity == other.publicationContentIdentity &&
           publicationGeneration == other.publicationGeneration && catalogGeneration == other.catalogGeneration &&
           fontContentIdentity == other.fontContentIdentity;
  }
};

constexpr bool nativeFaceRequestFits(const NativeFaceRequest& request) {
  return request.faceId != 0 && request.pointSize != 0 && request.publicationContentIdentity != 0 &&
         request.publicationGeneration != 0 && request.catalogGeneration != 0 && request.fontContentIdentity != 0 &&
         request.internalRamBytes <= kPublisherFaceInternalRamBudget &&
         request.psramBytes <= kPublisherFacePsramBudget && request.stagedFiles <= kMaxStagedPublisherFontFiles;
}

using LoadNativeFace = bool (*)(void* context, const NativeFaceRequest& request);
using ReleaseNativeFace = void (*)(void* context, FaceId faceId);

// A CSS page can contain regular, bold, italic, and bold-italic runs. Permit
// one sequential activation for each style while keeping only one active face
// and one staged file resident at a time. Repeated spans for an already-seen
// request may reactivate it without consuming another slot. The fixed request
// array keeps memory use bounded.
inline constexpr size_t kMaxNativeFaceRequestsPerPagePass = 4;

// Owns one committed streamed face. The adapter owns the bounded staged-byte
// cache; release() tears down active renderer state and must leave any separately
// retained validated stage keyed by fontContentIdentity safe to reuse.
class NativeFaceSession {
 public:
  NativeFaceSession(void* context, LoadNativeFace load, ReleaseNativeFace release)
      : context_(context), load_(load), release_(release) {}
  NativeFaceSession(const NativeFaceSession&) = delete;
  NativeFaceSession& operator=(const NativeFaceSession&) = delete;
  ~NativeFaceSession() { reset(); }

  void beginPagePass() {
    activationsThisPass_ = 0;
    pagePassRequestCount_ = 0;
  }

  bool canActivate(const FaceId faceId, const uint8_t pointSize) const {
    for (size_t index = 0; index < pagePassRequestCount_; ++index) {
      const auto& tracked = pagePassRequests_[index];
      if (tracked.request.faceId == faceId && tracked.request.pointSize == pointSize) return !tracked.failed;
    }
    return pagePassRequestCount_ < kMaxNativeFaceRequestsPerPagePass;
  }

  bool activate(const NativeFaceRequest& request) {
    if (!nativeFaceRequestFits(request) || !load_ || !release_) return false;
    if (residentValid_ && resident_.sameResidency(request)) return true;
    if (!canActivate(request.faceId, request.pointSize)) return false;
    PagePassRequest* trackedRequest = nullptr;
    for (size_t index = 0; index < pagePassRequestCount_; ++index) {
      if (pagePassRequests_[index].request.sameResidency(request)) {
        trackedRequest = &pagePassRequests_[index];
        break;
      }
    }
    if (trackedRequest && trackedRequest->failed) return false;
    if (!trackedRequest) {
      if (pagePassRequestCount_ >= kMaxNativeFaceRequestsPerPagePass) return false;
      trackedRequest = &pagePassRequests_[pagePassRequestCount_++];
      trackedRequest->request = request;
      activationsThisPass_ = pagePassRequestCount_;
    }

    if (residentValid_) reset();
    if (!load_(context_, request)) {
      release_(context_, request.faceId);
      trackedRequest->failed = true;
      return false;
    }
    resident_ = request;
    residentValid_ = true;
    return true;
  }

  void reset() {
    if (residentValid_) release_(context_, resident_.faceId);
    resident_ = {};
    residentValid_ = false;
  }
  FaceId residentFace() const { return residentValid_ ? resident_.faceId : 0; }
  size_t activationsThisPass() const { return activationsThisPass_; }

 private:
  struct PagePassRequest {
    NativeFaceRequest request{};
    bool failed = false;
  };
  void* context_ = nullptr;
  LoadNativeFace load_ = nullptr;
  ReleaseNativeFace release_ = nullptr;
  NativeFaceRequest resident_{};
  std::array<PagePassRequest, kMaxNativeFaceRequestsPerPagePass> pagePassRequests_{};
  size_t activationsThisPass_ = 0;
  size_t pagePassRequestCount_ = 0;
  bool residentValid_ = false;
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
