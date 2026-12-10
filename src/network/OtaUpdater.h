#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "ReleaseAssetPolicy.h"

class OtaUpdater {
  bool updateAvailable = false;
  std::string latestVersion;
  std::string otaUrl;
  size_t otaSize = 0;
  size_t processedSize = 0;
  size_t totalSize = 0;
  char expectedFirmwareSha256[65] = {};
  bool verifyFirmwareSha256 = false;
  release_asset_policy::Target checkedTarget = release_asset_policy::Target::Unknown;

 public:
  using ProgressCallback = void (*)(void* ctx);
  enum class InstallPhase : uint8_t { DOWNLOADING, VERIFYING, INSTALLING };
  using PhaseCallback = void (*)(void* ctx, InstallPhase phase);

  enum OtaUpdaterError {
    OK = 0,
    NO_UPDATE,
    HTTP_ERROR,
    JSON_PARSE_ERROR,
    UPDATE_OLDER_ERROR,
    INTERNAL_UPDATE_ERROR,
    INTEGRITY_ERROR,
    OOM_ERROR,
    UNSUPPORTED_DEVICE,
  };

  size_t getOtaSize() const { return otaSize; }

  size_t getProcessedSize() const { return processedSize; }

  size_t getTotalSize() const { return totalSize; }
  const char* getDeviceModelName() const;

  OtaUpdater() = default;
  bool isUpdateNewer() const;
  const std::string& getLatestVersion() const;
  OtaUpdaterError checkForUpdate();
  OtaUpdaterError installUpdate(ProgressCallback onProgress = nullptr, void* ctx = nullptr,
                                PhaseCallback onPhase = nullptr);
};

