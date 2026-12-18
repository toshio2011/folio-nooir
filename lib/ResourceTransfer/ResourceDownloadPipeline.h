#pragma once

#include <ResourcePackageBridge.h>

#include <cstddef>
#include <cstdint>

namespace ResourceDownload {

using Kind = ResourcePackageBridge::Kind;
using ProgressCallback = void (*)(void* context, uint32_t receivedBytes, uint32_t totalBytes);

enum class Result : uint8_t {
  Installed,
  Staged,
  Unauthorized,
  InvalidMetadata,
  UnsupportedSize,
  Canceled,
  NetworkError,
  StorageError,
  SizeMismatch,
  DigestMismatch,
  InstallerRejected,
  CleanupError,
};

struct Request {
  Kind kind = Kind::Language;
  const char* id = nullptr;
  const char* version = nullptr;
  const char* url = nullptr;
  const char* sha256 = nullptr;
  uint32_t bytes = 0;
  const char* const* allowedHosts = nullptr;
  size_t allowedHostCount = 0;
  uint8_t pointSize = 0;
};

using ChunkCallback = bool (*)(void* context, const uint8_t* bytes, size_t length);

// The authorizer must be backed by the authenticated catalog. Production
// callers must not implement this with metadata from an untrusted source.
class Authorizer {
 public:
  virtual ~Authorizer() = default;
  virtual bool authorize(const Request& request) = 0;
};

class Transport {
 public:
  virtual ~Transport() = default;
  virtual bool fetch(const Request& request, ChunkCallback onChunk, void* context, bool* cancel) = 0;
};

// A StageStore owns one generated temporary path at a time. begin() must
// refuse an existing path; finish() must sync and close before returning true.
class StageStore {
 public:
  virtual ~StageStore() = default;
  virtual bool begin(const char* id, const char* sha256, char* path, size_t pathCapacity) = 0;
  virtual bool write(const uint8_t* bytes, size_t length) = 0;
  virtual bool finish() = 0;
  virtual bool remove(const char* path) = 0;
  // Removes only generated incomplete .part files in the private staging dir.
  virtual bool recoverIncomplete() = 0;
};

class Digest {
 public:
  virtual ~Digest() = default;
  virtual bool begin() = 0;
  virtual bool update(const uint8_t* bytes, size_t length) = 0;
  virtual bool finish(char outputHex[65]) = 0;
};

class InstallerDispatcher {
 public:
  virtual ~InstallerDispatcher() = default;
  // Must use the existing category validator and atomic installer. It must not
  // retain the staged path after returning.
  virtual bool install(Kind kind, const char* id, const char* version, const char* stagedPath) = 0;
};

// Fixed-size routing table for the existing format-specific installers. Each
// callback is an adapter around an existing validator/transaction, not a new
// package parser. An absent route fails closed.
class InstallerTable final : public InstallerDispatcher {
 public:
  using Callback = bool (*)(void* context, const char* id, const char* version, const char* stagedPath);

  bool set(Kind kind, Callback callback, void* context);
  bool install(Kind kind, const char* id, const char* version, const char* stagedPath) override;

 private:
  struct Route {
    Callback callback = nullptr;
    void* context = nullptr;
  };
  Route routes_[5]{};
};

class Pipeline {
 public:
  Pipeline(Authorizer& authorizer, Transport& transport, StageStore& store, Digest& digest,
           InstallerDispatcher& dispatcher)
      : authorizer_(authorizer), transport_(transport), store_(store), digest_(digest), dispatcher_(dispatcher) {}

  Result install(const Request& request, bool* cancel = nullptr, ProgressCallback progress = nullptr,
                 void* progressContext = nullptr);
  Result installAuthorized(const Request& request, Authorizer& perCallAuthorizer, bool* cancel = nullptr,
                           ProgressCallback progress = nullptr, void* progressContext = nullptr);
  Result stageAuthorized(const Request& request, Authorizer& perCallAuthorizer, char* outputPath,
                         size_t outputPathCapacity, bool* cancel = nullptr, ProgressCallback progress = nullptr,
                         void* progressContext = nullptr);
  bool discardStaged(const char* path) { return path && *path && store_.remove(path); }
  bool usesInstallerDispatcher(const InstallerDispatcher& dispatcher) const { return &dispatcher_ == &dispatcher; }
  bool recoverInterruptedTransfers() { return store_.recoverIncomplete(); }

  static uint32_t maxBytes(Kind kind);
  static bool validRequest(const Request& request);

 private:
  struct TransferState {
    Pipeline* pipeline = nullptr;
    const Request* request = nullptr;
    bool* cancel = nullptr;
    ProgressCallback progress = nullptr;
    void* progressContext = nullptr;
    uint64_t received = 0;
    bool canceled = false;
    bool tooLarge = false;
    bool storageError = false;
    bool digestError = false;
  };

  static bool onChunk(void* context, const uint8_t* bytes, size_t length);
  Result installImpl(const Request& request, Authorizer* perCallAuthorizer, bool* cancel, ProgressCallback progress,
                     void* progressContext);
  Result stageImpl(const Request& request, Authorizer* perCallAuthorizer, char* stagePath, size_t pathCapacity,
                   bool* cancel, ProgressCallback progress, void* progressContext);
  Result removeStage(const char* path, Result result);

  Authorizer& authorizer_;
  Transport& transport_;
  StageStore& store_;
  Digest& digest_;
  InstallerDispatcher& dispatcher_;
};

}  // namespace ResourceDownload
