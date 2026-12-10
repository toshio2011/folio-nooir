#include "S3PublisherFontSession.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include "EpubPublisherFontEpubAdapter.h"
#include "S3PublisherFontStaging.h"

#include <Epub.h>
#include <GfxRenderer.h>
#include <Logging.h>

#include <new>

namespace {
int makeRuntimeFontId(const uint64_t familyId, const uint32_t fingerprint, const uint8_t pointSize) {
  uint32_t hash = 2166136261u;
  const auto add = [&hash](const uint8_t* bytes, size_t count) {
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

bool S3PublisherFontSession::load(Epub& epub, GfxRenderer& renderer,
                                  const epub_publisher_font_catalog::FamilyId familyId,
                                  const uint8_t pointSize, const int fallbackFontId) {
  if (family_ && renderer_ == &renderer && familyId_ == familyId && pointSize_ == pointSize) return true;
  release(renderer);
  if (familyId == 0 || pointSize < 8 || pointSize > 22) return false;

  epub_publisher_font_catalog::EpubPublicationFontAdapter adapter(epub);
  epub_publisher_font_catalog::Catalog catalog;
  const auto report = adapter.discover(catalog);
  if (report.staleGeneration || report.stylesheetListUnavailable || report.acceptedFaces == 0) {
    LOG_ERR("PUBFONT", "Discovery incomplete family=%llu accepted=%u stale=%u stylesheets=%u",
            static_cast<unsigned long long>(familyId), static_cast<unsigned>(report.acceptedFaces),
            report.staleGeneration ? 1U : 0U, report.stylesheetListUnavailable ? 0U : 1U);
    return false;
  }
  const auto* face = catalog.selectFace(familyId, 400, epub_publisher_font_catalog::kNormalStyle);
  if (!face) {
    LOG_ERR("PUBFONT", "Selected family not found family=%llu accepted=%u",
            static_cast<unsigned long long>(familyId), static_cast<unsigned>(report.acceptedFaces));
    return false;
  }

  const auto provider = adapter.provider(catalog);
  std::unique_ptr<S3NativeFontSource> source;
  epub_publisher_font_catalog::ResourceInfo info{};
  const auto status =
      S3PublisherFontStaging::stage(provider, face->id, adapter.generation(), pointSize, source, &info);
  if (status != epub_publisher_font_catalog::ResourceStatus::Ok || !source) {
    LOG_ERR("PUBFONT", "Staging publisher face failed status=%u", static_cast<unsigned>(status));
    return false;
  }

  auto candidate = std::unique_ptr<S3NativeFontFamily>(new (std::nothrow) S3NativeFontFamily());
  if (!candidate || !candidate->load(std::move(source), pointSize, true)) {
    LOG_ERR("PUBFONT", "Native face rejected family=%llu bytes=%u", static_cast<unsigned long long>(familyId),
            static_cast<unsigned>(info.size));
    return false;
  }
  const int id = makeRuntimeFontId(familyId, candidate->contentFingerprint(), pointSize);
  if (renderer.getFontMap().count(id) != 0) {
    LOG_ERR("PUBFONT", "Publisher runtime font ID collision");
    return false;
  }
  renderer.insertFont(id, candidate->epdFamily());
  if (renderer.getFontMap().count(id) == 0) {
    LOG_ERR("PUBFONT", "Publisher runtime font registration failed");
    return false;
  }
  renderer.registerFontPointSize(id, pointSize);
  if (fallbackFontId > 0 && fallbackFontId != id) renderer.setFallbackFont(id, fallbackFontId);
  family_ = std::move(candidate);
  renderer_ = &renderer;
  fontId_ = id;
  familyId_ = familyId;
  pointSize_ = pointSize;
  LOG_INF("PUBFONT", "Loaded publisher family=%llu point=%u bytes=%u id=%d",
          static_cast<unsigned long long>(familyId), static_cast<unsigned>(pointSize),
          static_cast<unsigned>(info.size), id);
  return true;
}

#endif  // FREEINK_CAP_NATIVE_FONTS
