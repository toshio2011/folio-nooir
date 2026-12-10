#pragma once

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include "EpubPublisherFontCatalog.h"
#include "EpubPublisherFontResourceProvider.h"
#include "S3NativeFontFamily.h"
#include "S3PublisherFontStaging.h"

#include <cstdint>
#include <memory>

class Epub;
class GfxRenderer;

// One Reader-scoped publisher face. The EPUB/provider is consulted only while
// staging; the committed SD source then owns its file until release().
class S3PublisherFontSession final {
 public:
  S3PublisherFontSession() = default;
  ~S3PublisherFontSession();
  S3PublisherFontSession(const S3PublisherFontSession&) = delete;
  S3PublisherFontSession& operator=(const S3PublisherFontSession&) = delete;

  bool load(Epub& epub, GfxRenderer& renderer, epub_publisher_font_catalog::FamilyId familyId,
            uint8_t pointSize, int fallbackFontId);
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
  // Drops renderer residency but retains the single validated SD stage for an
  // identical resource request during the current Reader session.
  void deactivate(GfxRenderer& renderer);
  void releaseFace(epub_publisher_font_catalog::FaceId faceId);
  void release(GfxRenderer& renderer);
  int fontId() const { return fontId_; }

 private:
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
};

#endif  // FREEINK_CAP_NATIVE_FONTS
