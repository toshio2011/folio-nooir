#include "NearbyVerifiedReceive.h"

#include <HalStorage.h>

#include <cstring>
#include <limits>
#include <memory>
#include <new>

#include "NearbyTransferPolicy.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <mbedtls/sha256.h>
#else
#include <openssl/evp.h>
#endif

namespace NearbyVerifiedReceive {
namespace {
class Digest {
 public:
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  Digest() {
    mbedtls_sha256_init(&state_);
    initialized_ = mbedtls_sha256_starts(&state_, 0) == 0;
  }
  ~Digest() { mbedtls_sha256_free(&state_); }
  bool add(const uint8_t* bytes, size_t size) {
    return initialized_ && mbedtls_sha256_update(&state_, bytes, size) == 0;
  }
  bool finish(uint8_t* output) { return initialized_ && mbedtls_sha256_finish(&state_, output) == 0; }

 private:
  mbedtls_sha256_context state_{};
  bool initialized_ = false;
#else
  Digest() : initialized_(state_ && EVP_DigestInit_ex(state_, EVP_sha256(), nullptr) == 1) {}
  ~Digest() { EVP_MD_CTX_free(state_); }
  bool add(const uint8_t* bytes, size_t size) { return initialized_ && EVP_DigestUpdate(state_, bytes, size) == 1; }
  bool finish(uint8_t* output) { return initialized_ && EVP_DigestFinal_ex(state_, output, nullptr) == 1; }

 private:
  EVP_MD_CTX* state_ = EVP_MD_CTX_new();
  bool initialized_;
#endif
};
}  // namespace

Result receive(std::string_view folder, const Artifact& artifact, const Fetch& fetch, const bool* cancel) {
  if (cancel && *cancel) return Result::Canceled;
  std::string destination;
  if (!fetch || !artifact.bytes || artifact.bytes > NearbyTransferPolicy::MAX_TRANSFER_BYTES ||
      !NearbyTransferPolicy::supportedBookName(artifact.fileName) ||
      !NearbyTransferPolicy::buildDestinationPath(folder, artifact.fileName, destination))
    return Result::Invalid;
  // Keep authenticated HTTPS stages separate from resumable ESP-NOW files.
  const std::string temporary = destination + ".https.part";
  if (temporary.size() > NearbyTransferPolicy::MAX_PATH_BYTES) return Result::Invalid;
  if (Storage.exists(destination.c_str()) || Storage.exists(temporary.c_str())) return Result::Exists;
  HalFile output;
  if (!Storage.openFileForWrite("NBY", temporary, output)) return Result::StorageError;
  uint64_t remaining = artifact.bytes;
  Digest digest;
  Result error = Result::Ok;
  const bool fetched = fetch([&](const uint8_t* data, size_t count) {
    if (error != Result::Ok) return false;
    if (cancel && *cancel)
      error = Result::Canceled;
    else if (count > remaining || !digest.add(data, count))
      error = Result::TransferFailed;
    else if (output.write(data, count) != count)
      error = Result::StorageError;
    else
      remaining -= count;
    return error == Result::Ok;
  });
  if (cancel && *cancel) error = Result::Canceled;
  if (error == Result::Ok && (!fetched || remaining)) error = Result::TransferFailed;
  uint8_t actual[32];
  if (error == Result::Ok &&
      (!digest.finish(actual) || std::memcmp(actual, artifact.sha256.data(), sizeof(actual)) != 0))
    error = Result::DigestMismatch;
  if (error == Result::Ok && !output.sync()) error = Result::StorageError;
  if (!output.close()) error = Result::StorageError;
  if (error == Result::Ok) {
    if (Storage.exists(destination.c_str()))
      error = Result::Exists;
    else if (Storage.rename(temporary.c_str(), destination.c_str()))
      return Result::Ok;
    else
      error = Result::StorageError;
  }
  return Storage.remove(temporary.c_str()) ? error : Result::StorageError;
}
Result receiveFromRelay(const SyncV1Https::Session& session, std::string_view fileId, std::string_view folder,
                        const Artifact& artifact, const bool* cancel) {
  if (!session.mayReadFiles) return Result::Invalid;
  return receive(
      folder, artifact,
      [&](const SyncV1Outbox::WriteResponse& onData) {
        return SyncV1Https::fetchFile(session, fileId, onData, cancel);
      },
      cancel);
}
Result send(std::string_view folder, std::string_view name, const Upload& upload, const bool* cancel) {
  if (cancel && *cancel) return Result::Canceled;
  std::string path;
  if (!upload || !NearbyTransferPolicy::buildDestinationPath(folder, name, path)) return Result::Invalid;
  auto buffer = std::unique_ptr<uint8_t[]>(new (std::nothrow) uint8_t[1024]);
  if (!buffer) return Result::StorageError;
  size_t size = 0;
  Digest digest;
  {
    HalFile file;
    if (!Storage.openFileForRead("NBY", path, file)) return Result::StorageError;
    while (!(cancel && *cancel)) {
      const int read = file.read(buffer.get(), 1024);
      if (read < 0 || read > 1024 || static_cast<size_t>(read) > std::numeric_limits<int>::max() - size)
        return Result::StorageError;
      if (!read) break;
      if (!digest.add(buffer.get(), read)) return Result::StorageError;
      size += read;
    }
    if (!file.close()) return Result::StorageError;
  }
  if (cancel && *cancel) return Result::Canceled;
  if (!size) return Result::Invalid;
  uint8_t raw[32];
  if (!digest.finish(raw)) return Result::StorageError;
  constexpr char alphabet[] = "0123456789abcdef";
  char hex[64];
  for (size_t i = 0; i < sizeof(raw); ++i) {
    hex[i * 2] = alphabet[raw[i] >> 4];
    hex[i * 2 + 1] = alphabet[raw[i] & 15];
  }
  HalFile source;
  if (!Storage.openFileForRead("NBY", path, source)) return Result::StorageError;
  size_t remaining = size;
  const bool sent = upload(size, {hex, sizeof(hex)}, [&](uint8_t* dst, size_t requested) {
    if ((cancel && *cancel) || requested > remaining ||
        requested > static_cast<size_t>(std::numeric_limits<int>::max()) ||
        source.read(dst, requested) != static_cast<int>(requested))
      return false;
    remaining -= requested;
    return true;
  });
  uint8_t extra;
  const bool exact = !remaining && source.read(&extra, 1) == 0;
  if (!source.close()) return Result::StorageError;
  if (cancel && *cancel) return Result::Canceled;
  return sent && exact ? Result::Ok : Result::TransferFailed;
}

Result sendToRelay(const SyncV1Https::Session& session, std::string_view fileId, std::string_view folder,
                   std::string_view name, const bool* cancel) {
  if (!session.mayWriteFiles) return Result::Invalid;
  return send(
      folder, name,
      [&](size_t bytes, std::string_view sha256, const SyncV1Outbox::ReadBody& read) {
        return SyncV1Https::putFile(session, fileId, bytes, sha256, read, cancel);
      },
      cancel);
}
}  // namespace NearbyVerifiedReceive
