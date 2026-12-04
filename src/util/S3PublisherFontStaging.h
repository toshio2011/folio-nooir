#pragma once

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include "EpubPublisherFontResourceProvider.h"
#include "S3NativeFontFamily.h"

#include <memory>

// Adapts C3's validated streamed EPUB face provider to the S3 random-access
// font source. The only intermediate copy is a bounded, private SD file. Its
// owner removes the committed file when the native FreeType face is released.
class S3PublisherFontStaging final {
 public:
  static constexpr size_t kMaximumFontBytes = epub_publisher_font_catalog::kMaxFontResourceBytes;
  static constexpr size_t kMaximumChunkBytes = epub_publisher_font_catalog::kMaxFontResourceChunkBytes;

  // Call once after Storage.begin() on boot. Only files in the bridge's private
  // directory are removed; a power loss can leave a staging file behind.
  static bool cleanupOrphanedFiles();

  // Streams one already-discovered C3 face into a verified SD staging file,
  // then returns an owning random-access source suitable for S3NativeFontFamily.
  // The provider/catalog/EPUB must remain alive only for this synchronous call.
  static epub_publisher_font_catalog::ResourceStatus stage(
      const epub_publisher_font_catalog::ReadOnlyFontResourceProvider& provider,
      epub_publisher_font_catalog::FaceId faceId, uint64_t expectedGeneration, uint16_t pointSize,
      std::unique_ptr<S3NativeFontSource>& source,
      epub_publisher_font_catalog::ResourceInfo* resultInfo = nullptr);
};

#endif  // FREEINK_CAP_NATIVE_FONTS
