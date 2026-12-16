#include "HttpDownloader.h"

#include "util/UrlUtils.h"
#include "HttpTransferPolicy.h"

#include <Arduino.h>
#include <Logging.h>
#include <Memory.h>
#include <base64.h>

#include <functional>
#include <cstring>
#include <string>

#include <TaskWatchdog.h>

#ifndef NOOIR_KOSYNC_FONT_DIAGNOSTICS
#define NOOIR_KOSYNC_FONT_DIAGNOSTICS 0
#endif

#if defined(FREEINK_NET_WOLFSSL)
#include <SecureHttpClient.h>

extern "C" void wolfSSL_Arduino_Serial_Print(const char* const msg) { LOG_DBG("WOLFSSL", "%s", msg); }
#endif
#if defined(ARDUINO_ARCH_ESP32)
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#endif
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <mbedtls/sha256.h>
#else
#include <openssl/evp.h>
#endif

namespace {
#if defined(ARDUINO_ARCH_ESP32)
// RX holds the response headers. Smaller buffers leave enough contiguous heap
// for mbedTLS on redirect-heavy OPDS feeds while still preserving the headers
// we read directly (Location, Content-Length).
constexpr int HTTP_RX_BUF = 2048;
constexpr int HTTP_TX_BUF = 512;
#endif
// Per-socket-op timeout. Some OPDS download endpoints are slow to send headers
// (>15s) and chunked catalogs stall mid-body, so 15s killed them. 60s gives
// slow servers room. esp_http_client's timeout_ms is uint32, so unlike Arduino
// HTTPClient's uint16 setTimeout it doesn't silently truncate.
constexpr int HTTP_TIMEOUT_MS = 60000;
constexpr size_t READ_CHUNK = 1024;

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
uint32_t fontNetworkMinFree = 0xFFFFFFFFu;
uint32_t fontNetworkMinMaxAlloc = 0xFFFFFFFFu;

void fontNetworkDiagnostic(const char* stage, const int status = 0, const size_t bytes = 0,
                           const bool resetWindow = false) {
  const uint32_t freeHeap = ESP.getFreeHeap();
  const uint32_t maxAllocHeap = ESP.getMaxAllocHeap();
  if (resetWindow) {
    fontNetworkMinFree = freeHeap;
    fontNetworkMinMaxAlloc = maxAllocHeap;
  } else {
    if (freeHeap < fontNetworkMinFree) fontNetworkMinFree = freeHeap;
    if (maxAllocHeap < fontNetworkMinMaxAlloc) fontNetworkMinMaxAlloc = maxAllocHeap;
  }
  LOG_INF("FNDIAG", "stage=%s free=%u min=%u max=%u omin=%u omax=%u n=%u r=%d", stage, freeHeap,
          ESP.getMinFreeHeap(), maxAllocHeap, fontNetworkMinFree, fontNetworkMinMaxAlloc,
          static_cast<unsigned>(bytes), status);
}
#endif

struct Sink {
  std::function<bool(const uint8_t*, size_t)> write;  // returns false to abort the transfer
  HttpDownloader::ProgressCallback progress;
  bool* cancelFlag = nullptr;
  size_t total = 0;
  size_t downloaded = 0;
  const char* const* allowedHttpsHosts = nullptr;
  size_t allowedHttpsHostCount = 0;
};

#if defined(FREEINK_NET_WOLFSSL)
HttpDownloader::DownloadError runGetWolf(const std::string& startUrl, const std::string& username,
                                         const std::string& password, Sink& sink,
                                         const bool downgradeRedirectsToHttp) {
  std::string url = startUrl;
  std::string authUsername = username;
  std::string authPassword = password;
  int redirectsFollowed = 0;

  while (true) {
    freeink::SecureHttpClient http;
    http.setTimeout(HTTP_TIMEOUT_MS);
    http.setInsecure();
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    fontNetworkDiagnostic("tls_begin", 0, static_cast<size_t>(redirectsFollowed));
#endif
    if (!http.begin(url)) {
      LOG_ERR("HTTP", "wolfSSL bad URL: %s", url.c_str());
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
      fontNetworkDiagnostic("tls_begin_fail", -1, static_cast<size_t>(redirectsFollowed));
#endif
      return HttpDownloader::HTTP_ERROR;
    }
    // setUserAgent replaces SecureHttpClient's built-in UA; addHeader would
    // append a second User-Agent header, which strict servers reject (aiohttp
    // answers 400 "Duplicate 'User-Agent' header found").
    http.setUserAgent("CrossPoint-ESP32-" CROSSPOINT_VERSION);
    if (!authUsername.empty()) {
      const std::string credentials = authUsername + ":" + authPassword;
      const String encoded = base64::encode(credentials.c_str());
      http.addHeader("Authorization", std::string("Basic ") + encoded.c_str());
    }

    LOG_DBG("HTTP", "wolfSSL GET: %s", url.c_str());
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    fontNetworkDiagnostic("tls_get", 0, static_cast<size_t>(redirectsFollowed));
#endif
    const int status = http.GET(
        [&http, &sink](const uint8_t* data, size_t len) {
          resetTaskWatchdogIfSubscribed();
          if (http.getStatus() != 200) return true;
          if (sink.total == 0 && http.hasContentLength()) sink.total = http.getContentLength();
          if (!sink.write(data, len)) return false;
          sink.downloaded += len;
          // Call progress even for chunked responses (total == 0).  The
          // consumer can still repaint an indeterminate status and, more
          // importantly, poll its cancel flag while the server streams a
          // body without Content-Length.
          if (sink.progress) sink.progress(sink.downloaded, sink.total);
          return true;
        },
        [&sink]() { return sink.cancelFlag && *sink.cancelFlag; });

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    fontNetworkDiagnostic("tls_result", status, sink.downloaded);
#endif

    if (http.aborted()) return HttpDownloader::ABORTED;
    if (status < 0) {
      LOG_ERR("HTTP", "wolfSSL request failed: %s", url.c_str());
      return HttpDownloader::HTTP_ERROR;
    }
    if (HttpTransferPolicy::isRedirectStatus(status)) {
      if (!HttpTransferPolicy::mayFollowRedirect(status, redirectsFollowed)) {
        LOG_ERR("HTTP", "too many redirects");
        return HttpDownloader::HTTP_ERROR;
      }
      const std::string location = http.getHeader("location");
      std::string redirectedUrl;
      if (location.empty()) {
        LOG_ERR("HTTP", "wolfSSL bad redirect: %d", status);
        return HttpDownloader::HTTP_ERROR;
      }
      redirectedUrl = UrlUtils::buildUrl(url, location);
      if (!UrlUtils::sameOrigin(redirectedUrl, redirectedUrl)) {
        LOG_ERR("HTTP", "wolfSSL invalid redirect URL");
        return HttpDownloader::HTTP_ERROR;
      }
      if (UrlUtils::isHttpsDowngrade(url, redirectedUrl) && !downgradeRedirectsToHttp) {
        LOG_ERR("HTTP", "refusing HTTPS downgrade redirect");
        return HttpDownloader::HTTP_ERROR;
      }
      // Only the explicitly opted-in font-asset path may skip the second TLS
      // session. Keep ordinary HTTPS redirects (KOSync, OPDS, OTA, etc.)
      // secure, and do not downgrade an HTTP -> HTTPS redirect.
      if (downgradeRedirectsToHttp && url.rfind("https://", 0) == 0 &&
          redirectedUrl.rfind("https://", 0) == 0) {
        redirectedUrl.replace(0, 8, "http://");
      }
      if (!UrlUtils::sameOrigin(url, redirectedUrl)) {
        authUsername.clear();
        authPassword.clear();
      }
      url = std::move(redirectedUrl);
      ++redirectsFollowed;
      continue;
    }
    if (!HttpTransferPolicy::isSuccessfulStatus(status)) {
      LOG_ERR("HTTP", "wolfSSL unexpected status: %d", status);
      return HttpDownloader::HTTP_ERROR;
    }
    if (http.callbackAborted()) return HttpDownloader::FILE_ERROR;
    const size_t contentLength = http.hasContentLength() ? http.getContentLength() : 0;
    if (!HttpTransferPolicy::isResponseComplete(http.responseComplete(), contentLength, sink.downloaded)) {
      LOG_ERR("HTTP", "wolfSSL incomplete: got %zu of %zu bytes", sink.downloaded, sink.total);
      return HttpDownloader::HTTP_ERROR;
    }
    return HttpDownloader::OK;
  }
}
#endif

// Streams a GET body through sink.write in READ_CHUNK pieces. Uses the manual
// open/fetch_headers/read path rather than esp_http_client_perform(): perform()
// pushes the whole body through an event callback and reports a chunked body
// that ends early as ESP_ERR_HTTP_INCOMPLETE_DATA, whereas the read loop streams
// large/slow files and surfaces a short read directly.
#if defined(ARDUINO_ARCH_ESP32)
HttpDownloader::DownloadError runGet(const std::string& url, const std::string& username, const std::string& password,
                                     Sink& sink) {
  if (sink.allowedHttpsHostCount &&
      !UrlUtils::isHttpsHostAllowed(url, sink.allowedHttpsHosts, sink.allowedHttpsHostCount)) {
    LOG_ERR("HTTP", "verified HTTPS URL is outside the allowed host set");
    return HttpDownloader::HTTP_ERROR;
  }
  esp_http_client_config_t config = {};
  config.url = url.c_str();
  config.buffer_size = HTTP_RX_BUF;
  config.buffer_size_tx = HTTP_TX_BUF;
  config.timeout_ms = HTTP_TIMEOUT_MS;
  // Verify HTTPS against the bundled CA roots. This build has esp-tls
  // CONFIG_ESP_TLS_INSECURE off, so an unverified TLS handshake can't be set
  // up at all; the model is public servers over verified https and local
  // servers over plain http (esp_http_client picks the transport from the URL
  // scheme, so http:// needs no cert config). The prior setInsecure() worked
  // only because Arduino's ssl_client drives mbedtls directly.
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.keep_alive_enable = true;

  esp_http_client_handle_t client = esp_http_client_init(&config);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  fontNetworkDiagnostic("tls_init", client ? 1 : -1);
#endif
  if (!client) {
    LOG_ERR("HTTP", "client init failed");
    return HttpDownloader::HTTP_ERROR;
  }

  esp_http_client_set_header(client, "User-Agent", "CrossPoint-ESP32-" CROSSPOINT_VERSION);
  if (!username.empty()) {
    // Preemptive Basic auth, like the prior addHeader; don't wait for a 401.
    const std::string credentials = username + ":" + password;
    const String header = "Basic " + base64::encode(credentials.c_str());
    esp_http_client_set_header(client, "Authorization", header.c_str());
  }

  // open()/read() does not auto-follow redirects (only perform() does), so step
  // 30x responses manually. OPDS download endpoints and the GitHub release CDN
  // both redirect.
  esp_err_t err = esp_http_client_open(client, 0);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  fontNetworkDiagnostic("tls_open", err == ESP_OK ? 0 : -1);
#endif
  if (err != ESP_OK) {
    LOG_ERR("HTTP", "open failed: %s", esp_err_to_name(err));
    esp_http_client_cleanup(client);
    return HttpDownloader::HTTP_ERROR;
  }
  int64_t contentLength = esp_http_client_fetch_headers(client);
  int status = esp_http_client_get_status_code(client);
  std::string currentUrl = url;
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  fontNetworkDiagnostic("http_headers", status, contentLength > 0 ? static_cast<size_t>(contentLength) : 0);
#endif
  int redirectsFollowed = 0;
  while (HttpTransferPolicy::mayFollowRedirect(status, redirectsFollowed)) {
    if (esp_http_client_set_redirection(client) != ESP_OK) break;
    char redirectedUrlBuffer[1024] = {};
    if (esp_http_client_get_url(client, redirectedUrlBuffer, sizeof(redirectedUrlBuffer)) != ESP_OK) {
      LOG_ERR("HTTP", "redirect URL unavailable");
      esp_http_client_cleanup(client);
      return HttpDownloader::HTTP_ERROR;
    }
    const std::string redirectedUrl(redirectedUrlBuffer);
    if (sink.allowedHttpsHostCount &&
        !UrlUtils::isHttpsHostAllowed(redirectedUrl, sink.allowedHttpsHosts, sink.allowedHttpsHostCount)) {
      LOG_ERR("HTTP", "verified HTTPS redirect is outside the allowed host set");
      esp_http_client_cleanup(client);
      return HttpDownloader::HTTP_ERROR;
    }
    if (UrlUtils::isHttpsDowngrade(currentUrl, redirectedUrl)) {
      LOG_ERR("HTTP", "refusing HTTPS downgrade redirect");
      esp_http_client_cleanup(client);
      return HttpDownloader::HTTP_ERROR;
    }
    if (!UrlUtils::sameOrigin(currentUrl, redirectedUrl)) {
      esp_http_client_delete_header(client, "Authorization");
    }
    currentUrl = redirectedUrl;
    ++redirectsFollowed;
    esp_http_client_close(client);
    err = esp_http_client_open(client, 0);
    if (err != ESP_OK) {
      LOG_ERR("HTTP", "redirect open failed: %s", esp_err_to_name(err));
      esp_http_client_cleanup(client);
      return HttpDownloader::HTTP_ERROR;
    }
    contentLength = esp_http_client_fetch_headers(client);
    status = esp_http_client_get_status_code(client);
  }

  if (!HttpTransferPolicy::isSuccessfulStatus(status)) {
    LOG_ERR("HTTP", "unexpected status: %d", status);
    esp_http_client_cleanup(client);
    return HttpDownloader::HTTP_ERROR;
  }

  // fetch_headers returns 0 for a chunked response (no Content-Length); leave
  // total at 0 so progress stays silent and the size check is skipped.
  sink.total = contentLength > 0 ? static_cast<size_t>(contentLength) : 0;

  auto buf = makeUniqueNoThrow<char[]>(READ_CHUNK);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  fontNetworkDiagnostic("asset_buffer", buf ? 1 : -1, READ_CHUNK);
#endif
  if (!buf) {
    LOG_ERR("HTTP", "OOM: %u byte read buffer", (unsigned)READ_CHUNK);
    esp_http_client_cleanup(client);
    return HttpDownloader::HTTP_ERROR;
  }

  while (true) {
    resetTaskWatchdogIfSubscribed();
    if (sink.cancelFlag && *sink.cancelFlag) {
      esp_http_client_cleanup(client);
      return HttpDownloader::ABORTED;
    }
    const int read = esp_http_client_read(client, buf.get(), READ_CHUNK);
    if (read < 0) {
      LOG_ERR("HTTP", "read error after %zu bytes", sink.downloaded);
      esp_http_client_cleanup(client);
      return HttpDownloader::HTTP_ERROR;
    }
    if (read == 0) break;  // all data received
    if (!sink.write(reinterpret_cast<const uint8_t*>(buf.get()), read)) {
      esp_http_client_cleanup(client);
      return HttpDownloader::FILE_ERROR;
    }
    sink.downloaded += read;
    // Chunked OPDS downloads have no known total, but still need progress
    // callbacks so the UI can remain responsive and cancellation is checked
    // between network reads.
    if (sink.progress) sink.progress(sink.downloaded, sink.total);
  }

  const bool complete = esp_http_client_is_complete_data_received(client);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  fontNetworkDiagnostic("http_body_done", complete ? 0 : -1, sink.downloaded);
#endif
  esp_http_client_cleanup(client);
  const size_t expectedLength = contentLength > 0 ? static_cast<size_t>(contentLength) : 0;
  if (!HttpTransferPolicy::isResponseComplete(complete, expectedLength, sink.downloaded)) {
    LOG_ERR("HTTP", "incomplete: got %zu of %zu bytes", sink.downloaded, sink.total);
    return HttpDownloader::HTTP_ERROR;
  }
  return HttpDownloader::OK;
}
#endif

// All HTTP(S) fetches go through wolfSSL when it is the active TLS stack: it
// speaks TLS 1.3 and reads large bodies from servers where the esp_http_client/
// mbedTLS path fails to connect or stalls mid-stream. Plain-http URLs still use a
// WiFiClient inside runGetWolf, so this is safe for non-TLS targets too.
HttpDownloader::DownloadError runGetSecure(const std::string& url, const std::string& username,
                                           const std::string& password, Sink& sink,
                                           const bool downgradeRedirectsToHttp = false) {
#if defined(FREEINK_NET_WOLFSSL)
  return runGetWolf(url, username, password, sink, downgradeRedirectsToHttp);
#elif defined(ARDUINO_ARCH_ESP32)
  // The current esp_http_client path does not expose the redirect target to
  // this streaming loop. Keep the opt-in ignored there rather than weakening
  // its verified-HTTPS redirect behavior.
  (void)downgradeRedirectsToHttp;
  return runGet(url, username, password, sink);
#else
  (void)url;
  (void)username;
  (void)password;
  (void)sink;
  (void)downgradeRedirectsToHttp;
  return HttpDownloader::HTTP_ERROR;
#endif
}

HttpDownloader::DownloadError runGetVerifiedHttps(const std::string& url, const char* const* allowedHosts,
                                                  const size_t allowedHostCount, Sink& sink) {
#if defined(ARDUINO_ARCH_ESP32)
  if (!allowedHosts || !allowedHostCount || !UrlUtils::isHttpsHostAllowed(url, allowedHosts, allowedHostCount))
    return HttpDownloader::HTTP_ERROR;
  sink.allowedHttpsHosts = allowedHosts;
  sink.allowedHttpsHostCount = allowedHostCount;
  // Always use esp_http_client with the bundled CA roots for this path, even
  // when the legacy WolfSSL transport is enabled for unrelated TLS 1.3 hosts.
  return runGet(url, "", "", sink);
#else
  (void)url;
  (void)allowedHosts;
  (void)allowedHostCount;
  (void)sink;
  return HttpDownloader::HTTP_ERROR;
#endif
}
}  // namespace

bool HttpDownloader::fetchUrl(const std::string& url, Stream& outContent, const std::string& username,
                              const std::string& password) {
  LOG_DBG("HTTP", "Fetching: %s", url.c_str());
  Sink sink;
  sink.write = [&outContent](const uint8_t* data, size_t len) { return outContent.write(data, len) == len; };
  return runGetSecure(url, username, password, sink) == OK;
}

bool HttpDownloader::fetchUrl(const std::string& url, std::string& outContent, const std::string& username,
                              const std::string& password) {
  LOG_DBG("HTTP", "Fetching: %s", url.c_str());
  outContent.clear();  // start clean; the sink appends, so don't carry prior content
  Sink sink;
  sink.write = [&outContent](const uint8_t* data, size_t len) {
    outContent.append(reinterpret_cast<const char*>(data), len);
    return true;
  };
  return runGetSecure(url, username, password, sink) == OK;
}

bool HttpDownloader::fetchUrl(const std::string& url, const DataCallback& onData, const std::string& username,
                              const std::string& password, bool* cancelFlag) {
  LOG_DBG("HTTP", "Fetching: %s", url.c_str());
  Sink sink;
  sink.write = onData;
  sink.cancelFlag = cancelFlag;
  return runGetSecure(url, username, password, sink) == OK;
}

bool HttpDownloader::fetchVerifiedHttps(const std::string& url, const DataCallback& onData,
                                        const char* const* allowedHosts, const size_t allowedHostCount,
                                        bool* cancelFlag) {
#if defined(ARDUINO_ARCH_ESP32)
  if (!onData) return false;
  LOG_DBG("HTTP", "Fetching verified HTTPS: %s", url.c_str());
  Sink sink;
  sink.write = onData;
  sink.cancelFlag = cancelFlag;
  return runGetVerifiedHttps(url, allowedHosts, allowedHostCount, sink) == OK;
#else
  (void)url;
  (void)onData;
  (void)allowedHosts;
  (void)allowedHostCount;
  (void)cancelFlag;
  return false;
#endif
}

HttpDownloader::DownloadError HttpDownloader::downloadToFile(const std::string& url, const std::string& destPath,
                                                             ProgressCallback progress, bool* cancelFlag,
                                                             const std::string& username, const std::string& password,
                                                             const bool downgradeRedirectsToHttp) {
  LOG_DBG("HTTP", "Downloading: %s -> %s", url.c_str(), destPath.c_str());

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  fontNetworkDiagnostic("file_open", 0);
#endif
  if (Storage.exists(destPath.c_str())) {
    Storage.remove(destPath.c_str());
  }
  HalFile file;
  if (!Storage.openFileForWrite("HTTP", destPath.c_str(), file)) {
    LOG_ERR("HTTP", "Failed to open file for writing");
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    fontNetworkDiagnostic("file_open_fail", -1);
#endif
    return FILE_ERROR;
  }

  Sink sink;
  sink.progress = std::move(progress);
  sink.cancelFlag = cancelFlag;
  sink.write = [&file](const uint8_t* data, size_t len) { return file.write(data, len) == len; };

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  fontNetworkDiagnostic("transfer_begin", 0, 0, true);
#endif
  const DownloadError result = runGetSecure(url, username, password, sink, downgradeRedirectsToHttp);
  // Close before any remove() on the same path; DESTRUCTOR_CLOSES_FILE would
  // otherwise close only after the remove.
  file.close();
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  fontNetworkDiagnostic("transfer_end", result, sink.downloaded);
#endif

  if (result != OK) {
    Storage.remove(destPath.c_str());
    return result;
  }
  if (!HttpTransferPolicy::hasDownloadBody(sink.downloaded)) {
    LOG_ERR("HTTP", "no data received");
    Storage.remove(destPath.c_str());
    return HTTP_ERROR;
  }
  LOG_DBG("HTTP", "Downloaded %zu bytes", sink.downloaded);
  return OK;
}

HttpDownloader::DownloadError HttpDownloader::downloadVerifiedHttpsToFile(
    const std::string& url, const std::string& stagingPath, const uint32_t expectedBytes, const char* expectedSha256,
    const char* const* allowedHosts, const size_t allowedHostCount, ProgressCallback progress, bool* cancelFlag) {
  if (url.empty() || stagingPath.empty() || stagingPath[0] != '/' || stagingPath.find("..") != std::string::npos ||
      !expectedBytes || expectedBytes > 128u * 1024u * 1024u || !expectedSha256 || std::strlen(expectedSha256) != 64 ||
      !allowedHosts || !allowedHostCount)
    return HTTP_ERROR;
  for (size_t i = 0; i < 64; ++i)
    if (!((expectedSha256[i] >= '0' && expectedSha256[i] <= '9') ||
          (expectedSha256[i] >= 'a' && expectedSha256[i] <= 'f')))
      return HTTP_ERROR;

#if !defined(ARDUINO_ARCH_ESP32)
  (void)progress;
  (void)cancelFlag;
  return HTTP_ERROR;
#else
  if (ESP.getFreeHeap() < MIN_TLS_FREE_HEAP || ESP.getMaxAllocHeap() < MIN_TLS_MAX_ALLOC) {
    LOG_ERR("HTTP", "Insufficient heap for verified resource download");
    return HTTP_ERROR;
  }
  if (Storage.exists(stagingPath.c_str())) Storage.remove(stagingPath.c_str());
  HalFile file;
  if (!Storage.openFileForWrite("RESOURCE", stagingPath.c_str(), file)) return FILE_ERROR;

  size_t downloaded = 0;
  bool digestReady = false;
  bool digestOk = false;
  uint8_t digest[32]{};
#if defined(SIMULATOR)
  EVP_MD_CTX* sha = EVP_MD_CTX_new();
  digestReady = sha && EVP_DigestInit_ex(sha, EVP_sha256(), nullptr) == 1;
#else
  mbedtls_sha256_context sha;
  mbedtls_sha256_init(&sha);
  digestReady = mbedtls_sha256_starts(&sha, 0) == 0;
#endif
  if (!digestReady) {
#if defined(SIMULATOR)
    EVP_MD_CTX_free(sha);
#else
    mbedtls_sha256_free(&sha);
#endif
    file.close();
    Storage.remove(stagingPath.c_str());
    return HTTP_ERROR;
  }

  const auto onData = [&](const uint8_t* data, const size_t size) {
    if ((!data && size) || size > expectedBytes - downloaded || file.write(data, size) != size) return false;
#if defined(SIMULATOR)
    if (EVP_DigestUpdate(sha, data, size) != 1) return false;
#else
    if (mbedtls_sha256_update(&sha, data, size) != 0) return false;
#endif
    downloaded += size;
    if (progress) progress(downloaded, expectedBytes);
    return true;
  };

  const bool received = fetchVerifiedHttps(url, onData, allowedHosts, allowedHostCount, cancelFlag);
#if defined(SIMULATOR)
  unsigned int digestSize = 0;
  digestOk = EVP_DigestFinal_ex(sha, digest, &digestSize) == 1 && digestSize == sizeof(digest);
  EVP_MD_CTX_free(sha);
#else
  digestOk = mbedtls_sha256_finish(&sha, digest) == 0;
  mbedtls_sha256_free(&sha);
#endif
  const bool closed = file.close();
  static constexpr char hex[] = "0123456789abcdef";
  bool hashMatches = digestOk;
  for (size_t i = 0; i < 32 && hashMatches; ++i) {
    hashMatches = expectedSha256[i * 2] == hex[digest[i] >> 4] && expectedSha256[i * 2 + 1] == hex[digest[i] & 0x0f];
  }
  if (!received || !closed || downloaded != expectedBytes || !hashMatches) {
    Storage.remove(stagingPath.c_str());
    return received ? FILE_ERROR : HTTP_ERROR;
  }
  return OK;
#endif
}
