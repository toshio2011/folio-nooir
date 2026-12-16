#include "OtaUpdater.h"

#include "FirmwareWritePolicy.h"

// clang-format off
// HttpDownloader.h pulls Arduino/SdFat, whose macros collide with lwip's
// ip4_addr.h unless seen first. Pin this order; clang-format would otherwise sort
// the local header last and break the build.
#include "HttpDownloader.h"
#include <BoardConfig.h>
#include <HalGPIO.h>
#include <Logging.h>
#include <ReleaseJsonParser.h>
#include <esp_ota_ops.h>
#include <esp_wifi.h>
#include <mbedtls/sha256.h>
// clang-format on

#include <string>

namespace {
// Folio Nooir publishes its own compatible releases. Keep this separate from
// upstream CrossPoint so users never get offered an unrelated upstream image.
constexpr char latestReleaseUrl[] = "https://api.github.com/repos/toshio2011/folio-nooir/releases/latest";
constexpr const char* kOtaHttpsHosts[] = {"api.github.com", "github.com", "release-assets.githubusercontent.com",
                                          "objects.githubusercontent.com"};

release_asset_policy::Target currentOtaTarget() {
#if defined(FREEINK_MCU_C3) && FREEINK_MCU_C3
  // X3 and Original X4 share the C3 image and are detected at runtime.
  return release_asset_policy::targetForRuntimeProfile(true, gpio.deviceIsX3(), nullptr);
#else
  // S3/other profiles use their compile-selected BoardProfile. Unknown profile
  // names deliberately do not inherit the Original X4 fallback.
  return release_asset_policy::targetForRuntimeProfile(false, false, BoardConfig::ACTIVE.name);
#endif
}

const char* targetDisplayName(const release_asset_policy::Target target) {
  switch (target) {
    case release_asset_policy::Target::X3:
      return "X3";
    case release_asset_policy::Target::OriginalX4:
      return "Original X4";
    case release_asset_policy::Target::X4Pro:
      return "X4 Pro";
    case release_asset_policy::Target::X4Classic:
      return "X4 Classic";
    case release_asset_policy::Target::Picco:
      return "BOOX Picco";
    case release_asset_policy::Target::Unknown:
      return "Unsupported device";
  }
  return "Unsupported device";
}
}  // namespace

OtaUpdater::OtaUpdaterError OtaUpdater::checkForUpdate() {
  updateAvailable = false;
  checkedTarget = release_asset_policy::Target::Unknown;
  latestVersion.clear();
  otaUrl.clear();
  otaSize = 0;
  processedSize = 0;
  totalSize = 0;
  verifyFirmwareSha256 = false;
  expectedFirmwareSha256[0] = '\0';
  LOG_DBG("OTA", "Checking for update (current: %s)", CROSSPOINT_VERSION);

  checkedTarget = currentOtaTarget();
  // Stream the ~32KB release JSON straight into the parser as it arrives.
  // Buffering the whole body in a std::string would add a growing allocation
  // on top of the TLS session's heap during the fetch; with -fno-exceptions an
  // OOM there aborts. OTA uses the CA-bundle-verified path and exact GitHub
  // host allowlist even when legacy TLS 1.3 support is enabled elsewhere.
  ReleaseJsonParser releaseParser(checkedTarget);
  const auto fetchResult = release_asset_policy::fetchReleaseIfSupported(checkedTarget, [&releaseParser]() {
    return HttpDownloader::fetchVerifiedHttps(
        latestReleaseUrl,
        [&releaseParser](const uint8_t* data, size_t len) {
          releaseParser.feed(reinterpret_cast<const char*>(data), len);
          return true;
        },
        kOtaHttpsHosts, sizeof(kOtaHttpsHosts) / sizeof(kOtaHttpsHosts[0]));
  });
  if (fetchResult == release_asset_policy::NetworkCheckResult::UnsupportedTarget) {
    LOG_ERR("OTA", "Refusing OTA until this target's signed-manifest and partition contract is accepted");
    return UNSUPPORTED_DEVICE;
  }
  if (fetchResult == release_asset_policy::NetworkCheckResult::NetworkFailed) {
    LOG_ERR("OTA", "Release check fetch failed");
    return HTTP_ERROR;
  }

  LOG_DBG("OTA", "Parser results: tag=%s firmware=%s", releaseParser.foundTag() ? "yes" : "no",
          releaseParser.foundFirmware() ? "yes" : "no");

  if (!releaseParser.foundTag()) {
    LOG_ERR("OTA", "No tag_name in release JSON");
    return JSON_PARSE_ERROR;
  }

  if (!releaseParser.foundFirmware()) {
    LOG_ERR("OTA", "No compatible firmware asset found for this device");
    return NO_UPDATE;
  }

  if (!release_asset_policy::isTrustedAssetUrl(releaseParser.getTagName(), releaseParser.getFirmwareAssetName(),
                                               releaseParser.getFirmwareUrl())) {
    LOG_ERR("OTA", "Firmware asset is not from the trusted Folio Nooir release path");
    return JSON_PARSE_ERROR;
  }

  const char* assetDigest = releaseParser.getFirmwareDigest();
  if (assetDigest[0] != '\0') {
    if (!release_asset_policy::parseSha256Digest(assetDigest, expectedFirmwareSha256)) {
      LOG_ERR("OTA", "Firmware release has an invalid SHA-256 digest");
      return JSON_PARSE_ERROR;
    }
    verifyFirmwareSha256 = true;
  } else if (!releaseParser.isLegacyC3Asset()) {
    LOG_ERR("OTA", "Versioned firmware release is missing its SHA-256 digest");
    return JSON_PARSE_ERROR;
  }

  latestVersion = releaseParser.getTagName();
  otaUrl = releaseParser.getFirmwareUrl();
  otaSize = releaseParser.getFirmwareSize();
  totalSize = otaSize;
  updateAvailable = true;

  LOG_DBG("OTA", "Found update: tag=%s size=%zu", latestVersion.c_str(), otaSize);
  LOG_DBG("OTA", "Firmware URL: %s", otaUrl.c_str());
  return OK;
}

bool OtaUpdater::isUpdateNewer() const {
  return updateAvailable && !latestVersion.empty() &&
         release_asset_policy::isNewerVersion(CROSSPOINT_VERSION, latestVersion.c_str());
}

const std::string& OtaUpdater::getLatestVersion() const { return latestVersion; }

const char* OtaUpdater::getDeviceModelName() const { return targetDisplayName(currentOtaTarget()); }

OtaUpdater::OtaUpdaterError OtaUpdater::installUpdate(ProgressCallback onProgress, void* ctx, PhaseCallback onPhase) {
#if !NOOIR_FIRMWARE_WRITE_ENABLED
  (void)onProgress;
  (void)ctx;
  (void)onPhase;
  LOG_ERR("OTA", "firmware writes are disabled in this build profile");
  return UNSUPPORTED_DEVICE;
#else
  if (!release_asset_policy::canInstallForCurrentTarget(checkedTarget, currentOtaTarget())) {
    LOG_ERR("OTA", "Refusing install because device identity or OTA acceptance is unsupported");
    return UNSUPPORTED_DEVICE;
  }
  if (!isUpdateNewer()) {
    return UPDATE_OLDER_ERROR;
  }

  // Drive the OTA partition directly. GitHub's API and release assets support
  // TLS 1.2; use the ESP CA bundle and an exact origin allowlist rather than the
  // separate WolfSSL path used for TLS 1.3-only services.
  const esp_partition_t* updatePartition = esp_ota_get_next_update_partition(nullptr);
  if (!updatePartition) {
    LOG_ERR("OTA", "No OTA partition available");
    return INTERNAL_UPDATE_ERROR;
  }

  esp_ota_handle_t otaHandle = 0;
  esp_err_t esp_err = esp_ota_begin(updatePartition, OTA_SIZE_UNKNOWN, &otaHandle);
  if (esp_err != ESP_OK) {
    LOG_ERR("OTA", "esp_ota_begin failed: %s", esp_err_to_name(esp_err));
    return INTERNAL_UPDATE_ERROR;
  }

  /* For better timing and connectivity, we disable power saving for WiFi */
  esp_wifi_set_ps(WIFI_PS_NONE);

  processedSize = 0;
  int lastReportedPct = -1;
  bool flashOk = true;
  bool lengthOk = true;
  mbedtls_sha256_context shaCtx;
  if (verifyFirmwareSha256) {
    mbedtls_sha256_init(&shaCtx);
    if (mbedtls_sha256_starts(&shaCtx, 0) != 0) {
      mbedtls_sha256_free(&shaCtx);
      esp_ota_abort(otaHandle);
      return INTERNAL_UPDATE_ERROR;
    }
  }
  if (onPhase) onPhase(ctx, InstallPhase::DOWNLOADING);
  const bool fetchOk = HttpDownloader::fetchVerifiedHttps(
      otaUrl,
      [&](const uint8_t* data, size_t len) {
        if (processedSize > totalSize || len > totalSize - processedSize) {
          lengthOk = false;
          return false;
        }
        if (esp_ota_write(otaHandle, data, len) != ESP_OK) {
          flashOk = false;
          return false;  // abort the transfer
        }
        if (verifyFirmwareSha256 && mbedtls_sha256_update(&shaCtx, data, len) != 0) {
          flashOk = false;
          return false;
        }
        processedSize += len;
        // Fire the callback only on whole-percent change. Per-chunk updates wake the
        // render task, whose framebuffer work contends with TLS on the internal arena,
        // and e-ink can't repaint faster than a percent tick anyway.
        if (onProgress && totalSize > 0) {
          const int pct = static_cast<int>(static_cast<uint64_t>(processedSize) * 100 / totalSize);
          if (pct != lastReportedPct) {
            lastReportedPct = pct;
            onProgress(ctx);
          }
        }
        return true;
      },
      kOtaHttpsHosts, sizeof(kOtaHttpsHosts) / sizeof(kOtaHttpsHosts[0]));

  /* Return back to default power saving for WiFi in case of failing */
  esp_wifi_set_ps(WIFI_PS_MIN_MODEM);

  if (!fetchOk || !flashOk) {
    LOG_ERR("OTA", "Firmware install failed (%s)",
            !lengthOk ? "asset size mismatch" : (flashOk ? "download" : "flash write"));
    if (verifyFirmwareSha256) mbedtls_sha256_free(&shaCtx);
    esp_ota_abort(otaHandle);
    if (!lengthOk) return INTEGRITY_ERROR;
    return flashOk ? HTTP_ERROR : INTERNAL_UPDATE_ERROR;
  }

  if (onPhase) onPhase(ctx, InstallPhase::VERIFYING);

  if (processedSize != totalSize) {
    LOG_ERR("OTA", "Firmware asset size does not match the release record");
    if (verifyFirmwareSha256) mbedtls_sha256_free(&shaCtx);
    esp_ota_abort(otaHandle);
    return INTEGRITY_ERROR;
  }

  if (verifyFirmwareSha256) {
    uint8_t actualDigest[32];
    char actualHex[65];
    static constexpr char kHex[] = "0123456789abcdef";
    const bool digestReady = mbedtls_sha256_finish(&shaCtx, actualDigest) == 0;
    mbedtls_sha256_free(&shaCtx);
    if (!digestReady) {
      esp_ota_abort(otaHandle);
      return INTERNAL_UPDATE_ERROR;
    }
    for (size_t i = 0; i < sizeof(actualDigest); ++i) {
      actualHex[i * 2] = kHex[actualDigest[i] >> 4];
      actualHex[i * 2 + 1] = kHex[actualDigest[i] & 0x0f];
    }
    actualHex[64] = '\0';
    if (strcmp(actualHex, expectedFirmwareSha256) != 0) {
      LOG_ERR("OTA", "Downloaded firmware SHA-256 does not match the release record");
      esp_ota_abort(otaHandle);
      return INTEGRITY_ERROR;
    }
  }

  esp_err = esp_ota_end(otaHandle);  // verifies the written image
  if (esp_err != ESP_OK) {
    LOG_ERR("OTA", "esp_ota_end failed: %s", esp_err_to_name(esp_err));
    return INTERNAL_UPDATE_ERROR;
  }

  if (onPhase) onPhase(ctx, InstallPhase::INSTALLING);
  esp_err = esp_ota_set_boot_partition(updatePartition);
  if (esp_err != ESP_OK) {
    LOG_ERR("OTA", "esp_ota_set_boot_partition failed: %s", esp_err_to_name(esp_err));
    return INTERNAL_UPDATE_ERROR;
  }

  LOG_INF("OTA", "Update completed");
  return OK;
#endif
}
