#include "S3PublisherFontSession.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <GfxRenderer.h>
#include <Logging.h>

#include <new>

#include "S3PublisherFontStaging.h"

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
  else {
    family_.reset();
    stagedResource_.reset();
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
}

#endif  // FREEINK_CAP_NATIVE_FONTS
