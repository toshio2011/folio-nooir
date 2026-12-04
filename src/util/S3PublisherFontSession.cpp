#include "S3PublisherFontSession.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include "EpubPublisherFontEpubAdapter.h"
#include "S3PublisherFontStaging.h"

#include <Epub.h>
#include <GfxRenderer.h>
#include <Logging.h>

#include <new>

namespace {
uint8_t readerPointSize(const uint8_t size) {
  static constexpr uint8_t sizes[] = {12, 14, 16, 18};
  return sizes[size < sizeof(sizes) ? size : 1];
}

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

S3PublisherFontSession::~S3PublisherFontSession() {
  if (renderer_) release(*renderer_);
  else family_.reset();
}

bool S3PublisherFontSession::load(Epub& epub, GfxRenderer& renderer,
                                  const epub_publisher_font_catalog::FamilyId familyId,
                                  const uint8_t pointSize, const int fallbackFontId) {
  if (family_ && renderer_ == &renderer && familyId_ == familyId && pointSize_ == pointSize) return true;
  release(renderer);
  if (familyId == 0 || pointSize == 0) return false;

  epub_publisher_font_catalog::EpubPublicationFontAdapter adapter(epub);
  epub_publisher_font_catalog::Catalog catalog;
  const auto report = adapter.discover(catalog);
  if (report.staleGeneration || report.stylesheetListUnavailable) {
    LOG_INF("PUBFONT", "Discovery unavailable stale=%u stylesheets_unavailable=%u scanned=%u",
            static_cast<unsigned>(report.staleGeneration),
            static_cast<unsigned>(report.stylesheetListUnavailable),
            static_cast<unsigned>(report.stylesheetsScanned));
    return false;
  }
  if (report.acceptedFaces == 0) {
    LOG_INF("PUBFONT", "Discovery found no publisher faces scanned=%u rejected=%u unreadable=%u",
            static_cast<unsigned>(report.stylesheetsScanned), static_cast<unsigned>(report.rejectedFaces),
            static_cast<unsigned>(report.unreadableStylesheets));
    return false;
  }
  const auto* face = catalog.selectFace(familyId, 400, epub_publisher_font_catalog::kNormalStyle);
  if (!face) {
    LOG_INF("PUBFONT", "Requested publisher family missing id=%llu faces=%u families=%u",
            static_cast<unsigned long long>(familyId), static_cast<unsigned>(catalog.faceCount),
            static_cast<unsigned>(catalog.count));
    return false;
  }

  const auto provider = adapter.provider(catalog);
  std::unique_ptr<S3NativeFontSource> source;
  epub_publisher_font_catalog::ResourceInfo info{};
  const auto status = S3PublisherFontStaging::stage(provider, face->id, adapter.generation(), pointSize, source, &info);
  if (status != epub_publisher_font_catalog::ResourceStatus::Ok || !source) {
    LOG_ERR("PUBFONT", "Staging publisher face failed status=%u", static_cast<unsigned>(status));
    return false;
  }

  auto candidate = std::unique_ptr<S3NativeFontFamily>(new (std::nothrow) S3NativeFontFamily());
  if (!candidate || !candidate->load(std::move(source), pointSize, true)) return false;
  const int id = makeRuntimeFontId(familyId, candidate->contentFingerprint(), pointSize);
  if (renderer.getFontMap().count(id) != 0 ||
      !renderer.registerRuntimeFontFamily(id, candidate->epdFamily(), pointSize)) {
    LOG_ERR("PUBFONT", "Publisher runtime font ID collision");
    return false;
  }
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

void S3PublisherFontSession::release(GfxRenderer& renderer) {
  if (fontId_ != 0) {
    renderer.removeFallbackFont(fontId_);
    renderer.unregisterRuntimeFontFamily(fontId_);
    fontId_ = 0;
  }
  family_.reset();
  renderer_ = nullptr;
  familyId_ = 0;
  pointSize_ = 0;
}

#endif  // FREEINK_CAP_NATIVE_FONTS
