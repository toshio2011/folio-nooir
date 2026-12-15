#pragma once

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <cstdint>
#include <memory>
#include <string>

#include "EpubPublisherFontResourceProvider.h"
#include "S3NativeFontFamily.h"

// Adapts C3's validated streamed EPUB face provider to the S3 random-access
// font source. The only intermediate copy is a bounded, private SD file. Its
// owner removes the committed file when the native FreeType face is released.
class S3PublisherFontStagedResource final {
 public:
  ~S3PublisherFontStagedResource();
  S3PublisherFontStagedResource(const S3PublisherFontStagedResource&) = delete;
  S3PublisherFontStagedResource& operator=(const S3PublisherFontStagedResource&) = delete;

  std::unique_ptr<S3NativeFontSource> openSource() const;
  const std::string& path() const { return path_; }
  uint64_t size() const { return size_; }
  uint32_t stableIdentity() const { return identity_; }

 private:
  friend class S3PublisherFontStaging;
  S3PublisherFontStagedResource(std::string path, uint64_t size, uint32_t identity);
  std::string path_;
  uint64_t size_ = 0;
  uint32_t identity_ = 0;
};

class S3PublisherFontStaging final {
 public:
  static constexpr size_t kMaximumFontBytes = epub_publisher_font_catalog::kMaxFontResourceBytes;
  static constexpr size_t kMaximumChunkBytes = epub_publisher_font_catalog::kMaxFontResourceChunkBytes;

  // Call once after Storage.begin() on boot. Only files in the bridge's private
  // directory are removed; a power loss can leave a staging file behind.
  static bool cleanupOrphanedFiles();

  // Retains one validated SD file independently of a live FreeType face.
  // openSource() can be repeated after a face is released to activate another
  // point size without restreaming or retaining font bytes in RAM.
  static epub_publisher_font_catalog::ResourceStatus stageResource(
      const epub_publisher_font_catalog::ReadOnlyFontResourceProvider& provider,
      epub_publisher_font_catalog::FaceId faceId, uint64_t expectedGeneration,
      std::unique_ptr<S3PublisherFontStagedResource>& resource,
      epub_publisher_font_catalog::ResourceInfo* resultInfo = nullptr);

  // Streams one already-discovered C3 face into a verified SD staging file,
  // then returns an owning random-access source suitable for S3NativeFontFamily.
  // The provider/catalog/EPUB must remain alive only for this synchronous call.
  static epub_publisher_font_catalog::ResourceStatus stage(
      const epub_publisher_font_catalog::ReadOnlyFontResourceProvider& provider,
      epub_publisher_font_catalog::FaceId faceId, uint64_t expectedGeneration, uint16_t pointSize,
      std::unique_ptr<S3NativeFontSource>& source, epub_publisher_font_catalog::ResourceInfo* resultInfo = nullptr);
};

#endif  // FREEINK_CAP_NATIVE_FONTS
