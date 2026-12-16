#pragma once

#include <HalStorage.h>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <mbedtls/sha256.h>
#else
#include <openssl/evp.h>
#endif

#include "ResourceDownloadPipeline.h"

namespace ResourceDownload {

class HttpDownloaderTransport final : public Transport {
 public:
  bool fetch(const Request& request, ChunkCallback onChunk, void* context, bool* cancel) override;
};

// Uses one private directory and generated <id>-<sha256>.part files. The
// caller must serialize transfers and invoke recovery before offering downloads.
class HalStorageStageStore final : public StageStore {
 public:
  explicit HalStorageStageStore(HalStorage& storage) : storage_(storage) {}

  bool begin(const char* id, const char* sha256, char* path, size_t pathCapacity) override;
  bool write(const uint8_t* bytes, size_t length) override;
  bool finish() override;
  bool remove(const char* path) override;
  bool recoverIncomplete() override;

 private:
  static constexpr const char* kDirectory = "/.crosspoint/resource-staging";
  static bool validGeneratedName(const char* name);

  HalStorage& storage_;
  HalFile file_;
  char activePath_[192]{};
  bool active_ = false;
};

class PlatformSha256 final : public Digest {
 public:
  PlatformSha256();
  ~PlatformSha256() override;
  bool begin() override;
  bool update(const uint8_t* bytes, size_t length) override;
  bool finish(char outputHex[65]) override;

 private:
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  mbedtls_sha256_context context_{};
  bool active_ = false;
#else
  EVP_MD_CTX* context_ = nullptr;
  bool active_ = false;
#endif
};

}  // namespace ResourceDownload
