#pragma once
#include <HalStorage.h>

#include <cstdint>
#include <functional>
#include <string>

/**
 * HTTP client utility for fetching content and downloading files. Built on
 * esp_http_client: https is verified against the CA bundle, plain http is
 * used for local servers (transport is chosen from the URL scheme).
 */
class HttpDownloader {
 public:
  using ProgressCallback = std::function<void(size_t downloaded, size_t total)>;
  // Called with each body chunk as it arrives; return false to abort. Lets a
  // streaming parser consume the response without buffering the whole body.
  using DataCallback = std::function<bool(const uint8_t* data, size_t len)>;

  enum DownloadError {
    OK = 0,
    HTTP_ERROR,
    FILE_ERROR,
    ABORTED,
  };

  // Pre-flight floor for starting a TLS transfer. Below this the session or
  // its ~17KB record buffer can fail mid-stream on the C3. Callers should
  // check before downloadToFile() and fail into their error UI instead.
  static constexpr uint32_t MIN_TLS_FREE_HEAP = 40000;
  static constexpr uint32_t MIN_TLS_MAX_ALLOC = 20000;

  /**
   * Fetch text content from a URL with optional credentials.
   */
  static bool fetchUrl(const std::string& url, std::string& outContent, const std::string& username = "",
                       const std::string& password = "");

  static bool fetchUrl(const std::string& url, Stream& stream, const std::string& username = "",
                       const std::string& password = "");

  /**
   * Stream the response body to onData as it arrives, without buffering it.
   */
  static bool fetchUrl(const std::string& url, const DataCallback& onData, const std::string& username = "",
                       const std::string& password = "", bool* cancelFlag = nullptr);

  /**
   * Stream an HTTPS response through the ESP CA bundle, requiring every URL
   * and redirect to use an exact allowlisted hostname on port 443.
   */
  static bool fetchVerifiedHttps(const std::string& url, const DataCallback& onData, const char* const* allowedHosts,
                                 size_t allowedHostCount, bool* cancelFlag = nullptr);

  // Streams an allowlisted HTTPS resource into an inactive staging file. The
  // file is retained only after exact byte-count and SHA-256 validation; the
  // caller must then run the category validator and transactional publisher.
  static DownloadError downloadVerifiedHttpsToFile(const std::string& url, const std::string& stagingPath,
                                                    uint32_t expectedBytes, const char* expectedSha256,
                                                    const char* const* allowedHosts, size_t allowedHostCount,
                                                    ProgressCallback progress = nullptr, bool* cancelFlag = nullptr);

  /**
   * Download a file to the SD card with optional credentials.
   *
   * downgradeRedirectsToHttp is reserved for the SD-font asset path. It
   * rewrites followed HTTPS redirect targets to HTTP so a GitHub release
   * asset does not require a second wolfSSL session on low-heap devices.
   */
  static DownloadError downloadToFile(const std::string& url, const std::string& destPath,
                                      ProgressCallback progress = nullptr, bool* cancelFlag = nullptr,
                                      const std::string& username = "", const std::string& password = "",
                                      bool downgradeRedirectsToHttp = false);
};
