#include "KOReaderSyncClient.h"

#include <ArduinoJson.h>
#include <Logging.h>
#include <Memory.h>
#include <SecureHttpClient.h>
#include <base64.h>

#include <algorithm>
#include <string>
#include <cstring>
#include <cstdio>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <esp_mac.h>
#endif

#include "KOReaderCredentialStore.h"
#include "ProgressChangeFeed.h"
#include "SessionAckParser.h"

#ifndef NOOIR_KOSYNC_FONT_DIAGNOSTICS
#define NOOIR_KOSYNC_FONT_DIAGNOSTICS 0
#endif

int KOReaderSyncClient::lastHttpCode = 0;

namespace {
// CrossPoint keeps one row per (document, device_id), and its change feed
// excludes the calling reader by this id. Derive a stable id from the factory
// MAC so two Nooir readers never overwrite or suppress each other's changes.
const std::string& syncDeviceId() {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  static const std::string id = [] {
    uint8_t mac[6]{};
    if (esp_efuse_mac_get_default(mac) != ESP_OK) return std::string("crosspoint-reader");
    char formatted[20]{};
    snprintf(formatted, sizeof(formatted), "nooir-%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4],
             mac[5]);
    return std::string(formatted);
  }();
#else
  static const std::string id = "nooir-simulator";
#endif
  return id;
}

// KOSync's TLS-1.3 servers can't be reached through the precompiled system
// mbedTLS (TLS 1.3 is stubbed out), so requests run over wolfSSL via
// SecureHttpClient. The handshake still needs working heap; gate on it. wolfSSL's
// footprint is smaller than mbedTLS's old ~48KB peak, but keep a conservative
// floor. Check both total free heap and largest contiguous block so fragmented
// heap does not fall through into a failed TLS allocation path.
// MEMFIX-PORT: TLS heap gate; portable
// Field data (July 2026): launching sync from a reader session lands at
// 51.9-58.2 KB free / 42-53 KB maxAlloc after WiFi comes up. wolfSSL handles
// allocation failure by returning MEMORY_E (no abort under -fno-exceptions),
// so an optimistic attempt degrades to the same clean "sync failed" as the
// gate — the gate only needs to keep out states where a doomed handshake
// would waste tens of seconds, not guarantee success.
//
// Free and largest-block have separate requirements: with SP ECC
// (WOLFSSL_HAVE_SP_ECC) the handshake's crypto uses fixed 256-bit arrays, so
// the largest single TLS allocation is the ~17 KB wolfSSL record buffer, not
// a run of fast-math bignums. A handshake was measured succeeding inside a
// 43 KB largest block; requiring 50 KB contiguous refused syncs that fit.
constexpr uint32_t MIN_FREE_FOR_TLS = 50000;
constexpr uint32_t MIN_BLOCK_FOR_TLS = 20000;
constexpr size_t MAX_PROGRESS_RESPONSE_BYTES = KOReaderProgressChangeFeed::MAX_RESPONSE_BYTES;

bool isHttpSuccess(const int status) { return status >= 200 && status < 300; }

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
void syncDiagnostic(const char* stage, const int status = 0, const char* document = "", const size_t progressBytes = 0,
                    const float percentage = 0.0f, const bool includeServer = false) {
  const std::string server = includeServer ? KOREADER_STORE.getBaseUrl() : "-";
  LOG_INF("KSDIAG", "stage=%s code=%d free=%u min=%u max=%u doc=%s plen=%u pct=%.3f srv=%s", stage, status,
          ESP.getFreeHeap(), ESP.getMinFreeHeap(), ESP.getMaxAllocHeap(), document ? document : "-",
          static_cast<unsigned>(progressBytes), percentage, server.c_str());
}
#endif

// Apply the shared KOSync auth headers after begin(). x-auth-* is the native
// KOSync scheme; Basic auth is added for Calibre-Web-Automated compatibility.
void applyAuthHeaders(freeink::SecureHttpClient& http) {
  http.addHeader("Accept", "application/vnd.koreader.v1+json");
  http.addHeader("x-auth-user", KOREADER_STORE.getUsername());
  http.addHeader("x-auth-key", KOREADER_STORE.getMd5Password());
  const std::string credentials = KOREADER_STORE.getUsername() + ":" + KOREADER_STORE.getPassword();
  const String encoded = base64::encode(credentials.c_str());
  http.addHeader("Authorization", std::string("Basic ") + encoded.c_str());
}

// True when free heap is too low to risk a TLS handshake.
bool insufficientHeap() {
  const uint32_t freeHeap = ESP.getFreeHeap();
  const uint32_t maxAllocHeap = ESP.getMaxAllocHeap();
  if (freeHeap < MIN_FREE_FOR_TLS || maxAllocHeap < MIN_BLOCK_FOR_TLS) {
    LOG_ERR("KOSync", "Insufficient heap for TLS handshake: %u bytes free (need %u), %u max alloc (need %u)", freeHeap,
            MIN_FREE_FOR_TLS, maxAllocHeap, MIN_BLOCK_FOR_TLS);
    return true;
  }
  return false;
}
}  // namespace

std::string KOReaderSyncClient::getDeviceId() { return syncDeviceId(); }

KOReaderSyncClient::Error KOReaderSyncClient::putGlobalStats(const std::string& jsonBody) {
#if defined(SIMULATOR)
  // Native SDL2 has no network transport. Keep the firmware-only bounded PUT
  // acknowledgement path out of the simulator's smaller HTTP stub API.
  (void)jsonBody;
  return UNSUPPORTED;
#else
  lastHttpCode = 0;
  if (!KOREADER_STORE.usesCrossPointSyncServer()) return UNSUPPORTED;
  if (!KOREADER_STORE.hasCredentials()) return NO_CREDENTIALS;
  constexpr size_t MAX_BODY_BYTES = 2048;
  constexpr size_t MAX_ACK_BYTES = 512;
  if (jsonBody.empty() || jsonBody.size() > MAX_BODY_BYTES) return JSON_ERROR;

  const uint32_t startedAt = millis();
  const uint32_t freeAtStart = ESP.getFreeHeap();
  const uint32_t largestAtStart = ESP.getMaxAllocHeap();
  if (insufficientHeap()) return LOW_MEMORY;

  const std::string url = KOREADER_STORE.getBaseUrl() + "/api/v1/stats/counters/global";
  freeink::SecureHttpClient http;
  http.setInsecure();
  if (!http.begin(url)) return NETWORK_ERROR;
  applyAuthHeaders(http);
  http.addHeader("Content-Type", "application/json");
  auto responseBuffer = makeUniqueNoThrow<char[]>(MAX_ACK_BYTES + 1);
  if (!responseBuffer) {
    http.end();
    return LOW_MEMORY;
  }

  size_t responseBytes = 0;
  bool oversized = false;
  const int httpCode = http.sendRequest(
      "PUT", reinterpret_cast<const uint8_t*>(jsonBody.data()), jsonBody.size(),
      [&](const uint8_t* data, const size_t length) {
        if ((http.hasContentLength() && http.getContentLength() > MAX_ACK_BYTES) ||
            length > MAX_ACK_BYTES - responseBytes) {
          oversized = true;
          return false;
        }
        std::memcpy(responseBuffer.get() + responseBytes, data, length);
        responseBytes += length;
        return true;
      });
  if (http.hasContentLength() && http.getContentLength() > MAX_ACK_BYTES) oversized = true;
  const bool complete = http.responseComplete();
  const bool callbackAborted = http.callbackAborted();
  http.end();
  lastHttpCode = httpCode;

  if (httpCode <= 0) return NETWORK_ERROR;
  if (httpCode == 401) return AUTH_FAILED;
  if (httpCode == 404) return UNSUPPORTED;
  if (!isHttpSuccess(httpCode)) return SERVER_ERROR;
  if (oversized || callbackAborted || !complete || responseBytes == 0) return JSON_ERROR;

  responseBuffer[responseBytes] = '\0';
  JsonDocument ack;
  if (deserializeJson(ack, responseBuffer.get(), responseBytes)) return JSON_ERROR;
  if (!ack["counter_ids"].is<uint32_t>() || ack["counter_ids"].as<uint32_t>() != 1 ||
      !ack["until"].is<uint32_t>()) {
    LOG_ERR("KOSync", "CrossPoint stats response did not acknowledge counter ids");
    return UNSUPPORTED;
  }

  LOG_INF("KOSync", "Stats result=ok http=%d request_bytes=%u response_bytes=%u elapsed_ms=%u free=%u->%u largest=%u->%u min=%u",
          httpCode, static_cast<unsigned>(jsonBody.size()), static_cast<unsigned>(responseBytes),
          static_cast<unsigned>(millis() - startedAt), static_cast<unsigned>(freeAtStart),
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(largestAtStart),
          static_cast<unsigned>(ESP.getMaxAllocHeap()), static_cast<unsigned>(ESP.getMinFreeHeap()));
  return OK;
#endif
}

KOReaderSyncClient::Error KOReaderSyncClient::putReadingSessions(const std::string& jsonBody,
                                                                  std::vector<std::string>& acknowledgedIds,
                                                                  std::vector<KOReaderRejectedSession>& rejected) {
  acknowledgedIds.clear();
  rejected.clear();
#if defined(SIMULATOR)
  (void)jsonBody;
  return UNSUPPORTED;
#else
  lastHttpCode = 0;
  if (!KOREADER_STORE.usesCrossPointSyncServer()) return UNSUPPORTED;
  if (!KOREADER_STORE.hasCredentials()) return NO_CREDENTIALS;
  constexpr size_t MAX_BODY_BYTES = 4096;
  constexpr size_t MAX_ACK_BYTES = KOReaderSessionAckParser::MAX_RESPONSE_BYTES;
  if (jsonBody.empty() || jsonBody.size() > MAX_BODY_BYTES) return JSON_ERROR;

  const uint32_t startedAt = millis();
  const uint32_t freeAtStart = ESP.getFreeHeap();
  const uint32_t largestAtStart = ESP.getMaxAllocHeap();
  if (insufficientHeap()) return LOW_MEMORY;

  const std::string url = KOREADER_STORE.getBaseUrl() + "/api/v1/stats/sessions";
  freeink::SecureHttpClient http;
  http.setInsecure();
  if (!http.begin(url)) return NETWORK_ERROR;
  applyAuthHeaders(http);
  http.addHeader("Content-Type", "application/json");
  auto responseBuffer = makeUniqueNoThrow<char[]>(MAX_ACK_BYTES + 1);
  if (!responseBuffer) {
    http.end();
    return LOW_MEMORY;
  }

  size_t responseBytes = 0;
  bool oversized = false;
  const int httpCode = http.sendRequest(
      "PUT", reinterpret_cast<const uint8_t*>(jsonBody.data()), jsonBody.size(),
      [&](const uint8_t* data, const size_t length) {
        if ((http.hasContentLength() && http.getContentLength() > MAX_ACK_BYTES) ||
            length > MAX_ACK_BYTES - responseBytes) {
          oversized = true;
          return false;
        }
        std::memcpy(responseBuffer.get() + responseBytes, data, length);
        responseBytes += length;
        return true;
      });
  if (http.hasContentLength() && http.getContentLength() > MAX_ACK_BYTES) oversized = true;
  const bool complete = http.responseComplete();
  const bool callbackAborted = http.callbackAborted();
  http.end();
  lastHttpCode = httpCode;

  if (httpCode <= 0) return NETWORK_ERROR;
  if (httpCode == 401) return AUTH_FAILED;
  if (httpCode == 404) return UNSUPPORTED;
  if (!isHttpSuccess(httpCode)) return SERVER_ERROR;
  if (oversized || callbackAborted || !complete || responseBytes == 0) return JSON_ERROR;

  responseBuffer[responseBytes] = '\0';
  const auto parsed = KOReaderSessionAckParser::parse(responseBuffer.get(), responseBytes, acknowledgedIds, rejected);
  if (parsed != KOReaderSessionAckParser::Result::OK) return JSON_ERROR;

  LOG_INF("KOSync", "Session result=ok http=%d request_bytes=%u response_bytes=%u ack=%u elapsed_ms=%u free=%u->%u largest=%u->%u min=%u",
          httpCode, static_cast<unsigned>(jsonBody.size()), static_cast<unsigned>(responseBytes),
          static_cast<unsigned>(acknowledgedIds.size()), static_cast<unsigned>(millis() - startedAt),
          static_cast<unsigned>(freeAtStart), static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(largestAtStart), static_cast<unsigned>(ESP.getMaxAllocHeap()),
          static_cast<unsigned>(ESP.getMinFreeHeap()));
  return OK;
#endif
}

KOReaderSyncClient::Error KOReaderSyncClient::authenticate() {
  lastHttpCode = 0;
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  syncDiagnostic("auth_begin", 0, "", 0, 0.0f, true);
#endif
  if (!KOREADER_STORE.hasCredentials()) {
    LOG_DBG("KOSync", "No credentials configured");
    return NO_CREDENTIALS;
  }

  const std::string url = KOREADER_STORE.getBaseUrl() + "/users/auth";
  LOG_DBG("KOSync", "Authenticating: %s (heap: %u)", url.c_str(), (unsigned)ESP.getFreeHeap());
  if (insufficientHeap()) {
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    syncDiagnostic("auth_gate", -1);
#endif
    return LOW_MEMORY;
  }

  freeink::SecureHttpClient http;
  http.setInsecure();
  if (!http.begin(url)) {
    LOG_ERR("KOSync", "Bad URL: %s", url.c_str());
    return NETWORK_ERROR;
  }
  applyAuthHeaders(http);
  const int httpCode = http.GET();
  http.end();
  lastHttpCode = httpCode;

  LOG_DBG("KOSync", "Auth response: %d", httpCode);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  syncDiagnostic("auth_result", httpCode);
#endif

  if (httpCode <= 0) return NETWORK_ERROR;
  if (isHttpSuccess(httpCode)) return OK;
  if (httpCode == 401) return AUTH_FAILED;
  return SERVER_ERROR;
}

KOReaderSyncClient::Error KOReaderSyncClient::createUser() {
  lastHttpCode = 0;
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  syncDiagnostic("create_begin", 0, "", 0, 0.0f, true);
#endif
  if (!KOREADER_STORE.hasCredentials()) {
    LOG_DBG("KOSync", "No credentials configured");
    return NO_CREDENTIALS;
  }

  const std::string url = KOREADER_STORE.getBaseUrl() + "/users/create";
  LOG_DBG("KOSync", "Creating account: %s (heap: %u)", url.c_str(), (unsigned)ESP.getFreeHeap());
  if (insufficientHeap()) {
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    syncDiagnostic("create_gate", -1);
#endif
    return LOW_MEMORY;
  }

  JsonDocument doc;
  doc["username"] = KOREADER_STORE.getUsername();
  doc["password"] = KOREADER_STORE.getMd5Password();
  std::string body;
  serializeJson(doc, body);

  freeink::SecureHttpClient http;
  http.setInsecure();
  if (!http.begin(url)) {
    LOG_ERR("KOSync", "Bad URL: %s", url.c_str());
    return NETWORK_ERROR;
  }
  http.addHeader("Accept", "application/vnd.koreader.v1+json");
  http.addHeader("Content-Type", "application/json");
  const int httpCode = http.sendRequest("POST", body);
  http.end();
  lastHttpCode = httpCode;

  LOG_DBG("KOSync", "Create user response: %d", httpCode);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  syncDiagnostic("create_result", httpCode);
#endif

  if (httpCode <= 0) return NETWORK_ERROR;
  if (isHttpSuccess(httpCode)) return OK;
  if (httpCode == 402) return USER_EXISTS;
  return SERVER_ERROR;
}

KOReaderSyncClient::Error KOReaderSyncClient::getProgress(const std::string& documentHash,
                                                          KOReaderProgress& outProgress) {
  lastHttpCode = 0;
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  syncDiagnostic("get_begin", 0, documentHash.c_str(), 0, 0.0f, true);
#endif
  if (!KOREADER_STORE.hasCredentials()) {
    LOG_DBG("KOSync", "No credentials configured");
    return NO_CREDENTIALS;
  }

  const std::string url = KOREADER_STORE.getBaseUrl() + "/syncs/progress/" + documentHash;
  LOG_DBG("KOSync", "Getting progress: %s (heap: %u)", url.c_str(), (unsigned)ESP.getFreeHeap());
  if (insufficientHeap()) {
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    syncDiagnostic("get_gate", -1, documentHash.c_str());
#endif
    return LOW_MEMORY;
  }

  freeink::SecureHttpClient http;
  http.setInsecure();
  if (!http.begin(url)) {
    LOG_ERR("KOSync", "Bad URL: %s", url.c_str());
    return NETWORK_ERROR;
  }
  applyAuthHeaders(http);
  auto responseBuffer = makeUniqueNoThrow<char[]>(MAX_PROGRESS_RESPONSE_BYTES + 1);
  if (!responseBuffer) {
    http.end();
    LOG_ERR("KOSync", "Unable to allocate bounded progress response buffer");
    return LOW_MEMORY;
  }

  size_t responseBytes = 0;
  bool oversized = false;
  const int httpCode = http.GET([&](const uint8_t* data, const size_t len) {
    if (http.hasContentLength() && http.getContentLength() > MAX_PROGRESS_RESPONSE_BYTES) {
      oversized = true;
      return false;
    }
    if (len > MAX_PROGRESS_RESPONSE_BYTES - responseBytes) {
      oversized = true;
      return false;
    }
    std::memcpy(responseBuffer.get() + responseBytes, data, len);
    responseBytes += len;
    return true;
  });
  if (http.hasContentLength() && http.getContentLength() > MAX_PROGRESS_RESPONSE_BYTES) oversized = true;
  const bool responseComplete = http.responseComplete();
  const bool callbackAborted = http.callbackAborted();
  lastHttpCode = httpCode;

  LOG_DBG("KOSync", "Get progress response: %d", httpCode);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  syncDiagnostic("get_result", httpCode, documentHash.c_str());
#endif

  if (httpCode <= 0) {
    http.end();
    return NETWORK_ERROR;
  }

  // Some KOSync-compatible servers use the HTTP-semantic representation for
  // "no progress". Handle it before trying to parse a response body.
  if (httpCode == 204) {
    http.end();
    return NOT_FOUND;
  }

  if (isHttpSuccess(httpCode)) {
    http.end();

#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    syncDiagnostic("get_body", httpCode, documentHash.c_str(), responseBytes);
#endif

    if (oversized || callbackAborted) {
      LOG_ERR("KOSync", "Progress response exceeded %u-byte bound", static_cast<unsigned>(MAX_PROGRESS_RESPONSE_BYTES));
      return JSON_ERROR;
    }
    if (!responseComplete) {
      LOG_ERR("KOSync", "Progress response was incomplete after %u bytes", static_cast<unsigned>(responseBytes));
      return JSON_ERROR;
    }
    if (responseBytes == 0) {
      LOG_ERR("KOSync", "Successful progress response contained no payload");
      return JSON_ERROR;
    }

    responseBuffer[responseBytes] = '\0';
    JsonDocument doc;
    const DeserializationError error = deserializeJson(doc, responseBuffer.get(), responseBytes);

    if (error) {
      LOG_ERR("KOSync", "JSON parse failed: %s", error.c_str());
      return JSON_ERROR;
    }

    // The reference public server has historically represented a valid
    // no-progress response as HTTP 200 with an empty JSON object. Keep that
    // distinct from an empty body or malformed/non-object JSON.
    const JsonObjectConst responseObject = doc.as<JsonObjectConst>();
    if (!responseObject.isNull() && responseObject.size() == 0) {
      return NOT_FOUND;
    }

    const char* progressValue = doc["progress"].as<const char*>();
    if (progressValue == nullptr || progressValue[0] == '\0') {
      LOG_ERR("KOSync", "Successful progress response contained no usable progress");
      return JSON_ERROR;
    }

    outProgress.document = documentHash;
    outProgress.progress = doc["progress"].as<std::string>();
    outProgress.percentage = doc["percentage"].as<float>();
    outProgress.device = doc["device"].as<std::string>();
    outProgress.deviceId = doc["device_id"].as<std::string>();
    outProgress.timestamp = doc["timestamp"].as<int64_t>();

    // Extended crosspoint-sync field; absent on plain kosync servers.
    outProgress.position.reset();
    const JsonObjectConst pos = doc["position"].as<JsonObjectConst>();
    if (!pos.isNull()) {
      KOReaderRichPosition rich;
      rich.pctQ = pos["pctQ"].as<uint32_t>();
      rich.spineIndex = pos["spine"].as<uint16_t>();
      rich.pageNumber = pos["page"].as<uint16_t>();
      const uint16_t pages = pos["pages"].as<uint16_t>();
      rich.totalPages = pages > 0 ? pages : 1;
      const uint16_t para = pos["para"].as<uint16_t>();
      if (para > 0) rich.paragraphIndex = para;
      rich.xpath = pos["xpath"].as<const char*>() ? pos["xpath"].as<const char*>() : "";
      LOG_DBG("KOSync", "Got rich position: spine=%u page=%u/%u para=%u", rich.spineIndex, rich.pageNumber,
              rich.totalPages, para);
      outProgress.position = std::move(rich);
    }

    LOG_DBG("KOSync", "Got progress: %.2f%% at %s", outProgress.percentage * 100, outProgress.progress.c_str());
    return OK;
  }

  http.end();
  if (httpCode == 401) return AUTH_FAILED;
  if (httpCode == 404) return NOT_FOUND;
  return SERVER_ERROR;
}

KOReaderSyncClient::Error KOReaderSyncClient::getProgressChanges(const uint32_t since,
                                                                  KOReaderProgressChangeVisitor visitor, void* context,
                                                                  KOReaderProgressChangesPage& outPage) {
  lastHttpCode = 0;
  if (!KOREADER_STORE.usesCrossPointSyncServer()) return UNSUPPORTED;
  if (!KOREADER_STORE.hasCredentials()) return NO_CREDENTIALS;
  if (!visitor) return JSON_ERROR;
  const uint32_t startedAt = millis();
  const uint32_t freeAtStart = ESP.getFreeHeap();
  const uint32_t largestAtStart = ESP.getMaxAllocHeap();

  const std::string url = KOREADER_STORE.getBaseUrl() + "/api/v1/progress/changes?since=" + std::to_string(since) +
                          "&limit=" + std::to_string(KOReaderProgressChangeFeed::MAX_CHANGES_PER_PAGE) +
                          "&device=" + syncDeviceId();
  LOG_DBG("KOSync", "Getting CrossPoint progress changes from cursor %u (heap: %u)", static_cast<unsigned>(since),
          static_cast<unsigned>(ESP.getFreeHeap()));
  if (insufficientHeap()) return LOW_MEMORY;

  freeink::SecureHttpClient http;
  http.setInsecure();
  if (!http.begin(url)) {
    LOG_ERR("KOSync", "Bad URL: %s", url.c_str());
    return NETWORK_ERROR;
  }
  applyAuthHeaders(http);
  auto responseBuffer = makeUniqueNoThrow<char[]>(MAX_PROGRESS_RESPONSE_BYTES + 1);
  if (!responseBuffer) {
    http.end();
    return LOW_MEMORY;
  }

  size_t responseBytes = 0;
  bool oversized = false;
  const int httpCode = http.GET([&](const uint8_t* data, const size_t length) {
    if ((http.hasContentLength() && http.getContentLength() > MAX_PROGRESS_RESPONSE_BYTES) ||
        length > MAX_PROGRESS_RESPONSE_BYTES - responseBytes) {
      oversized = true;
      return false;
    }
    std::memcpy(responseBuffer.get() + responseBytes, data, length);
    responseBytes += length;
    return true;
  });
  if (http.hasContentLength() && http.getContentLength() > MAX_PROGRESS_RESPONSE_BYTES) oversized = true;
  const bool responseComplete = http.responseComplete();
  const bool callbackAborted = http.callbackAborted();
  http.end();  // Release TLS buffers before parsing and visiting the response.
  lastHttpCode = httpCode;

  if (httpCode <= 0) return NETWORK_ERROR;
  if (httpCode == 401) return AUTH_FAILED;
  if (httpCode == 404) return UNSUPPORTED;
  if (!isHttpSuccess(httpCode)) return SERVER_ERROR;
  if (oversized || callbackAborted || !responseComplete || responseBytes == 0) {
    LOG_ERR("KOSync", "CrossPoint change page was oversized, incomplete, or empty");
    return JSON_ERROR;
  }

  responseBuffer[responseBytes] = '\0';
  const auto parsed = KOReaderProgressChangeFeed::parse(responseBuffer.get(), responseBytes, since, visitor, context,
                                                         outPage);
  LOG_INF("KOSync", "Change feed result=%u http=%d bytes=%u count=%u cursor=%u more=%u elapsed_ms=%u free=%u->%u largest=%u->%u min=%u",
          static_cast<unsigned>(parsed), httpCode, static_cast<unsigned>(responseBytes),
          parsed == KOReaderProgressChangeFeed::ParseResult::OK ? static_cast<unsigned>(outPage.count) : 0u,
          parsed == KOReaderProgressChangeFeed::ParseResult::OK ? static_cast<unsigned>(outPage.cursor) : since,
          parsed == KOReaderProgressChangeFeed::ParseResult::OK && outPage.more ? 1u : 0u,
          static_cast<unsigned>(millis() - startedAt), static_cast<unsigned>(freeAtStart),
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(largestAtStart),
          static_cast<unsigned>(ESP.getMaxAllocHeap()), static_cast<unsigned>(ESP.getMinFreeHeap()));
  switch (parsed) {
    case KOReaderProgressChangeFeed::ParseResult::OK:
      return OK;
    case KOReaderProgressChangeFeed::ParseResult::LOW_MEMORY:
      return LOW_MEMORY;
    case KOReaderProgressChangeFeed::ParseResult::VISITOR_STOPPED:
      return CANCELLED;
    case KOReaderProgressChangeFeed::ParseResult::INVALID_JSON:
    case KOReaderProgressChangeFeed::ParseResult::INVALID_SCHEMA:
      return JSON_ERROR;
  }
  return JSON_ERROR;
}

KOReaderSyncClient::Error KOReaderSyncClient::updateProgress(const KOReaderProgress& progress) {
  lastHttpCode = 0;
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  syncDiagnostic("put_begin", 0, progress.document.c_str(), progress.progress.size(), progress.percentage, true);
#endif
  if (!KOREADER_STORE.hasCredentials()) {
    LOG_DBG("KOSync", "No credentials configured");
    return NO_CREDENTIALS;
  }

  const std::string url = KOREADER_STORE.getBaseUrl() + "/syncs/progress";
  LOG_DBG("KOSync", "Updating progress: %s (heap: %u)", url.c_str(), (unsigned)ESP.getFreeHeap());
  if (insufficientHeap()) {
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
    syncDiagnostic("put_gate", -1, progress.document.c_str(), progress.progress.size(), progress.percentage);
#endif
    return LOW_MEMORY;
  }

  // Build JSON body
  JsonDocument doc;
  doc["document"] = progress.document;
  if (progress.metadata.has_value()) {
    auto meta = doc["metadata"].to<JsonObject>();
    meta["filename"] = progress.metadata->filename;
    meta["title"] = progress.metadata->title;
    meta["authors"] = progress.metadata->authors;
  }
  doc["progress"] = progress.progress;
  doc["percentage"] = progress.percentage;
  doc["device"] = KOREADER_STORE.getDeviceName();
  doc["device_id"] = syncDeviceId();
  if (progress.position.has_value() && KOREADER_STORE.usesCrossPointSyncServer()) {
    // Extended CrossPoint field. Do not send it to generic KOReader servers;
    // some self-hosted implementations reject unknown payload fields.
    const auto& p = *progress.position;
    auto pos = doc["position"].to<JsonObject>();
    pos["pctQ"] = p.pctQ;
    pos["spine"] = p.spineIndex;
    pos["page"] = p.pageNumber;
    pos["pages"] = p.totalPages;
    if (p.paragraphIndex.has_value()) pos["para"] = *p.paragraphIndex;
    // Server rejects the whole position object if xpath exceeds 120 bytes.
    if (!p.xpath.empty() && p.xpath.size() <= 120) pos["xpath"] = p.xpath;
  }

  std::string body;
  serializeJson(doc, body);

  LOG_DBG("KOSync", "Request body: %s", body.c_str());

  freeink::SecureHttpClient http;
  http.setInsecure();
  if (!http.begin(url)) {
    LOG_ERR("KOSync", "Bad URL: %s", url.c_str());
    return NETWORK_ERROR;
  }
  applyAuthHeaders(http);
  http.addHeader("Content-Type", "application/json");
  const int httpCode = http.sendRequest("PUT", body);
  http.end();
  lastHttpCode = httpCode;

  LOG_DBG("KOSync", "Update progress response: %d", httpCode);
#if NOOIR_KOSYNC_FONT_DIAGNOSTICS
  syncDiagnostic("put_result", httpCode, progress.document.c_str(), progress.progress.size(), progress.percentage);
#endif

  if (httpCode <= 0) return NETWORK_ERROR;
  if (isHttpSuccess(httpCode)) return OK;
  if (httpCode == 401) return AUTH_FAILED;
  return SERVER_ERROR;
}

const char* KOReaderSyncClient::errorString(Error error) {
  switch (error) {
    case OK:
      return "Success";
    case NO_CREDENTIALS:
      return "No credentials configured";
    case NETWORK_ERROR:
      return "Network error";
    case AUTH_FAILED:
      return "Authentication failed";
    case SERVER_ERROR:
      return "Server error (try again later)";
    case JSON_ERROR:
      return "JSON parse error";
    case NOT_FOUND:
      return "No progress found";
    case LOW_MEMORY:
      return "Not enough memory for sync — please retry";
    case UNSUPPORTED:
      return "This sync server does not support the CrossPoint Sync API";
    case CANCELLED:
      return "Sync stopped before saving the change cursor";
    case ACCOUNT_MISMATCH:
      return "Queued reading sessions belong to another sync account";
    default:
      return "Unknown error";
  }
}
