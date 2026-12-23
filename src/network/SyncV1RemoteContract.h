#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "NearbyTransferPolicy.h"

namespace SyncV1RemoteContract {
constexpr size_t kMaxPendingFileGrants = 4;
constexpr uint64_t kMaxGrantLifetimeMs = 24ULL * 60ULL * 60ULL * 1000ULL;
constexpr size_t kMaxPendingPluginActions = 4;
constexpr uint64_t kMaxPluginActionLifetimeMs = 24ULL * 60ULL * 60ULL * 1000ULL;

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

enum class PluginActionKind : uint8_t { Install = 1, Update = 2, Remove = 3, Enable = 4, Disable = 5 };
struct PluginAction {
  char actionId[33]{};
  char requestId[33]{};
  char deviceId[33]{};
  char pluginId[25]{};
  char version[21]{};
  char catalogSha256[65]{};
  uint64_t expiresAtMs = 0;
  PluginActionKind action = PluginActionKind::Install;
};

struct PluginPermission {
  char deviceId[33]{};
  char pluginId[25]{};
  char version[21]{};
  char catalogSha256[65]{};
  uint32_t grantedCapabilities = 0;
};

bool parseFileGrantQueue(std::string_view json, uint64_t nowMs, std::string_view deviceId, bool mayReadFiles,
                         bool mayWriteFiles, std::array<FileGrant, kMaxPendingFileGrants>& grants, size_t& count);
bool validGrantId(std::string_view value);
bool validFileGrantResult(std::string_view value);
bool validGrantAcknowledgement(std::string_view json, std::string_view grantId);
bool parsePluginActionQueue(std::string_view json, uint64_t nowMs, std::string_view deviceId, bool mayManagePlugins,
                            std::array<PluginAction, kMaxPendingPluginActions>& actions, size_t& count);
bool parsePluginPermission(std::string_view json, std::string_view deviceId, std::string_view pluginId,
                           std::string_view version, std::string_view catalogSha256, uint32_t declaredCapabilities,
                           PluginPermission& permission);
bool validPluginActionAcknowledgement(std::string_view json, std::string_view actionId);
}  // namespace SyncV1RemoteContract
