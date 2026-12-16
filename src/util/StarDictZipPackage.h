#pragma once

#include <cstddef>
#include <cstdint>

// Bounded local importer for the signed-catalog format "stardict-zip-v1".
// V1 is a flat, ZIP32, stored (method 0) archive containing one StarDict
// <stem>.ifo, <stem>.idx, <stem>.dict or <stem>.dict.dz, and optional
// <stem>.syn. Compression is deliberately forbidden so import does not add a
// second inflater or a decompression-bomb surface to the C3 firmware.
namespace StarDictZipPackage {

constexpr size_t kMaxFiles = 4;
constexpr size_t kMaxNameBytes = 96;
constexpr uint64_t kMaxArchiveBytes = 128u * 1024u * 1024u;
constexpr uint32_t kMaxIndexBytes = 32u * 1024u * 1024u;
constexpr uint32_t kMaxInfoBytes = 4096;
constexpr uint32_t kMaxSynonymBytes = 32u * 1024u * 1024u;
constexpr size_t kIoChunkBytes = 512;

enum class Result : uint8_t {
  Installed,
  TargetExists,
  InvalidId,
  InvalidArchive,
  InvalidDictionary,
  Canceled,
  StorageError,
};

struct Member {
  char name[kMaxNameBytes + 1]{};
  uint32_t size = 0;
  uint32_t crc32 = 0;
  uint32_t localOffset = 0;
  uint32_t dataOffset = 0;
};

struct Plan {
  char id[49]{};
  char stem[kMaxNameBytes + 1]{};
  Member members[kMaxFiles]{};
  uint8_t memberCount = 0;
  uint8_t indexMember = 0xff;
  uint8_t dataMember = 0xff;
  uint8_t infoMember = 0xff;
  uint8_t synonymMember = 0xff;
};

class ArchiveReader {
 public:
  virtual ~ArchiveReader() = default;
  virtual uint64_t size() const = 0;
  virtual bool readAt(uint64_t offset, void* output, size_t bytes) = 0;
  virtual bool finish() { return true; }
};

// A Store must keep the existing dictionary untouched until publish().
// begin() refuses an existing target and creates a private, hidden stage.
// rollback() removes only that stage; publish() must atomically rename the
// complete validated stage into the ordinary dictionary root.
class InstallStore {
 public:
  virtual ~InstallStore() = default;
  virtual bool targetExists(const char* id) = 0;
  virtual bool begin(const Plan& plan) = 0;
  virtual bool openMember(const Member& member) = 0;
  virtual bool write(const uint8_t* bytes, size_t length) = 0;
  virtual bool finishMember(const Member& member) = 0;
  virtual bool validate(const Plan& plan) = 0;
  virtual bool publish(const Plan& plan) = 0;
  // Returns false when the private stage could not be removed completely.
  // A cleanup failure is reported as StorageError and can be retried safely
  // by the next install attempt; it must never be reported as a cancellation
  // or validation failure that implies cleanup completed.
  virtual bool rollback(const Plan& plan) = 0;
};

using ProgressFn = bool (*)(void* context, uint64_t completedBytes, uint64_t totalBytes);

// Parses all ZIP metadata before touching storage, streams each stored member
// through CRC validation, validates the staged StarDict files, then publishes
// atomically. An existing dictionary is never replaced by this local importer.
Result install(ArchiveReader& archive, InstallStore& store, const char* id, ProgressFn progress = nullptr,
               void* progressContext = nullptr);

}  // namespace StarDictZipPackage
