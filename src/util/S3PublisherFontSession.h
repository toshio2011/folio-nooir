#pragma once

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <array>
#include <cstdint>
#include <memory>

#include "EpubPublisherFontCatalog.h"
#include "EpubPublisherFontRenderCache.h"
#include "EpubPublisherFontResourceProvider.h"
#include "S3NativeFontFamily.h"
#include "S3PublisherFontStaging.h"

class Epub;
class GfxRenderer;
namespace epub_publisher_font_catalog {
class EpubPublicationFontAdapter;
}

// One Reader-scoped publisher face. The EPUB/provider is consulted only while
// staging; the committed SD source then owns its file until release().
class S3PublisherFontSession final : public epub_publisher_font_catalog::PageCssRunTable::TextAdapter {
 public:
  S3PublisherFontSession() = default;
  ~S3PublisherFontSession();
  S3PublisherFontSession(const S3PublisherFontSession&) = delete;
  S3PublisherFontSession& operator=(const S3PublisherFontSession&) = delete;

  bool load(Epub& epub, GfxRenderer& renderer, epub_publisher_font_catalog::FamilyId familyId, uint8_t pointSize,
            int fallbackFontId);
  // Stage/validate the selected face before NativeFaceRequest is finalized so
  // the shared request can carry this source's canonical content identity.
  // Repeated calls for the same full resource identity are warm and do not
  // stream the font again.
  bool prepareFace(const epub_publisher_font_catalog::ReadOnlyFontResourceProvider& provider,
                   epub_publisher_font_catalog::FaceId faceId, uint64_t publicationContentIdentity,
                   uint64_t publicationGeneration, uint64_t catalogGeneration, uint64_t providerGeneration,
                   uint64_t& fontContentIdentity);
  // Callback-ready entry point for the shared CSS resolver. The full identity
  // tuple is passed without rehashing so stage reuse follows
  // NativeFaceRequest::sameResource; fontContentIdentity must equal the
  // staged source's canonical stableIdentity.
  bool loadFace(GfxRenderer& renderer, const epub_publisher_font_catalog::Catalog& catalog,
                const epub_publisher_font_catalog::ReadOnlyFontResourceProvider& provider,
                epub_publisher_font_catalog::FaceId faceId, uint64_t publicationContentIdentity,
                uint64_t publicationGeneration, uint64_t catalogGeneration, uint64_t fontContentIdentity,
                uint64_t providerGeneration, uint8_t pointSize, int fallbackFontId);
  void bindCssRenderer(Epub& epub, GfxRenderer& renderer, const epub_publisher_font_catalog::Catalog& catalog,
                       epub_publisher_font_catalog::EpubPublicationFontAdapter& publication,
                       const epub_publisher_font_catalog::ReaderFontCacheIdentity& identity,
                       uint64_t publicationContentIdentity, uint64_t publicationGeneration, uint64_t catalogGeneration,
                       uint64_t providerGeneration);
  void beginPagePass();
  void endPagePass() {}
  bool supportsWholeText(epub_publisher_font_catalog::FaceId faceId, uint8_t pointSize,
                         std::string_view text) const override;
  bool measure(epub_publisher_font_catalog::FaceId faceId, uint8_t pointSize, std::string_view text,
               uint8_t bitmapStyle, int& width) const override;
  bool draw(epub_publisher_font_catalog::FaceId faceId, uint8_t pointSize, std::string_view text, uint8_t bitmapStyle,
            int x, int y, bool black) const override;
  // Drops renderer residency but retains the single validated SD stage for an
  // identical resource request during the current Reader session.
  void deactivate(GfxRenderer& renderer);
  void releaseFace(epub_publisher_font_catalog::FaceId faceId);
  void release(GfxRenderer& renderer);
  int fontId() const { return fontId_; }

 private:
  bool activateCssFace(epub_publisher_font_catalog::FaceId faceId, uint8_t pointSize);
  bool prepareCssStyleSet(epub_publisher_font_catalog::FaceId faceId, uint8_t pointSize);
  void deactivateCssStyleFamily(bool removeStagedResources);
  bool hasWholeGlyphCoverage(std::string_view text, EpdFontFamily::Style style = EpdFontFamily::REGULAR) const;
  static bool loadNativeRequest(void* context, const epub_publisher_font_catalog::NativeFaceRequest& request);
  static void releaseNativeRequest(void* context, epub_publisher_font_catalog::FaceId faceId);
  std::unique_ptr<S3NativeFontFamily> family_;
  std::unique_ptr<S3PublisherFontStagedResource> stagedResource_;
  GfxRenderer* renderer_ = nullptr;
  int fontId_ = 0;
  epub_publisher_font_catalog::FamilyId familyId_ = 0;
  epub_publisher_font_catalog::FaceId faceId_ = 0;
  uint64_t publicationContentIdentity_ = 0;
  uint64_t publicationGeneration_ = 0;
  uint64_t catalogGeneration_ = 0;
  uint64_t fontContentIdentity_ = 0;
  uint64_t providerGeneration_ = 0;
  uint8_t pointSize_ = 0;
  Epub* cssEpub_ = nullptr;
  const epub_publisher_font_catalog::Catalog* cssCatalog_ = nullptr;
  epub_publisher_font_catalog::EpubPublicationFontAdapter* cssPublication_ = nullptr;
  GfxRenderer* cssRenderer_ = nullptr;
  epub_publisher_font_catalog::ReaderFontCacheIdentity cssIdentity_{};
  uint64_t cssPublicationContentIdentity_ = 0;
  uint64_t cssPublicationGeneration_ = 0;
  uint64_t cssCatalogGeneration_ = 0;
  uint64_t cssProviderGeneration_ = 0;
  static constexpr uint64_t kMaximumCssStyleSetStageBytes = 4u * 1024u * 1024u;
  std::array<std::unique_ptr<S3PublisherFontStagedResource>, 4> cssStyleResources_{};
  std::unique_ptr<S3NativeFontFamily> cssStyleFamily_;
  GfxRenderer* cssStyleRenderer_ = nullptr;
  int cssStyleFontId_ = 0;
  epub_publisher_font_catalog::FamilyId cssStyleFamilyId_ = 0;
  uint64_t cssStylePublicationContentIdentity_ = 0;
  uint64_t cssStylePublicationGeneration_ = 0;
  uint64_t cssStyleCatalogGeneration_ = 0;
  uint64_t cssStyleProviderGeneration_ = 0;
  uint8_t cssStylePointSize_ = 0;
  bool cssStyleSetAttempted_ = false;
  bool cssStyleSetComplete_ = false;
  epub_publisher_font_catalog::FaceId cssFailedFaceId_ = 0;
  uint8_t cssFailedPointSize_ = 0;
  bool cssPassFailureSet_ = false;
  bool cssPassDiagnosticLogged_ = false;
  epub_publisher_font_catalog::NativeFaceSession nativeFaces_{this, &S3PublisherFontSession::loadNativeRequest,
                                                              &S3PublisherFontSession::releaseNativeRequest};
};

#endif  // FREEINK_CAP_NATIVE_FONTS
