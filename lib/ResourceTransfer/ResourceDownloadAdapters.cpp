#include "ResourceDownloadAdapters.h"

#if defined(ARDUINO_ARCH_ESP32) || defined(SIMULATOR)
#include "../../src/network/HttpDownloader.h"
#else
#include <HttpDownloader.h>
#endif

#include <cstdio>
#include <cstring>

namespace ResourceDownload {
namespace {
bool isLowerHex(const char* text, size_t length) {
  for (size_t i = 0; i < length; ++i) {
    const char c = text[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return true;
}

bool isSafeId(const char* id) {
  if (!id || !*id) return false;
  for (size_t i = 0; id[i]; ++i) {
    const char c = id[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_'))
      return false;
    if (i >= 79) return false;
  }
  return true;
}

char hexDigit(const uint8_t value) { return "0123456789abcdef"[value & 0x0f]; }

struct ChunkBridge {
  ChunkCallback callback = nullptr;
  void* context = nullptr;
};

bool forwardChunk(const uint8_t* bytes, size_t length, void* context) {
  auto* bridge = static_cast<ChunkBridge*>(context);
  return bridge && bridge->callback && bridge->callback(bridge->context, bytes, length);
}
}  // namespace

bool HttpDownloaderTransport::fetch(const Request& request, const ChunkCallback onChunk, void* context, bool* cancel) {
  if (!onChunk) return false;
  ChunkBridge bridge{onChunk, context};
  const HttpDownloader::DataCallback callback = [&bridge](const uint8_t* bytes, const size_t length) {
    return forwardChunk(bytes, length, &bridge);
  };
  return HttpDownloader::fetchVerifiedHttps(request.url, callback, request.allowedHosts, request.allowedHostCount,
                                            cancel);
}

bool HalStorageStageStore::begin(const char* id, const char* sha256, char* path, const size_t pathCapacity) {
  if (active_ || !path || pathCapacity == 0 || !isSafeId(id) || !sha256 || std::strlen(sha256) != 64 ||
      !isLowerHex(sha256, 64))
    return false;
  path[0] = '\0';
  if (!storage_.ready() || !storage_.ensureDirectoryExists(kDirectory)) return false;
  const int length = std::snprintf(path, pathCapacity, "%s/%s-%s.part", kDirectory, id, sha256);
  if (length <= 0 || static_cast<size_t>(length) >= pathCapacity || storage_.exists(path)) return false;
  if (!storage_.openFileForWrite("RSC", path, file_)) {
    if (storage_.exists(path)) storage_.remove(path);
    path[0] = '\0';
    return false;
  }
  const size_t pathLength = static_cast<size_t>(length);
  if (pathLength >= sizeof(activePath_)) {
    file_.close();
    storage_.remove(path);
    path[0] = '\0';
    return false;
  }
  std::memcpy(activePath_, path, pathLength + 1);
  active_ = true;
  return true;
}

bool HalStorageStageStore::write(const uint8_t* bytes, const size_t length) {
  return active_ && (length == 0 || (bytes && file_.write(bytes, length) == length));
}

bool HalStorageStageStore::finish() {
  if (!active_) return false;
  const bool synced = file_.sync();
  const bool closed = file_.close();
  active_ = false;
  return synced && closed;
}

bool HalStorageStageStore::remove(const char* path) {
  if (!path || std::strcmp(path, activePath_) != 0 || !validGeneratedName(path + std::strlen(kDirectory) + 1))
    return false;
  if (active_) {
    const bool closed = file_.close();
    active_ = false;
    if (!closed) return false;
  }
  const bool removed = !storage_.exists(path) || storage_.remove(path);
  if (removed) activePath_[0] = '\0';
  return removed;
}

bool HalStorageStageStore::validGeneratedName(const char* name) {
  if (!name || !*name) return false;
  const char* dash = std::strrchr(name, '-');
  const char* suffix = std::strstr(name, ".part");
  if (!dash || dash == name || !suffix || std::strcmp(suffix, ".part") != 0 || suffix - dash != 65) return false;
  for (const char* p = name; p < dash; ++p)
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '-' || *p == '_'))
      return false;
  return isLowerHex(dash + 1, 64);
}

bool HalStorageStageStore::recoverIncomplete() {
  if (active_) return false;
  if (!storage_.ready()) return false;
  if (!storage_.exists(kDirectory)) return true;
  auto directory = storage_.open(kDirectory);
  if (!directory || !directory.isDirectory()) return false;
  bool ok = true;
  char name[180];
  while (true) {
    auto entry = directory.openNextFile();
    if (!entry) break;
    const size_t nameLength = entry.getName(name, sizeof(name));
    const bool isDirectory = entry.isDirectory();
    const bool closed = entry.close();
    if (!closed || nameLength == 0 || nameLength >= sizeof(name)) {
      ok = false;
      break;
    }
    if (isDirectory || !validGeneratedName(name)) continue;
    char path[192];
    const int pathLength = std::snprintf(path, sizeof(path), "%s/%s", kDirectory, name);
    if (pathLength <= 0 || static_cast<size_t>(pathLength) >= sizeof(path) || !storage_.remove(path)) {
      ok = false;
      break;
    }
  }
  if (!directory.close()) ok = false;
  return ok;
}

PlatformSha256::PlatformSha256() {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  mbedtls_sha256_init(&context_);
#else
  context_ = EVP_MD_CTX_new();
#endif
}

PlatformSha256::~PlatformSha256() {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  mbedtls_sha256_free(&context_);
#else
  EVP_MD_CTX_free(context_);
#endif
}

bool PlatformSha256::begin() {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  active_ = mbedtls_sha256_starts(&context_, 0) == 0;
#else
  active_ = context_ && EVP_DigestInit_ex(context_, EVP_sha256(), nullptr) == 1;
#endif
  return active_;
}

bool PlatformSha256::update(const uint8_t* bytes, const size_t length) {
  if (!active_ || (!bytes && length)) return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  return mbedtls_sha256_update(&context_, bytes, length) == 0;
#else
  return EVP_DigestUpdate(context_, bytes, length) == 1;
#endif
}

bool PlatformSha256::finish(char outputHex[65]) {
  if (!active_ || !outputHex) return false;
  uint8_t digest[32];
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  const bool ok = mbedtls_sha256_finish(&context_, digest) == 0;
#else
  unsigned int digestBytes = 0;
  const bool ok = EVP_DigestFinal_ex(context_, digest, &digestBytes) == 1 && digestBytes == sizeof(digest);
#endif
  active_ = false;
  if (!ok) return false;
  for (size_t i = 0; i < sizeof(digest); ++i) {
    outputHex[i * 2] = "0123456789abcdef"[digest[i] >> 4];
    outputHex[i * 2 + 1] = hexDigit(digest[i]);
  }
  outputHex[64] = '\0';
  return true;
}

}  // namespace ResourceDownload
