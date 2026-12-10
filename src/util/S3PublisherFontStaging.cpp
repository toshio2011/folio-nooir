#include "S3PublisherFontStaging.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <HalStorage.h>
#include <Logging.h>

#include <array>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <utility>

namespace {
using namespace epub_publisher_font_catalog;

constexpr char kStageDirectory[] = "/.crosspoint/publisher-font-stage";
constexpr uint32_t kCrcInitial = 0xffffffffu;
std::atomic<uint32_t> gStageNonce{1};

uint32_t crcByte(uint32_t crc, const uint8_t byte) {
  crc ^= byte;
  for (uint8_t bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  return crc;
}

uint32_t crcUpdate(uint32_t crc, const uint8_t* bytes, const size_t size) {
  for (size_t i = 0; i < size; ++i) crc = crcByte(crc, bytes[i]);
  return crc;
}

class StagedPublisherFontSource final : public S3NativeFontSource {
 public:
  StagedPublisherFontSource(HalFile file, std::string path, const uint64_t size, const uint32_t identity,
                            const bool removeOnDestroy)
      : file_(std::move(file)), path_(std::move(path)), size_(size), identity_(identity),
        removeOnDestroy_(removeOnDestroy) {}
  ~StagedPublisherFontSource() override {
    if (file_.isOpen()) file_.close();
    if (removeOnDestroy_ && !path_.empty() && Storage.exists(path_.c_str())) {
      if (!Storage.remove(path_.c_str())) {
        LOG_ERR("PUBFONT", "Could not remove staged face after renderer release");
      } else {
        LOG_INF("PUBFONT", "Removed staged publisher face");
      }
    }
  }

  uint64_t size() const override { return size_; }
  uint32_t stableIdentity() const override { return identity_; }
  unsigned long readAt(const unsigned long offset, unsigned char* buffer, const unsigned long count) override {
    if (!file_.isOpen() || !buffer || offset >= size_) return 0;
    const uint64_t remaining = size_ - offset;
    const size_t bounded = static_cast<size_t>(count < remaining ? count : remaining);
    if (!file_.seek64(offset)) return 0;
    const int read = file_.read(buffer, bounded);
    return read > 0 ? static_cast<unsigned long>(read) : 0;
  }

 private:
  HalFile file_;
  std::string path_;
  uint64_t size_ = 0;
  uint32_t identity_ = 0;
  bool removeOnDestroy_ = true;
};

class StageContext final {
 public:
  ~StageContext() { abort(); }

  static bool begin(void* context, const Face& face, const ResourceInfo& info) {
    auto& self = *static_cast<StageContext*>(context);
    if (self.started_ || info.size < 12 || info.size > S3PublisherFontStaging::kMaximumFontBytes) return false;
    if (!Storage.ensureDirectoryExists(kStageDirectory)) return false;

    self.faceId_ = face.id;
    self.generation_ = info.generation;
    self.expectedSize_ = info.size;
    self.expectedCrc_ = info.crc32;
    self.nonce_ = gStageNonce.fetch_add(1, std::memory_order_relaxed);
    if (!self.nonce_) self.nonce_ = gStageNonce.fetch_add(1, std::memory_order_relaxed);

    char stem[80];
    const int count = std::snprintf(stem, sizeof(stem), "%016llx_%016llx_%08lx",
                                    static_cast<unsigned long long>(self.generation_),
                                    static_cast<unsigned long long>(self.faceId_),
                                    static_cast<unsigned long>(self.nonce_));
    if (count <= 0 || static_cast<size_t>(count) >= sizeof(stem)) return false;
    const char* extension = face.format == FontFormat::TrueType ? ".ttf" : ".otf";
    self.finalPath_ = std::string(kStageDirectory) + "/" + stem + extension;
    self.tempPath_ = self.finalPath_ + ".tmp";
    self.output_ = Storage.open(self.tempPath_.c_str(), O_RDWR | O_CREAT | O_TRUNC);
    if (!self.output_.isOpen()) {
      self.resetPaths();
      return false;
    }
    self.started_ = true;
    return true;
  }

  static bool write(void* context, const uint8_t* bytes, const size_t size) {
    auto& self = *static_cast<StageContext*>(context);
    if (!self.started_ || self.committed_ || !bytes || size == 0 ||
        size > S3PublisherFontStaging::kMaximumChunkBytes || self.written_ > self.expectedSize_ ||
        size > self.expectedSize_ - self.written_) return false;
    if (self.output_.write(bytes, size) != size) return false;
    self.written_ += size;
    return true;
  }

  static bool commit(void* context) {
    auto& self = *static_cast<StageContext*>(context);
    if (!self.started_ || self.committed_ || self.written_ != self.expectedSize_) return false;
    self.output_.flush();
    if (!self.output_.close()) return false;

    auto verify = Storage.open(self.tempPath_.c_str(), O_RDONLY);
    if (!verify.isOpen() || verify.fileSize64() != self.expectedSize_) {
      verify.close();
      return false;
    }

    std::array<uint8_t, 1024> bytes{};
    std::array<uint8_t, 4> signature{};
    size_t signatureBytes = 0;
    size_t total = 0;
    uint32_t crc = kCrcInitial;
    while (total < self.expectedSize_) {
      const size_t want = std::min(bytes.size(), static_cast<size_t>(self.expectedSize_ - total));
      const int count = verify.read(bytes.data(), want);
      if (count <= 0 || static_cast<size_t>(count) != want) {
        verify.close();
        return false;
      }
      const size_t got = static_cast<size_t>(count);
      if (signatureBytes < signature.size()) {
        const size_t take = std::min(signature.size() - signatureBytes, got);
        std::memcpy(signature.data() + signatureBytes, bytes.data(), take);
        signatureBytes += take;
      }
      crc = crcUpdate(crc, bytes.data(), got);
      total += got;
    }
    const bool closed = verify.close();
    const bool validSignature = signature == std::array<uint8_t, 4>{0, 1, 0, 0} ||
                                signature == std::array<uint8_t, 4>{'t', 'r', 'u', 'e'} ||
                                signature == std::array<uint8_t, 4>{'O', 'T', 'T', 'O'};
    if (!closed || !validSignature || ~crc != self.expectedCrc_) return false;
    if (Storage.exists(self.finalPath_.c_str()) || !Storage.rename(self.tempPath_.c_str(), self.finalPath_.c_str()))
      return false;
    self.committed_ = true;
    return true;
  }

  static void abort(void* context) { static_cast<StageContext*>(context)->abort(); }

  std::unique_ptr<S3NativeFontSource> takeSource() {
    if (!committed_ || finalPath_.empty()) return {};
    auto file = Storage.open(finalPath_.c_str(), O_RDONLY);
    if (!file.isOpen() || file.fileSize64() != expectedSize_) {
      file.close();
      Storage.remove(finalPath_.c_str());
      resetPaths();
      return {};
    }
    const uint32_t identity = makeIdentity(faceId_, generation_, expectedSize_, expectedCrc_);
    auto* source = new (std::nothrow)
        StagedPublisherFontSource(std::move(file), finalPath_, expectedSize_, identity, true);
    if (!source) {
      file.close();
      Storage.remove(finalPath_.c_str());
      resetPaths();
      return {};
    }
    finalPath_.clear();
    tempPath_.clear();
    committed_ = false;
    started_ = false;
    return std::unique_ptr<S3NativeFontSource>(source);
  }

  struct ResourceData {
    std::string path;
    uint64_t size = 0;
    uint32_t identity = 0;
  };

  ResourceData takeResourceData() {
    if (!committed_ || finalPath_.empty()) return {};
    auto verify = Storage.open(finalPath_.c_str(), O_RDONLY);
    if (!verify.isOpen() || verify.fileSize64() != expectedSize_ || !verify.close()) {
      verify.close();
      Storage.remove(finalPath_.c_str());
      resetPaths();
      return {};
    }
    const uint32_t identity = makeIdentity(faceId_, generation_, expectedSize_, expectedCrc_);
    ResourceData data{finalPath_, expectedSize_, identity};
    finalPath_.clear();
    tempPath_.clear();
    committed_ = false;
    started_ = false;
    return data;
  }

 private:
  static uint32_t makeIdentity(const uint64_t face, const uint64_t generation, const uint32_t size,
                               const uint32_t crc) {
    uint32_t hash = 2166136261u;
    const auto add = [&hash](const uint8_t* bytes, const size_t length) {
      for (size_t i = 0; i < length; ++i) {
        hash ^= bytes[i];
        hash *= 16777619u;
      }
    };
    add(reinterpret_cast<const uint8_t*>(&face), sizeof(face));
    add(reinterpret_cast<const uint8_t*>(&generation), sizeof(generation));
    add(reinterpret_cast<const uint8_t*>(&size), sizeof(size));
    add(reinterpret_cast<const uint8_t*>(&crc), sizeof(crc));
    return hash;
  }

  void abort() {
    if (output_.isOpen()) output_.close();
    if (!tempPath_.empty() && Storage.exists(tempPath_.c_str())) Storage.remove(tempPath_.c_str());
    if (committed_ && !finalPath_.empty() && Storage.exists(finalPath_.c_str())) Storage.remove(finalPath_.c_str());
    resetPaths();
    started_ = false;
    committed_ = false;
    written_ = 0;
  }

  void resetPaths() {
    tempPath_.clear();
    finalPath_.clear();
  }

  HalFile output_;
  std::string tempPath_;
  std::string finalPath_;
  uint64_t faceId_ = 0;
  uint64_t generation_ = 0;
  uint32_t expectedSize_ = 0;
  uint32_t expectedCrc_ = 0;
  uint32_t nonce_ = 0;
  size_t written_ = 0;
  bool started_ = false;
  bool committed_ = false;
};
}  // namespace

S3PublisherFontStagedResource::S3PublisherFontStagedResource(std::string path, const uint64_t size,
                                                             const uint32_t identity)
    : path_(std::move(path)), size_(size), identity_(identity) {}

S3PublisherFontStagedResource::~S3PublisherFontStagedResource() {
  if (!path_.empty() && Storage.exists(path_.c_str()) && !Storage.remove(path_.c_str()))
    LOG_ERR("PUBFONT", "Could not remove retained staged publisher face");
}

std::unique_ptr<S3NativeFontSource> S3PublisherFontStagedResource::openSource() const {
  if (path_.empty() || size_ == 0 || identity_ == 0) return {};
  auto file = Storage.open(path_.c_str(), O_RDONLY);
  if (!file.isOpen() || file.fileSize64() != size_) {
    file.close();
    return {};
  }
  auto* source = new (std::nothrow)
      StagedPublisherFontSource(std::move(file), path_, size_, identity_, false);
  return source ? std::unique_ptr<S3NativeFontSource>(source) : nullptr;
}

bool S3PublisherFontStaging::cleanupOrphanedFiles() {
  if (!Storage.ensureDirectoryExists(kStageDirectory)) return false;
  constexpr int kFilesPerPass = 64;
  constexpr int kMaximumPasses = 16;
  for (int pass = 0; pass < kMaximumPasses; ++pass) {
    const auto files = Storage.listFiles(kStageDirectory, kFilesPerPass);
    if (files.empty()) return true;
    for (const auto& name : files) {
      const std::string path = std::string(kStageDirectory) + "/" + name.c_str();
      if (!Storage.remove(path.c_str())) {
        LOG_ERR("PUBFONT", "Could not remove orphaned staged publisher font");
        return false;
      }
    }
    if (files.size() < kFilesPerPass) return true;
  }
  LOG_ERR("PUBFONT", "Too many orphaned staged publisher fonts; refusing unbounded cleanup");
  return false;
}

epub_publisher_font_catalog::ResourceStatus S3PublisherFontStaging::stageResource(
    const epub_publisher_font_catalog::ReadOnlyFontResourceProvider& provider,
    const epub_publisher_font_catalog::FaceId faceId, const uint64_t expectedGeneration,
    std::unique_ptr<S3PublisherFontStagedResource>& resource,
    epub_publisher_font_catalog::ResourceInfo* resultInfo) {
  using namespace epub_publisher_font_catalog;
  resource.reset();
  StageContext context;
  const StagedResourceSink sink{&context, StageContext::begin, StageContext::write, StageContext::commit,
                                StageContext::abort};
  const ResourceStatus status = provider.stream(faceId, expectedGeneration, kMaximumFontBytes, sink, resultInfo);
  if (status != ResourceStatus::Ok) return status;
  const auto data = context.takeResourceData();
  if (!data.path.empty()) {
    auto* staged = new (std::nothrow) S3PublisherFontStagedResource(data.path, data.size, data.identity);
    if (staged) resource.reset(staged);
    else Storage.remove(data.path.c_str());
  }
  return resource ? ResourceStatus::Ok : ResourceStatus::IoError;
}

epub_publisher_font_catalog::ResourceStatus S3PublisherFontStaging::stage(
    const epub_publisher_font_catalog::ReadOnlyFontResourceProvider& provider,
    const epub_publisher_font_catalog::FaceId faceId, const uint64_t expectedGeneration, const uint16_t pointSize,
    std::unique_ptr<S3NativeFontSource>& source,
    epub_publisher_font_catalog::ResourceInfo* resultInfo) {
  using namespace epub_publisher_font_catalog;
  source.reset();
  if (pointSize == 0) return ResourceStatus::Unsupported;
  StageContext context;
  const StagedResourceSink sink{&context, StageContext::begin, StageContext::write, StageContext::commit,
                                StageContext::abort};
  const ResourceStatus status = provider.stream(faceId, expectedGeneration, kMaximumFontBytes, sink, resultInfo);
  if (status != ResourceStatus::Ok) return status;
  source = context.takeSource();
  if (!source) return ResourceStatus::IoError;
  return ResourceStatus::Ok;
}

#endif  // FREEINK_CAP_NATIVE_FONTS
