#include "S3PublisherFontSession.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <GfxRenderer.h>
#include <Logging.h>
#include <Utf8.h>

#include <array>
#include <cstring>
#include <new>

#include "EpubPublisherFontEpubAdapter.h"
#include "S3PublisherFontStaging.h"

namespace {
// ChapterHtmlSlimParser bounds a word to MAX_WORD_SIZE (200) bytes. Keep the
// NUL-terminated copy within that production limit and below a 256-byte stack
// frame; oversized external TextAdapter requests take the bitmap fallback.
constexpr size_t kCssRunBytes = 201;

bool copyCssRun(const std::string_view text, std::array<char, kCssRunBytes>& buffer) {
  if (text.empty() || text.size() >= buffer.size() || text.find('\0') != std::string_view::npos) return false;
  std::memcpy(buffer.data(), text.data(), text.size());
  buffer[text.size()] = '\0';
  return true;
}
}  // namespace

namespace {
int makeRuntimeFontId(const uint64_t familyId, const uint32_t fingerprint, const uint8_t pointSize) {
  uint32_t hash = 2166136261u;
  const auto add = [&hash](const uint8_t* bytes, const size_t count) {
    for (size_t i = 0; i < count; ++i) {
      hash ^= bytes[i];
      hash *= 16777619u;
    }
  };
  add(reinterpret_cast<const uint8_t*>(&familyId), sizeof(familyId));
  add(reinterpret_cast<const uint8_t*>(&fingerprint), sizeof(fingerprint));
  add(&pointSize, sizeof(pointSize));
  hash &= 0x7fffffffu;
  return static_cast<int>(hash == 0 ? 1 : hash);
}
}  // namespace

S3PublisherFontSession::~S3PublisherFontSession() {
  if (renderer_)
    release(*renderer_);
  else if (cssStyleRenderer_)
    release(*cssStyleRenderer_);
  else {
    family_.reset();
    stagedResource_.reset();
    cssStyleFamily_.reset();
    for (auto& resource : cssStyleResources_) resource.reset();
  }
}

bool S3PublisherFontSession::prepareFace(const epub_publisher_font_catalog::ReadOnlyFontResourceProvider& provider,
                                         const epub_publisher_font_catalog::FaceId faceId,
                                         const uint64_t publicationContentIdentity,
                                         const uint64_t publicationGeneration, const uint64_t catalogGeneration,
                                         const uint64_t providerGeneration, uint64_t& fontContentIdentity) {
  using namespace epub_publisher_font_catalog;
  fontContentIdentity = 0;
  const bool validIdentity = faceId != 0 && publicationContentIdentity != 0 && publicationGeneration != 0 &&
                             catalogGeneration != 0 && providerGeneration != 0 &&
                             provider.generation() == providerGeneration;
  const bool sameResource = stagedResource_ && faceId_ == faceId &&
                            publicationContentIdentity_ == publicationContentIdentity &&
                            publicationGeneration_ == publicationGeneration &&
                            catalogGeneration_ == catalogGeneration && providerGeneration_ == providerGeneration &&
                            fontContentIdentity_ == static_cast<uint64_t>(stagedResource_->stableIdentity()) &&
                            provider.generation() == providerGeneration;
  if (!validIdentity) {
    if (renderer_) deactivate(*renderer_);
    if (!sameResource) {
      stagedResource_.reset();
      faceId_ = 0;
      publicationContentIdentity_ = 0;
      publicationGeneration_ = 0;
      catalogGeneration_ = 0;
      fontContentIdentity_ = 0;
      providerGeneration_ = 0;
    }
    return false;
  }
  if (sameResource) {
    fontContentIdentity = fontContentIdentity_;
    return fontContentIdentity != 0;
  }

  if (renderer_) deactivate(*renderer_);
  stagedResource_.reset();
  faceId_ = 0;
  publicationContentIdentity_ = 0;
  publicationGeneration_ = 0;
  catalogGeneration_ = 0;
  fontContentIdentity_ = 0;
  providerGeneration_ = 0;
  if (S3PublisherFontStaging::stageResource(provider, faceId, providerGeneration, stagedResource_) !=
          ResourceStatus::Ok ||
      !stagedResource_ || stagedResource_->stableIdentity() == 0) {
    stagedResource_.reset();
    return false;
  }

  faceId_ = faceId;
  publicationContentIdentity_ = publicationContentIdentity;
  publicationGeneration_ = publicationGeneration;
  catalogGeneration_ = catalogGeneration;
  fontContentIdentity_ = stagedResource_->stableIdentity();
  providerGeneration_ = providerGeneration;
  fontContentIdentity = fontContentIdentity_;
  return true;
}

bool S3PublisherFontSession::loadFace(GfxRenderer& renderer, const epub_publisher_font_catalog::Catalog& catalog,
                                      const epub_publisher_font_catalog::ReadOnlyFontResourceProvider& provider,
                                      const epub_publisher_font_catalog::FaceId faceId,
                                      const uint64_t publicationContentIdentity, const uint64_t publicationGeneration,
                                      const uint64_t catalogGeneration, const uint64_t fontContentIdentity,
                                      const uint64_t providerGeneration, const uint8_t pointSize,
                                      const int fallbackFontId) {
  using namespace epub_publisher_font_catalog;
  const Face* face = catalog.findFace(faceId);
  if (!face || faceId == 0 || publicationContentIdentity == 0 || publicationGeneration == 0 || catalogGeneration == 0 ||
      fontContentIdentity == 0 || providerGeneration == 0 || pointSize == 0 ||
      provider.generation() != providerGeneration) {
    deactivate(renderer);
    const bool requestStillMatchesStage =
        stagedResource_ && faceId_ == faceId && publicationContentIdentity_ == publicationContentIdentity &&
        publicationGeneration_ == publicationGeneration && catalogGeneration_ == catalogGeneration &&
        fontContentIdentity_ == fontContentIdentity && providerGeneration_ == providerGeneration &&
        provider.generation() == providerGeneration;
    if (!requestStillMatchesStage) {
      stagedResource_.reset();
      faceId_ = 0;
      publicationContentIdentity_ = 0;
      publicationGeneration_ = 0;
      catalogGeneration_ = 0;
      fontContentIdentity_ = 0;
      providerGeneration_ = 0;
    }
    return false;
  }
  if (pointSize < 8 || pointSize > 22) {
    deactivate(renderer);
    return false;
  }

  const bool sameResource =
      stagedResource_ && faceId_ == faceId && publicationContentIdentity_ == publicationContentIdentity &&
      publicationGeneration_ == publicationGeneration && catalogGeneration_ == catalogGeneration &&
      fontContentIdentity_ == fontContentIdentity && providerGeneration_ == providerGeneration;
  if (sameResource && family_ && renderer_ == &renderer && pointSize_ == pointSize && fontId_ != 0) return true;

  // Renderer residency can change size while the verified resource remains
  // on SD. The staged resource opens a fresh random-access handle for each face.
  deactivate(renderer);
  if (!sameResource) {
    stagedResource_.reset();
    faceId_ = 0;
    if (S3PublisherFontStaging::stageResource(provider, faceId, providerGeneration, stagedResource_) !=
            ResourceStatus::Ok ||
        !stagedResource_ || fontContentIdentity != static_cast<uint64_t>(stagedResource_->stableIdentity())) {
      stagedResource_.reset();
      return false;
    }
    faceId_ = faceId;
    publicationContentIdentity_ = publicationContentIdentity;
    publicationGeneration_ = publicationGeneration;
    catalogGeneration_ = catalogGeneration;
    fontContentIdentity_ = fontContentIdentity;
    providerGeneration_ = providerGeneration;
  }

  auto source = stagedResource_->openSource();
  if (!source || fontContentIdentity != static_cast<uint64_t>(source->stableIdentity())) {
    stagedResource_.reset();
    faceId_ = 0;
    return false;
  }
  auto candidate = std::unique_ptr<S3NativeFontFamily>(new (std::nothrow) S3NativeFontFamily());
  if (!candidate || !candidate->load(std::move(source), pointSize, true)) {
    stagedResource_.reset();
    faceId_ = 0;
    return false;
  }
  const int id = makeRuntimeFontId(faceId, candidate->contentFingerprint(), pointSize);
  if (renderer.getFontMap().count(id) != 0) {
    stagedResource_.reset();
    faceId_ = 0;
    return false;
  }
  renderer.insertFont(id, candidate->epdFamily());
  if (renderer.getFontMap().count(id) == 0) {
    stagedResource_.reset();
    faceId_ = 0;
    return false;
  }
  renderer.registerFontPointSize(id, pointSize);
  if (fallbackFontId > 0 && fallbackFontId != id) renderer.setFallbackFont(id, fallbackFontId);
  family_ = std::move(candidate);
  renderer_ = &renderer;
  fontId_ = id;
  familyId_ = face->familyId;
  pointSize_ = pointSize;
  LOG_INF("PUBFONT", "Activated shared publisher face=%llu point=%u bytes=%u id=%d",
          static_cast<unsigned long long>(faceId), static_cast<unsigned>(pointSize),
          static_cast<unsigned>(stagedResource_->size()), id);
  return true;
}

void S3PublisherFontSession::bindCssRenderer(Epub& epub, GfxRenderer& renderer,
                                             const epub_publisher_font_catalog::Catalog& catalog,
                                             epub_publisher_font_catalog::EpubPublicationFontAdapter& publication,
                                             const epub_publisher_font_catalog::ReaderFontCacheIdentity& identity,
                                             const uint64_t publicationContentIdentity,
                                             const uint64_t publicationGeneration, const uint64_t catalogGeneration,
                                             const uint64_t providerGeneration) {
  cssEpub_ = &epub;
  cssCatalog_ = &catalog;
  cssPublication_ = &publication;
  cssRenderer_ = &renderer;
  cssIdentity_ = identity;
  cssPublicationContentIdentity_ = publicationContentIdentity;
  cssPublicationGeneration_ = publicationGeneration;
  cssCatalogGeneration_ = catalogGeneration;
  cssProviderGeneration_ = providerGeneration;
}

void S3PublisherFontSession::beginPagePass() {
  cssFailedFaceId_ = 0;
  cssFailedPointSize_ = 0;
  cssPassFailureSet_ = false;
  cssPassDiagnosticLogged_ = false;
  nativeFaces_.beginPagePass();
}

bool S3PublisherFontSession::activateCssFace(const epub_publisher_font_catalog::FaceId faceId,
                                             const uint8_t pointSize) {
  using namespace epub_publisher_font_catalog;
  const auto logFailure = [this, faceId, pointSize](const char* reason) {
    if (cssPassDiagnosticLogged_) return;
    cssPassDiagnosticLogged_ = true;
    LOG_INF("PUBFONT",
            "css_activate_failed reason=%s face=%llu pt=%u family=%llu identity_gen=%llu/%llu/%llu provider_now=%llu",
            reason, static_cast<unsigned long long>(faceId), static_cast<unsigned>(pointSize),
            static_cast<unsigned long long>(cssIdentity_.persistedFamilyId),
            static_cast<unsigned long long>(cssIdentity_.publicationGeneration),
            static_cast<unsigned long long>(cssIdentity_.catalogGeneration),
            static_cast<unsigned long long>(cssIdentity_.providerGeneration),
            static_cast<unsigned long long>(cssPublication_ ? cssPublication_->generation() : 0));
  };
  if (!cssEpub_ || !cssCatalog_ || !cssPublication_ || !cssRenderer_ || faceId == 0 || pointSize < 8 ||
      pointSize > 22 || cssPublication_->generation() != cssPublicationGeneration_ ||
      cssPublication_->generation() != cssProviderGeneration_) {
    logFailure("context_or_generation");
    return false;
  }
  if (cssPassFailureSet_ && cssFailedFaceId_ == faceId && cssFailedPointSize_ == pointSize) return false;
  if (!nativeFaces_.canActivate(faceId, pointSize)) {
    logFailure("page_face_budget");
    return false;
  }
  if (prepareCssStyleSet(faceId, pointSize)) {
    const Face* face = cssCatalog_->findFace(faceId);
    if (!face || face->familyId != cssStyleFamilyId_) {
      logFailure("style_set_face_mismatch");
      return false;
    }
    // The shared static-style family keeps one FreeType face and the glyph
    // cache alive while CSS switches among its four prevalidated files.
    size_t styleIndex = 4;
    for (size_t index = 0; index < 4; ++index) {
      const Face* styleFace = cssCatalog_->selectFace(cssStyleFamilyId_, index == 1 || index == 3 ? 700 : 400,
                                                      index >= 2 ? kItalicStyle : kNormalStyle);
      if (styleFace && styleFace->id == faceId) styleIndex = index;
    }
    if (styleIndex >= cssStyleResources_.size()) {
      logFailure("style_set_face_mismatch");
      return false;
    }
    const NativeFaceRequest request{faceId,
                                    kPublisherFaceInternalRamBudget,
                                    kPublisherFacePsramBudget,
                                    1,
                                    pointSize,
                                    cssPublicationContentIdentity_,
                                    cssPublicationGeneration_,
                                    cssCatalogGeneration_,
                                    cssStyleResources_[styleIndex]->stableIdentity()};
    return nativeFaces_.activate(request);
  }
  auto provider = cssPublication_->provider(*cssCatalog_);
  uint64_t contentIdentity = 0;
  if (!prepareFace(provider, faceId, cssPublicationContentIdentity_, cssPublicationGeneration_, cssCatalogGeneration_,
                   cssProviderGeneration_, contentIdentity)) {
    logFailure("prepare_face");
    cssFailedFaceId_ = faceId;
    cssFailedPointSize_ = pointSize;
    cssPassFailureSet_ = true;
    return false;
  }

  const NativeFaceRequest request{
      faceId,         kPublisherFaceInternalRamBudget, kPublisherFacePsramBudget, kMaxStagedPublisherFontFiles,
      pointSize,      cssPublicationContentIdentity_,  cssPublicationGeneration_, cssCatalogGeneration_,
      contentIdentity};
  if (!nativeFaces_.activate(request)) {
    logFailure("native_residency");
    cssFailedFaceId_ = faceId;
    cssFailedPointSize_ = pointSize;
    cssPassFailureSet_ = true;
    return false;
  }
  return true;
}

bool S3PublisherFontSession::prepareCssStyleSet(const epub_publisher_font_catalog::FaceId faceId,
                                                const uint8_t pointSize) {
  using namespace epub_publisher_font_catalog;
  const Face* requested = cssCatalog_ ? cssCatalog_->findFace(faceId) : nullptr;
  if (!requested || requested->familyId != cssIdentity_.persistedFamilyId) return false;
  const bool matching =
      cssStyleSetAttempted_ && cssStyleRenderer_ == cssRenderer_ && cssStyleFamilyId_ == requested->familyId &&
      cssStylePointSize_ == pointSize && cssStylePublicationContentIdentity_ == cssPublicationContentIdentity_ &&
      cssStylePublicationGeneration_ == cssPublicationGeneration_ &&
      cssStyleCatalogGeneration_ == cssCatalogGeneration_ && cssStyleProviderGeneration_ == cssProviderGeneration_;
  if (matching) return cssStyleSetComplete_;

  deactivateCssStyleFamily(true);
  cssStyleSetAttempted_ = true;
  cssStyleRenderer_ = cssRenderer_;
  cssStyleFamilyId_ = requested->familyId;
  cssStylePointSize_ = pointSize;
  cssStylePublicationContentIdentity_ = cssPublicationContentIdentity_;
  cssStylePublicationGeneration_ = cssPublicationGeneration_;
  cssStyleCatalogGeneration_ = cssCatalogGeneration_;
  cssStyleProviderGeneration_ = cssProviderGeneration_;

  // S3NativeFontFamily's static style set swaps one active HalFile while
  // retaining its shared glyph cache. Only use it when discovery provides all
  // four distinct, concrete CSS faces; variable or incomplete families keep
  // the existing one-face activation path.
  constexpr std::array<uint16_t, 4> kWeights{400, 700, 400, 700};
  constexpr std::array<uint8_t, 4> kStyles{kNormalStyle, kNormalStyle, kItalicStyle, kItalicStyle};
  std::array<FaceId, 4> faceIds{};
  std::array<std::string, 4> paths{};
  size_t totalBytes = 0;
  for (size_t index = 0; index < faceIds.size(); ++index) {
    const Face* face = cssCatalog_->selectFace(requested->familyId, kWeights[index], kStyles[index]);
    if (!face || face->variableWeight || face->style != kStyles[index] || face->weightMin != kWeights[index] ||
        face->weightMax != kWeights[index]) {
      return false;
    }
    for (size_t prior = 0; prior < index; ++prior)
      if (faceIds[prior] == face->id) return false;
    faceIds[index] = face->id;
  }

  auto provider = cssPublication_->provider(*cssCatalog_);
  for (size_t index = 0; index < faceIds.size(); ++index) {
    epub_publisher_font_catalog::ResourceInfo info{};
    const ResourceStatus status = S3PublisherFontStaging::stageResource(
        provider, faceIds[index], cssProviderGeneration_, cssStyleResources_[index], &info);
    if (status != ResourceStatus::Ok || !cssStyleResources_[index] ||
        cssStyleResources_[index]->size() > kMaximumCssStyleSetStageBytes - totalBytes) {
      deactivateCssStyleFamily(true);
      cssStyleSetAttempted_ = true;
      cssStyleRenderer_ = cssRenderer_;
      cssStyleFamilyId_ = requested->familyId;
      cssStylePointSize_ = pointSize;
      cssStylePublicationContentIdentity_ = cssPublicationContentIdentity_;
      cssStylePublicationGeneration_ = cssPublicationGeneration_;
      cssStyleCatalogGeneration_ = cssCatalogGeneration_;
      cssStyleProviderGeneration_ = cssProviderGeneration_;
      return false;
    }
    totalBytes += static_cast<size_t>(cssStyleResources_[index]->size());
    paths[index] = cssStyleResources_[index]->path();
  }

  auto candidate = std::unique_ptr<S3NativeFontFamily>(new (std::nothrow) S3NativeFontFamily());
  if (!candidate || !candidate->loadStyleSet(paths, pointSize, true)) {
    candidate.reset();
    for (auto& resource : cssStyleResources_) resource.reset();
    return false;
  }
  const int id = makeRuntimeFontId(requested->familyId, candidate->contentFingerprint(), pointSize);
  if (cssRenderer_->getFontMap().count(id) != 0) {
    candidate.reset();
    for (auto& resource : cssStyleResources_) resource.reset();
    return false;
  }
  cssRenderer_->insertFont(id, candidate->epdFamily());
  if (cssRenderer_->getFontMap().count(id) == 0) {
    candidate.reset();
    for (auto& resource : cssStyleResources_) resource.reset();
    return false;
  }
  cssRenderer_->registerFontPointSize(id, pointSize);
  if (cssIdentity_.bitmapFontId > 0 && cssIdentity_.bitmapFontId != id)
    cssRenderer_->setFallbackFont(id, cssIdentity_.bitmapFontId);
  cssStyleFontId_ = id;
  cssStyleFamily_ = std::move(candidate);
  cssStyleSetComplete_ = true;
  LOG_INF("PUBFONT", "Loaded CSS style family=%llu point=%u faces=4 staged_bytes=%u id=%d",
          static_cast<unsigned long long>(requested->familyId), static_cast<unsigned>(pointSize),
          static_cast<unsigned>(totalBytes), id);
  return true;
}

void S3PublisherFontSession::deactivateCssStyleFamily(const bool removeStagedResources) {
  if (cssStyleFontId_ != 0 && cssStyleRenderer_) cssStyleRenderer_->removeFont(cssStyleFontId_);
  cssStyleFontId_ = 0;
  cssStyleFamily_.reset();  // closes its active HalFile before staged paths are removed
  if (removeStagedResources)
    for (auto& resource : cssStyleResources_) resource.reset();
  cssStyleSetComplete_ = false;
  cssStyleSetAttempted_ = false;
  cssStyleFamilyId_ = 0;
  cssStylePointSize_ = 0;
  cssStylePublicationContentIdentity_ = 0;
  cssStylePublicationGeneration_ = 0;
  cssStyleCatalogGeneration_ = 0;
  cssStyleProviderGeneration_ = 0;
}

bool S3PublisherFontSession::hasWholeGlyphCoverage(const std::string_view text,
                                                   const EpdFontFamily::Style style) const {
  if ((!family_ && !cssStyleFamily_) || text.empty()) return false;
  const EpdFontFamily font = cssStyleSetComplete_ ? cssStyleFamily_->epdFamily() : family_->epdFamily();
  const unsigned char* cursor = reinterpret_cast<const unsigned char*>(text.data());
  const unsigned char* const end = cursor + text.size();
  while (cursor < end) {
    const unsigned char* before = cursor;
    const uint32_t codepoint = utf8NextCodepoint(&cursor);
    if (cursor <= before || cursor > end || codepoint == REPLACEMENT_GLYPH || utf8IsArabicCodepoint(codepoint) ||
        !font.hasCodepoint(codepoint, style)) {
      return false;
    }
  }
  return true;
}

bool S3PublisherFontSession::supportsWholeText(const epub_publisher_font_catalog::FaceId faceId,
                                               const uint8_t pointSize, const std::string_view text) const {
  std::array<char, kCssRunBytes> boundedText{};
  if (!copyCssRun(text, boundedText)) return false;
  const unsigned char* cursor = reinterpret_cast<const unsigned char*>(boundedText.data());
  while (*cursor) {
    const uint32_t codepoint = utf8NextCodepoint(&cursor);
    if (codepoint == REPLACEMENT_GLYPH || utf8IsArabicCodepoint(codepoint)) return false;
  }
  auto* self = const_cast<S3PublisherFontSession*>(this);
  if (!self->activateCssFace(faceId, pointSize)) return false;
  const epub_publisher_font_catalog::Face* face = cssCatalog_ ? cssCatalog_->findFace(faceId) : nullptr;
  const auto style = face && face->style == epub_publisher_font_catalog::kItalicStyle
                         ? (face->weightMin >= 600 ? EpdFontFamily::BOLD_ITALIC : EpdFontFamily::ITALIC)
                         : (face && face->weightMin >= 600 ? EpdFontFamily::BOLD : EpdFontFamily::REGULAR);
  return hasWholeGlyphCoverage(std::string_view(boundedText.data(), text.size()), style);
}

bool S3PublisherFontSession::measure(const epub_publisher_font_catalog::FaceId faceId, const uint8_t pointSize,
                                     const std::string_view text, const uint8_t bitmapStyle, int& width) const {
  width = 0;
  std::array<char, kCssRunBytes> boundedText{};
  auto* self = const_cast<S3PublisherFontSession*>(this);
  if ((bitmapStyle & ~0x03u) != 0 || !copyCssRun(text, boundedText) || !self->activateCssFace(faceId, pointSize) ||
      !hasWholeGlyphCoverage(std::string_view(boundedText.data(), text.size()),
                             static_cast<EpdFontFamily::Style>(bitmapStyle))) {
    return false;
  }
  const int activeFontId = cssStyleSetComplete_ ? cssStyleFontId_ : fontId_;
  const auto style = cssStyleSetComplete_ ? static_cast<EpdFontFamily::Style>(bitmapStyle) : EpdFontFamily::REGULAR;
  width = cssRenderer_->getTextWidth(activeFontId, boundedText.data(), style);
  return width >= 0;
}

bool S3PublisherFontSession::draw(const epub_publisher_font_catalog::FaceId faceId, const uint8_t pointSize,
                                  const std::string_view text, const uint8_t bitmapStyle, const int x, const int y,
                                  const bool black) const {
  std::array<char, kCssRunBytes> boundedText{};
  auto* self = const_cast<S3PublisherFontSession*>(this);
  if ((bitmapStyle & ~0x03u) != 0 || !copyCssRun(text, boundedText) || !self->activateCssFace(faceId, pointSize) ||
      !hasWholeGlyphCoverage(std::string_view(boundedText.data(), text.size()),
                             static_cast<EpdFontFamily::Style>(bitmapStyle))) {
    return false;
  }
  // A complete static style set uses its role-specific proxy; the single-face
  // fallback already represents the selected CSS face and must not synthesize.
  const int activeFontId = cssStyleSetComplete_ ? cssStyleFontId_ : fontId_;
  const auto style = cssStyleSetComplete_ ? static_cast<EpdFontFamily::Style>(bitmapStyle) : EpdFontFamily::REGULAR;
  cssRenderer_->drawText(activeFontId, x, y, boundedText.data(), black, style);
  return true;
}

bool S3PublisherFontSession::loadNativeRequest(void* context,
                                               const epub_publisher_font_catalog::NativeFaceRequest& request) {
  auto* self = static_cast<S3PublisherFontSession*>(context);
  if (!self || !self->cssRenderer_ || !self->cssCatalog_ || !self->cssPublication_) return false;
  if (self->cssStyleSetComplete_ && request.publicationContentIdentity == self->cssStylePublicationContentIdentity_ &&
      request.publicationGeneration == self->cssStylePublicationGeneration_ &&
      request.catalogGeneration == self->cssStyleCatalogGeneration_ && request.pointSize == self->cssStylePointSize_) {
    const epub_publisher_font_catalog::Face* face = self->cssCatalog_->findFace(request.faceId);
    if (face && face->familyId == self->cssStyleFamilyId_) {
      for (const auto& resource : self->cssStyleResources_) {
        if (resource && resource->stableIdentity() == request.fontContentIdentity) {
          LOG_INF("PUBFONT", "Activated shared publisher face=%llu point=%u bytes=%u id=%d",
                  static_cast<unsigned long long>(request.faceId), static_cast<unsigned>(request.pointSize),
                  static_cast<unsigned>(resource->size()), self->cssStyleFontId_);
          return true;
        }
      }
    }
  }
  auto provider = self->cssPublication_->provider(*self->cssCatalog_);
  return self->loadFace(*self->cssRenderer_, *self->cssCatalog_, provider, request.faceId,
                        request.publicationContentIdentity, request.publicationGeneration, request.catalogGeneration,
                        request.fontContentIdentity, self->cssProviderGeneration_, request.pointSize,
                        self->cssIdentity_.bitmapFontId);
}

void S3PublisherFontSession::releaseNativeRequest(void* context, const epub_publisher_font_catalog::FaceId faceId) {
  auto* self = static_cast<S3PublisherFontSession*>(context);
  (void)faceId;
  if (self && self->cssRenderer_) self->deactivate(*self->cssRenderer_);
}

void S3PublisherFontSession::deactivate(GfxRenderer& renderer) {
  if (renderer_ && renderer_ != &renderer) {
    deactivate(*renderer_);
    return;
  }
  if (fontId_ != 0) {
    // The unified baseline's insertFont/removeFont pair owns renderer map
    // registration; this session retains EpdFontData until after removal.
    renderer.removeFont(fontId_);
    fontId_ = 0;
  }
  family_.reset();
  renderer_ = nullptr;
  familyId_ = 0;
  pointSize_ = 0;
}

void S3PublisherFontSession::releaseFace(const epub_publisher_font_catalog::FaceId faceId) {
  if (renderer_ && faceId_ == faceId) deactivate(*renderer_);
}

void S3PublisherFontSession::release(GfxRenderer& renderer) {
  nativeFaces_.reset();
  deactivateCssStyleFamily(true);
  deactivate(renderer);
  stagedResource_.reset();
  familyId_ = 0;
  faceId_ = 0;
  publicationContentIdentity_ = 0;
  publicationGeneration_ = 0;
  catalogGeneration_ = 0;
  fontContentIdentity_ = 0;
  providerGeneration_ = 0;
  pointSize_ = 0;
  cssEpub_ = nullptr;
  cssCatalog_ = nullptr;
  cssPublication_ = nullptr;
  cssRenderer_ = nullptr;
  cssIdentity_ = {};
  cssPublicationContentIdentity_ = 0;
  cssPublicationGeneration_ = 0;
  cssCatalogGeneration_ = 0;
  cssProviderGeneration_ = 0;
  cssStyleRenderer_ = nullptr;
  cssPassFailureSet_ = false;
  cssPassDiagnosticLogged_ = false;
}

#endif  // FREEINK_CAP_NATIVE_FONTS
