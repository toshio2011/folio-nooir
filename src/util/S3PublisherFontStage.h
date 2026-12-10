#pragma once

#include "EpubPublisherFontResourceProvider.h"

#include <cstddef>
#include <cstdint>

// Bounded adapter between the shared validated resource stream and an SD
// backed random-access font source. The implementation owns at most one
// temporary file and never buffers a complete font in RAM.
class S3PublisherFontStage {
 public:
  struct FileOps {
    void* context = nullptr;
    bool (*openWrite)(void* context, const char* path) = nullptr;
    size_t (*write)(void* context, const uint8_t* bytes, size_t size) = nullptr;
    bool (*finish)(void* context, bool sync) = nullptr;
    uint64_t (*size)(void* context, const char* path) = nullptr;
    bool (*exists)(void* context, const char* path) = nullptr;
    bool (*remove)(void* context, const char* path) = nullptr;
    bool (*rename)(void* context, const char* from, const char* to) = nullptr;
  };

  S3PublisherFontStage(const char* temporaryPath, const char* committedPath, FileOps ops)
      : temporaryPath_(temporaryPath), committedPath_(committedPath), ops_(ops) {}
  ~S3PublisherFontStage() { abort(); }
  S3PublisherFontStage(const S3PublisherFontStage&) = delete;
  S3PublisherFontStage& operator=(const S3PublisherFontStage&) = delete;

  epub_publisher_font_catalog::StagedResourceSink sink() {
    return {this, beginThunk, writeThunk, commitThunk, abortThunk};
  }

  bool active() const { return active_; }
  bool hasCommittedResource() const { return committedValid_; }
  epub_publisher_font_catalog::FaceId committedFaceId() const { return committedFaceId_; }
  const epub_publisher_font_catalog::ResourceInfo& committedInfo() const { return committedInfo_; }

  bool committedMatches(const epub_publisher_font_catalog::FaceId faceId,
                        const epub_publisher_font_catalog::ResourceInfo& info) const {
    return committedValid_ && committedFaceId_ == faceId && committedInfo_.size == info.size &&
           committedInfo_.crc32 == info.crc32 && committedInfo_.generation == info.generation &&
           committedPath_ && ops_.size && ops_.size(ops_.context, committedPath_) == info.size;
  }

 private:
  static bool beginThunk(void* context, const epub_publisher_font_catalog::Face& face,
                         const epub_publisher_font_catalog::ResourceInfo& info) {
    return context && static_cast<S3PublisherFontStage*>(context)->begin(face, info);
  }
  static bool writeThunk(void* context, const uint8_t* bytes, size_t size) {
    return context && static_cast<S3PublisherFontStage*>(context)->write(bytes, size);
  }
  static bool commitThunk(void* context) {
    return context && static_cast<S3PublisherFontStage*>(context)->commit();
  }
  static void abortThunk(void* context) {
    if (context) static_cast<S3PublisherFontStage*>(context)->abort();
  }

  bool begin(const epub_publisher_font_catalog::Face& face,
             const epub_publisher_font_catalog::ResourceInfo& info) {
    if (active_ || face.id == 0 || info.size == 0 ||
        info.size > epub_publisher_font_catalog::kMaxFontResourceBytes || !temporaryPath_ || !committedPath_ ||
        !ops_.openWrite || !ops_.write || !ops_.finish || !ops_.size || !ops_.exists || !ops_.remove ||
        !ops_.rename) {
      return false;
    }
    if (ops_.exists(ops_.context, temporaryPath_) && !ops_.remove(ops_.context, temporaryPath_)) return false;
    if (!ops_.openWrite(ops_.context, temporaryPath_)) return false;
    active_ = true;
    faceId_ = face.id;
    expected_ = info;
    written_ = 0;
    return true;
  }

  bool write(const uint8_t* bytes, const size_t size) {
    if (!active_ || !bytes || size == 0 || size > expected_.size - written_) return false;
    const size_t count = ops_.write(ops_.context, bytes, size);
    if (count > size) return failActive();
    written_ += count;
    return count == size;
  }

  bool commit() {
    if (!active_ || written_ != expected_.size) return failActive();
    const bool finished = ops_.finish(ops_.context, true);
    active_ = false;
    if (!finished) return failActive();
    if (ops_.size(ops_.context, temporaryPath_) != expected_.size) return removeTemporary();

    // FAT rename commonly refuses to replace an existing destination. The
    // validated temporary remains intact until this point; the committed font
    // is disposable cache data and can always be restreamed after a promotion
    // failure.
    if (ops_.exists(ops_.context, committedPath_)) {
      committedValid_ = false;
      if (!ops_.remove(ops_.context, committedPath_)) return removeTemporary();
    }
    if (!ops_.rename(ops_.context, temporaryPath_, committedPath_)) return removeTemporary();
    committedFaceId_ = faceId_;
    committedInfo_ = expected_;
    committedValid_ = true;
    faceId_ = 0;
    expected_ = {};
    written_ = 0;
    return true;
  }

  bool failActive() {
    if (active_) ops_.finish(ops_.context, false);
    active_ = false;
    faceId_ = 0;
    expected_ = {};
    written_ = 0;
    if (temporaryPath_ && ops_.exists && ops_.remove && ops_.exists(ops_.context, temporaryPath_)) {
      ops_.remove(ops_.context, temporaryPath_);
    }
    return false;
  }

  bool removeTemporary() {
    if (ops_.exists(ops_.context, temporaryPath_)) ops_.remove(ops_.context, temporaryPath_);
    faceId_ = 0;
    expected_ = {};
    written_ = 0;
    return false;
  }

  void abort() {
    if (active_) {
      ops_.finish(ops_.context, false);
      active_ = false;
    }
    if (temporaryPath_ && ops_.exists && ops_.remove && ops_.exists(ops_.context, temporaryPath_)) {
      ops_.remove(ops_.context, temporaryPath_);
    }
    faceId_ = 0;
    expected_ = {};
    written_ = 0;
  }

  const char* temporaryPath_ = nullptr;
  const char* committedPath_ = nullptr;
  FileOps ops_{};
  epub_publisher_font_catalog::ResourceInfo expected_{};
  epub_publisher_font_catalog::ResourceInfo committedInfo_{};
  epub_publisher_font_catalog::FaceId faceId_ = 0;
  epub_publisher_font_catalog::FaceId committedFaceId_ = 0;
  size_t written_ = 0;
  bool active_ = false;
  bool committedValid_ = false;
};
