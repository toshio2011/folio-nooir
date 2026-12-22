#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "NearbyTransferPolicy.h"

namespace SyncV1RemoteContract {
constexpr size_t kMaxPendingFileGrants = 4;
constexpr uint64_t kMaxGrantLifetimeMs = 24ULL * 60ULL * 60ULL * 1000ULL;

enum class FileOperation : uint8_t { DownloadToDevice = 1, UploadFromDevice = 2 };

struct FileGrant {
  char grantId[33]{};
  char deviceId[33]{};
  char fileId[65]{};
  char folder[NearbyTransferPolicy::MAX_PATH_BYTES + 1]{};
  char fileName[NearbyTransferPolicy::MAX_FILE_NAME_BYTES + 1]{};
  char sha256[65]{};
  uint64_t expiresAtMs = 0;
  uint64_t bytes = 0;
  FileOperation operation = FileOperation::DownloadToDevice;
  bool overwrite = false;
  bool hasDigest = false;
};

bool parseFileGrantQueue(std::string_view json, uint64_t nowMs, std::string_view deviceId, bool mayReadFiles,
                         bool mayWriteFiles, std::array<FileGrant, kMaxPendingFileGrants>& grants, size_t& count);
bool validGrantId(std::string_view value);
bool validFileGrantResult(std::string_view value);
bool validGrantAcknowledgement(std::string_view json, std::string_view grantId);
}  // namespace SyncV1RemoteContract
