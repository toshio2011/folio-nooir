#pragma once

#include <HalStorage.h>

#include "S3PublisherFontStage.h"

// Concrete Pro/Classic bridge using the existing HalStorage ownership and
// filesystem APIs. The committed file is a disposable one-face cache; the
// separate temporary file is promoted only after the shared provider validates
// length, sfnt signature, CRC and resource generation. Release the active
// S3NativeFontFamily/source before replacing its committed path.
class S3PublisherFontHalStage {
 public:
  S3PublisherFontHalStage(const char* temporaryPath, const char* committedPath)
      : stage_(temporaryPath, committedPath,
               S3PublisherFontStage::FileOps{this, openWrite, write, finish, size, exists, remove, rename}) {}

  epub_publisher_font_catalog::StagedResourceSink sink() { return stage_.sink(); }
  bool active() const { return stage_.active(); }
  bool hasCommittedResource() const { return stage_.hasCommittedResource(); }
  epub_publisher_font_catalog::FaceId committedFaceId() const { return stage_.committedFaceId(); }
  const epub_publisher_font_catalog::ResourceInfo& committedInfo() const { return stage_.committedInfo(); }
  bool committedMatches(epub_publisher_font_catalog::FaceId faceId,
                        const epub_publisher_font_catalog::ResourceInfo& info) const {
    return stage_.committedMatches(faceId, info);
  }

 private:
  static bool openWrite(void* context, const char* path) {
    auto* self = static_cast<S3PublisherFontHalStage*>(context);
    if (!self || self->file_.isOpen()) return false;
    self->file_ = Storage.open(path, O_WRITE | O_CREAT | O_TRUNC);
    return self->file_.isOpen();
  }
  static size_t write(void* context, const uint8_t* bytes, const size_t size) {
    auto* self = static_cast<S3PublisherFontHalStage*>(context);
    return self && self->file_.isOpen() ? self->file_.write(bytes, size) : 0;
  }
  static bool finish(void* context, const bool sync) {
    auto* self = static_cast<S3PublisherFontHalStage*>(context);
    if (!self || !self->file_.isOpen()) return false;
    const bool synced = !sync || self->file_.sync();
    return self->file_.close() && synced;
  }
  static uint64_t size(void*, const char* path) {
    HalFile file = Storage.open(path, O_RDONLY);
    if (!file.isOpen()) return UINT64_MAX;
    const uint64_t result = file.fileSize64();
    file.close();
    return result;
  }
  static bool exists(void*, const char* path) { return Storage.exists(path); }
  static bool remove(void*, const char* path) { return Storage.remove(path); }
  static bool rename(void*, const char* from, const char* to) { return Storage.rename(from, to); }

  HalFile file_;
  S3PublisherFontStage stage_;
};
