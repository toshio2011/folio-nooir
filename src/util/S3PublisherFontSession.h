#pragma once

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include "EpubPublisherFontCatalog.h"
#include "S3NativeFontFamily.h"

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
  void release(GfxRenderer& renderer);
  int fontId() const { return fontId_; }

 private:
  std::unique_ptr<S3NativeFontFamily> family_;
  GfxRenderer* renderer_ = nullptr;
  int fontId_ = 0;
  epub_publisher_font_catalog::FamilyId familyId_ = 0;
  uint8_t pointSize_ = 0;
};

#endif  // FREEINK_CAP_NATIVE_FONTS
