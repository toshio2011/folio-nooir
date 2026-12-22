#include "NearbyVerifiedReceive.h"

#include <HalStorage.h>

#include <algorithm>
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

bool fileMatches(const char* path, const Artifact& artifact) {
  HalFile file;
  if (!Storage.openFileForRead("NBY", path, file)) return false;
  if (file.fileSize64() != artifact.bytes) {
    file.close();
    return false;
  }
  Digest digest;
  std::unique_ptr<uint8_t[]> buffer(new (std::nothrow) uint8_t[1024]);
  if (!buffer) {
    file.close();
    return false;
  }
  size_t received = 0;
  while (received < artifact.bytes) {
    const size_t requested = static_cast<size_t>(std::min<uint64_t>(1024, artifact.bytes - received));
    const int count = file.read(buffer.get(), requested);
    if (count <= 0 || static_cast<size_t>(count) > requested || !digest.add(buffer.get(), count)) {
      file.close();
      return false;
    }
    received += static_cast<size_t>(count);
  }
  uint8_t actual[32];
  const bool readOk = !file.hasError();
  const bool closed = file.close();
  const bool matched =
      readOk && closed && digest.finish(actual) && std::memcmp(actual, artifact.sha256.data(), sizeof(actual)) == 0;
  return matched;
}

std::string transactionMarker(const Artifact& artifact) {
  constexpr char hex[] = "0123456789abcdef";
  std::string marker = std::to_string(artifact.bytes) + "\n";
  marker.reserve(marker.size() + artifact.sha256.size() * 2);
  for (const uint8_t byte : artifact.sha256) {
    marker.push_back(hex[byte >> 4]);
    marker.push_back(hex[byte & 0x0f]);
  }
  return marker;
}

bool transactionMatches(const char* path, const Artifact& artifact) {
  HalFile file;
  if (!Storage.openFileForRead("NBY", path, file)) return false;
  const auto expected = transactionMarker(artifact);
  if (file.fileSize64() != expected.size()) {
    file.close();
    return false;
  }
  std::string stored(expected.size(), '\0');
  const int count = file.read(stored.data(), stored.size());
  const bool complete = count == static_cast<int>(stored.size()) && !file.hasError();
  const bool closed = file.close();
  return complete && closed && stored == expected;
}

bool writeTransaction(const char* path, const Artifact& artifact) {
  if (Storage.exists(path)) return transactionMatches(path, artifact);
  HalFile file;
  if (!Storage.openFileForWrite("NBY", path, file)) return false;
  const auto marker = transactionMarker(artifact);
  const bool saved = file.write(marker.data(), marker.size()) == marker.size() && file.sync();
  return file.close() && saved;
}
}  // namespace

Result receive(std::string_view folder, const Artifact& artifact, const Fetch& fetch, const bool* cancel,
               const bool overwrite) {
  if (cancel && *cancel) return Result::Canceled;
  std::string destination;
  if (!fetch || !artifact.bytes || artifact.bytes > NearbyTransferPolicy::MAX_TRANSFER_BYTES ||
      !NearbyTransferPolicy::supportedBookName(artifact.fileName) ||
      !NearbyTransferPolicy::buildDestinationPath(folder, artifact.fileName, destination))
    return Result::Invalid;
  // Keep authenticated HTTPS stages separate from resumable ESP-NOW files.
  const std::string temporary = destination + ".https.part";
  const std::string backup = destination + ".https.bak";
  const std::string transaction = destination + ".https.txn";
  if (temporary.size() > NearbyTransferPolicy::MAX_PATH_BYTES || backup.size() > NearbyTransferPolicy::MAX_PATH_BYTES ||
      transaction.size() > NearbyTransferPolicy::MAX_PATH_BYTES)
    return Result::Invalid;

  // Recover a previous interrupted replacement before considering a retry.
  if (Storage.exists(backup.c_str())) {
    if (!transactionMatches(transaction.c_str(), artifact)) return Result::StorageError;
    if (!Storage.exists(destination.c_str())) {
      // During the only window in which the old file is renamed away, the
      // verified staged replacement still exists. Without that marker, a
      // same-named user file is not ours to promote.
      if (!fileMatches(temporary.c_str(), artifact)) return Result::StorageError;
      if (!Storage.rename(backup.c_str(), destination.c_str())) return Result::StorageError;
    } else if (fileMatches(destination.c_str(), artifact)) {
      if (!Storage.remove(backup.c_str())) return Result::StorageError;
      if (Storage.exists(transaction.c_str()) && !Storage.remove(transaction.c_str())) return Result::StorageError;
      return !Storage.exists(temporary.c_str()) || Storage.remove(temporary.c_str()) ? Result::Ok
                                                                                     : Result::StorageError;
    } else {
      return Result::StorageError;
    }
  }
  // With no backup present, a stale marker cannot own a file rename in
  // progress. It can be left after rollback or after a successful install
  // whose marker cleanup was interrupted. Remove it before a different grant
  // starts a new transaction.
  if (!Storage.exists(backup.c_str()) && Storage.exists(destination.c_str()) && Storage.exists(transaction.c_str()) &&
      !transactionMatches(transaction.c_str(), artifact) && !Storage.remove(transaction.c_str()))
    return Result::StorageError;
  if (Storage.exists(destination.c_str())) {
    if (fileMatches(destination.c_str(), artifact)) {
      if (Storage.exists(transaction.c_str()) && !Storage.remove(transaction.c_str())) return Result::StorageError;
      return !Storage.exists(temporary.c_str()) || Storage.remove(temporary.c_str()) ? Result::Ok
                                                                                     : Result::StorageError;
    }
    if (!overwrite) return Result::Exists;
  }
  if (Storage.exists(temporary.c_str()) && !Storage.remove(temporary.c_str())) return Result::StorageError;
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
    const bool hadDestination = Storage.exists(destination.c_str());
    if (hadDestination && !overwrite) {
      error = Result::Exists;
    } else if (hadDestination && !writeTransaction(transaction.c_str(), artifact)) {
      error = Result::StorageError;
    } else if (hadDestination && !Storage.rename(destination.c_str(), backup.c_str())) {
      Storage.remove(transaction.c_str());
      error = Result::StorageError;
    } else if (!Storage.rename(temporary.c_str(), destination.c_str())) {
      if (hadDestination && !Storage.rename(backup.c_str(), destination.c_str())) return Result::StorageError;
      if (hadDestination) Storage.remove(transaction.c_str());
      error = Result::StorageError;
    } else if (hadDestination && !Storage.remove(backup.c_str())) {
      // The new file is verified and published. Leave the old backup intact;
      // the next idempotent retry recognizes the installed digest and cleans it.
      return Result::StorageError;
    } else {
      if (hadDestination && !Storage.remove(transaction.c_str())) return Result::StorageError;
      return Result::Ok;
    }
  }
  return Storage.remove(temporary.c_str()) ? error : Result::StorageError;
}
Result receiveFromRelay(const SyncV1Https::Session& session, std::string_view fileId, std::string_view folder,
                        const Artifact& artifact, const bool* cancel, const bool overwrite) {
  if (!session.mayReadFiles) return Result::Invalid;
  return receive(
      folder, artifact,
      [&](const SyncV1Outbox::WriteResponse& onData) {
        return SyncV1Https::fetchFile(session, fileId, onData, cancel);
      },
      cancel, overwrite);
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
