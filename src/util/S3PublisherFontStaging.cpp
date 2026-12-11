#include "S3PublisherFontStaging.h"

#if defined(FREEINK_CAP_NATIVE_FONTS) && FREEINK_CAP_NATIVE_FONTS

#include <HalStorage.h>
#include <Logging.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <new>
#include <string>
#include <utility>

#include "S3PublisherFontHalStage.h"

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

uint32_t makeIdentity(const uint64_t face, const uint64_t generation, const uint32_t size, const uint32_t crc) {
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
  return hash == 0 ? 1 : hash;
}

bool validSignature(const FontFormat format, const std::array<uint8_t, 4>& signature) {
  constexpr std::array<uint8_t, 4> kSfnt{0, 1, 0, 0};
  constexpr std::array<uint8_t, 4> kTrue{'t', 'r', 'u', 'e'};
  constexpr std::array<uint8_t, 4> kOtto{'O', 'T', 'T', 'O'};
  return signature == kSfnt || (format == FontFormat::TrueType ? signature == kTrue : signature == kOtto);
}

class StagedPublisherFontSource final : public S3NativeFontSource {
 public:
  StagedPublisherFontSource(HalFile file, std::string path, const uint64_t size, const uint32_t identity,
                            const bool removeOnDestroy)
      : file_(std::move(file)),
        path_(std::move(path)),
        size_(size),
        identity_(identity),
        removeOnDestroy_(removeOnDestroy) {}
  ~StagedPublisherFontSource() override {
    if (file_.isOpen()) file_.close();
    if (removeOnDestroy_ && !path_.empty() && Storage.exists(path_.c_str()) && !Storage.remove(path_.c_str())) {
      LOG_ERR("PUBFONT", "Could not remove staged face after native font release");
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
  struct ResourceData {
    std::string path;
    uint64_t size = 0;
    uint32_t identity = 0;
  };

  ~StageContext() { abort(); }

  static bool begin(void* context, const Face& face, const ResourceInfo& info) {
    auto& self = *static_cast<StageContext*>(context);
    if (self.started_ || face.id == 0 || info.size < 12 || info.size > S3PublisherFontStaging::kMaximumFontBytes ||
        !Storage.ensureDirectoryExists(kStageDirectory))
      return false;

    self.faceId_ = face.id;
    self.generation_ = info.generation;
    self.expected_ = info;
    self.format_ = face.format;
    uint32_t nonce = gStageNonce.fetch_add(1, std::memory_order_relaxed);
    if (nonce == 0) nonce = gStageNonce.fetch_add(1, std::memory_order_relaxed);

    char stem[96];
    const int count =
        std::snprintf(stem, sizeof(stem), "%016llx_%016llx_%08lx", static_cast<unsigned long long>(self.generation_),
                      static_cast<unsigned long long>(self.faceId_), static_cast<unsigned long>(nonce));
    if (count <= 0 || static_cast<size_t>(count) >= sizeof(stem)) return false;
    const char* extension = face.format == FontFormat::TrueType ? ".ttf" : ".otf";
    self.finalPath_ = std::string(kStageDirectory) + "/" + stem + extension;
    self.temporaryPath_ = self.finalPath_ + ".tmp";
    self.halStage_.reset(new (std::nothrow)
                             S3PublisherFontHalStage(self.temporaryPath_.c_str(), self.finalPath_.c_str()));
    if (!self.halStage_) return false;
    self.halSink_ = self.halStage_->sink();
    if (!self.halSink_.begin(self.halSink_.context, face, info)) {
      self.halStage_.reset();
      self.finalPath_.clear();
      self.temporaryPath_.clear();
      return false;
    }
    self.started_ = true;
    return true;
  }

  static bool write(void* context, const uint8_t* bytes, const size_t size) {
    auto& self = *static_cast<StageContext*>(context);
    return self.started_ && self.halSink_.write && self.halSink_.write(self.halSink_.context, bytes, size);
  }

  static bool commit(void* context) {
    auto& self = *static_cast<StageContext*>(context);
    if (!self.started_ || !self.halSink_.commit || !self.halSink_.commit(self.halSink_.context)) return false;
    self.started_ = false;
    self.committed_ = true;
    return true;
  }

  static void abortThunk(void* context) {
    if (context) static_cast<StageContext*>(context)->abort();
  }

  bool verifyCommitted() const {
    if (!committed_ || finalPath_.empty()) return false;
    auto verify = Storage.open(finalPath_.c_str(), O_RDONLY);
    if (!verify.isOpen() || verify.fileSize64() != expected_.size) {
      verify.close();
      return false;
    }

    std::array<uint8_t, 1024> bytes{};
    std::array<uint8_t, 4> signature{};
    size_t signatureBytes = 0;
    uint64_t total = 0;
    uint32_t crc = kCrcInitial;
    while (total < expected_.size) {
      const size_t want = std::min(bytes.size(), static_cast<size_t>(expected_.size - total));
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
    return verify.close() && total == expected_.size && validSignature(format_, signature) && ~crc == expected_.crc32;
  }

  ResourceData takeResourceData() {
    if (!verifyCommitted()) {
      discard();
      return {};
    }
    ResourceData data{finalPath_, expected_.size, makeIdentity(faceId_, generation_, expected_.size, expected_.crc32)};
    finalPath_.clear();
    temporaryPath_.clear();
    committed_ = false;
    return data;
  }

  std::unique_ptr<S3NativeFontSource> takeSource() {
    if (!verifyCommitted()) {
      discard();
      return {};
    }
    auto file = Storage.open(finalPath_.c_str(), O_RDONLY);
    if (!file.isOpen() || file.fileSize64() != expected_.size) {
      file.close();
      discard();
      return {};
    }
    const uint32_t identity = makeIdentity(faceId_, generation_, expected_.size, expected_.crc32);
    auto* source =
        new (std::nothrow) StagedPublisherFontSource(std::move(file), finalPath_, expected_.size, identity, true);
    if (!source) {
      file.close();
      discard();
      return {};
    }
    finalPath_.clear();
    temporaryPath_.clear();
    committed_ = false;
    return std::unique_ptr<S3NativeFontSource>(source);
  }

 private:
  void abort() {
    if (started_ && halSink_.abort) halSink_.abort(halSink_.context);
    started_ = false;
    if (committed_) discard();
    halStage_.reset();
  }

  void discard() {
    if (!finalPath_.empty() && Storage.exists(finalPath_.c_str())) Storage.remove(finalPath_.c_str());
    if (!temporaryPath_.empty() && Storage.exists(temporaryPath_.c_str())) Storage.remove(temporaryPath_.c_str());
    committed_ = false;
    started_ = false;
    finalPath_.clear();
    temporaryPath_.clear();
  }

  std::unique_ptr<S3PublisherFontHalStage> halStage_;
  StagedResourceSink halSink_{};
  std::string temporaryPath_;
  std::string finalPath_;
  ResourceInfo expected_{};
  FaceId faceId_ = 0;
  uint64_t generation_ = 0;
  FontFormat format_ = FontFormat::TrueType;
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
  auto* source = new (std::nothrow) StagedPublisherFontSource(std::move(file), path_, size_, identity_, false);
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
    std::unique_ptr<S3PublisherFontStagedResource>& resource, epub_publisher_font_catalog::ResourceInfo* resultInfo) {
  using namespace epub_publisher_font_catalog;
  resource.reset();
  StageContext context;
  const StagedResourceSink sink{&context, StageContext::begin, StageContext::write, StageContext::commit,
                                StageContext::abortThunk};
  const ResourceStatus status = provider.stream(faceId, expectedGeneration, kMaximumFontBytes, sink, resultInfo);
  if (status != ResourceStatus::Ok) return status;
  const auto data = context.takeResourceData();
  if (!data.path.empty()) {
    auto* staged = new (std::nothrow) S3PublisherFontStagedResource(data.path, data.size, data.identity);
    if (staged)
      resource.reset(staged);
    else
      Storage.remove(data.path.c_str());
  }
  return resource ? ResourceStatus::Ok : ResourceStatus::IoError;
}

epub_publisher_font_catalog::ResourceStatus S3PublisherFontStaging::stage(
    const epub_publisher_font_catalog::ReadOnlyFontResourceProvider& provider,
    const epub_publisher_font_catalog::FaceId faceId, const uint64_t expectedGeneration, const uint16_t pointSize,
    std::unique_ptr<S3NativeFontSource>& source, epub_publisher_font_catalog::ResourceInfo* resultInfo) {
  using namespace epub_publisher_font_catalog;
  source.reset();
  if (pointSize == 0) return ResourceStatus::Unsupported;
  StageContext context;
  const StagedResourceSink sink{&context, StageContext::begin, StageContext::write, StageContext::commit,
                                StageContext::abortThunk};
  const ResourceStatus status = provider.stream(faceId, expectedGeneration, kMaximumFontBytes, sink, resultInfo);
  if (status != ResourceStatus::Ok) return status;
  source = context.takeSource();
  return source ? ResourceStatus::Ok : ResourceStatus::IoError;
}

#endif  // FREEINK_CAP_NATIVE_FONTS
