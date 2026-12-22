#include "SyncV1Https.h"

#include <ctime>
#include <limits>

#include "util/UrlUtils.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <ArduinoJson.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <strings.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>
#endif

#include "SyncContract.h"

namespace SyncV1Https {
namespace {
[[maybe_unused]] constexpr char kMediaType[] = "application/vnd.nooir.sync.v1+json";

bool validSession(const Session& session) {
  const auto now = time(nullptr);
  if (now <= 0 || session.expiresAtMs / 1000 <= static_cast<uint64_t>(now)) return false;
  const char* hosts[] = {session.allowedHost.c_str()};
  if (session.allowedHost.empty() || session.baseUrl != "https://" + session.allowedHost ||
      !UrlUtils::isHttpsHostAllowed(session.baseUrl, hosts, 1) || session.bearer.size() < 32 ||
      session.bearer.size() > 128 || session.deviceId.empty() || session.accountId.empty() ||
      session.accountId.size() > 64)
    return false;
  for (const char c : session.bearer) {
    if (!(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'z') && !(c >= 'A' && c <= 'Z') && c != '-' && c != '_')
      return false;
  }
  return true;
}

bool validFileId(std::string_view id) {
  return !id.empty() && id.size() <= 64 &&
         id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-") ==
             std::string_view::npos;
}

bool validPluginToken(const std::string_view value, const size_t maximum, const std::string_view extra) {
  if (value.empty() || value.size() > maximum) return false;
  for (const char c : value)
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
          extra.find(c) != std::string_view::npos))
      return false;
  return true;
}

bool validPluginDigest(const std::string_view digest) {
  return digest.size() == 64 && digest.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
struct ResponseHeaders {
  const char* mediaType;
  std::string* authorization = nullptr;
  bool authorizationSeen = false;
  bool validContentType = false;
  bool seen = false;
  static esp_err_t handle(esp_http_client_event_t* event) {
    if (event->event_id != HTTP_EVENT_ON_HEADER || !event->header_key || !event->header_value) return ESP_OK;
    auto& headers = *static_cast<ResponseHeaders*>(event->user_data);
    if (strcasecmp(event->header_key, "Content-Type") == 0) {
      headers.validContentType = !headers.seen && std::strcmp(event->header_value, headers.mediaType) == 0;
      headers.seen = true;
    }
    if (headers.authorization && strcasecmp(event->header_key, "Authorization") == 0) {
      if (headers.authorizationSeen || std::strlen(event->header_value) > 135) return ESP_FAIL;
      headers.authorizationSeen = true;
      *headers.authorization = event->header_value;
    }
    return ESP_OK;
  }
};

bool request(esp_http_client_method_t method, const std::string& origin, std::string_view route, const char* mediaType,
             const std::string& bearer, unsigned status, size_t limit, size_t bodyBytes,
             const SyncV1Outbox::ReadBody& readBody, const SyncV1Outbox::WriteResponse& receive, const bool* cancel,
             std::string* authorization = nullptr, const char* sendType = nullptr, const char* sha256 = nullptr) {
  if (cancel && *cancel) return false;
  const std::string url = origin + std::string(route);
  ResponseHeaders headers{mediaType, authorization};
  esp_http_client_config_t config{};
  config.url = url.c_str();
  config.method = method;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.disable_auto_redirect = true;
  config.timeout_ms = 15000;
  config.event_handler = ResponseHeaders::handle;
  config.user_data = &headers;
  const auto client = esp_http_client_init(&config);
  if (!client) return false;
  const auto stream = [&] {
    if (esp_http_client_set_header(client, "Origin", origin.c_str()) != ESP_OK ||
        (!bearer.empty() && esp_http_client_set_header(client, "Authorization", bearer.c_str()) != ESP_OK) ||
        ((method == HTTP_METHOD_POST || method == HTTP_METHOD_PUT) &&
         esp_http_client_set_header(client, "Content-Type", sendType ? sendType : mediaType) != ESP_OK) ||
        (sha256 && esp_http_client_set_header(client, "X-Nooir-Sha256", sha256) != ESP_OK) ||
        esp_http_client_set_header(client, "Accept", mediaType) != ESP_OK ||
        esp_http_client_open(client, static_cast<int>(bodyBytes)) != ESP_OK)
      return false;
    constexpr size_t kChunkBytes = 1024;
    auto chunk = std::unique_ptr<uint8_t[]>(new (std::nothrow) uint8_t[kChunkBytes]);
    if (!chunk) return false;
    while (bodyBytes) {
      if (cancel && *cancel) return false;
      const size_t count = std::min(bodyBytes, kChunkBytes);
      if (!readBody(chunk.get(), count)) return false;
      size_t offset = 0;
      while (offset < count) {
        const auto sent =
            esp_http_client_write(client, reinterpret_cast<const char*>(chunk.get() + offset), count - offset);
        if (sent <= 0 || static_cast<size_t>(sent) > count - offset) return false;
        offset += sent;
      }
      bodyBytes -= count;
    }
    const auto length = esp_http_client_fetch_headers(client);
    if (length < 0 || length > static_cast<int64_t>(limit) ||
        esp_http_client_get_status_code(client) != static_cast<int>(status) || !headers.validContentType)
      return false;
    size_t received = 0;
    while (!(cancel && *cancel)) {
      const int count = esp_http_client_read(client, reinterpret_cast<char*>(chunk.get()), kChunkBytes);
      if (count < 0) return false;
      if (!count) return esp_http_client_is_complete_data_received(client);
      if (static_cast<size_t>(count) > limit - received || !receive(chunk.get(), count)) return false;
      received += count;
    }
    return false;
  };
  const bool transferred = stream();
  esp_http_client_cleanup(client);
  return transferred;
}
#endif
}  // namespace

bool postPairing(std::string_view origin, const char* allowedHost, std::string_view path, std::string_view body,
                 unsigned expectedStatus, std::string& response, std::string& authorization) {
  response.clear();
  authorization.clear();
  if (!allowedHost || origin != "https://" + std::string(allowedHost) || body.empty() || body.size() > 4096 ||
      !((path == FolioNooirSyncV1::Route::kPairChallenges && expectedStatus == 200) ||
        (path == FolioNooirSyncV1::Route::kPairSessions && expectedStatus == 201)))
    return false;
  const char* hosts[] = {allowedHost};
  if (!UrlUtils::isHttpsHostAllowed(std::string(origin), hosts, 1)) return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  const auto bytes = body.size();
  return request(
      HTTP_METHOD_POST, std::string(origin), path, "application/json", "", expectedStatus, 4096, bytes,
      [&](uint8_t* dst, size_t count) {
        if (count > body.size()) return false;
        std::memcpy(dst, body.data(), count);
        body.remove_prefix(count);
        return true;
      },
      [&](const uint8_t* data, size_t count) {
        response.append(reinterpret_cast<const char*>(data), count);
        return true;
      },
      nullptr, &authorization);
#else
  return false;
#endif
}

bool fetchFile(const Session& session, std::string_view fileId, const SyncV1Outbox::WriteResponse& receive,
               const bool* cancel) {
  if (!validSession(session) || !session.mayReadFiles || !receive || !validFileId(fileId)) return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  const auto route = std::string(FolioNooirSyncV1::Route::kFiles) + "?id=" + std::string(fileId);
  return request(HTTP_METHOD_GET, session.baseUrl, route, "application/octet-stream", "Bearer " + session.bearer, 200,
                 UINT32_MAX, 0, {}, receive, cancel);
#else
  (void)cancel;
  return false;
#endif
}

bool fetchSnapshot(const Session& session, uint64_t cursor, const SyncV1Outbox::WriteResponse& receive,
                   const bool* cancel) {
  if (!validSession(session) || !session.mayPull || !receive) return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  const auto route =
      std::string(FolioNooirSyncV1::Route::kSyncSnapshot) + "?cursor=" + std::to_string(cursor) + "&limit=1";
  return request(HTTP_METHOD_GET, session.baseUrl, route, kMediaType, "Bearer " + session.bearer, 200, 10 * 1024, 0, {},
                 receive, cancel);
#else
  (void)cursor;
  (void)cancel;
  return false;
#endif
}

bool putFile(const Session& session, std::string_view fileId, size_t bytes, std::string_view sha256,
             const SyncV1Outbox::ReadBody& read, const bool* cancel) {
  if (!validSession(session) || !session.mayWriteFiles || !validFileId(fileId) || !read || !bytes ||
      bytes > static_cast<size_t>(std::numeric_limits<int>::max()) || sha256.size() != 64 ||
      sha256.find_first_not_of("0123456789abcdef") != std::string_view::npos)
    return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  const auto route = std::string(FolioNooirSyncV1::Route::kFiles) + "?id=" + std::string(fileId);
  const std::string digest(sha256);
  std::string response;
  if (!request(
          HTTP_METHOD_PUT, session.baseUrl, route, kMediaType, "Bearer " + session.bearer, 200, 1024, bytes, read,
          [&](const uint8_t* data, size_t len) {
            response.append(reinterpret_cast<const char*>(data), len);
            return true;
          },
          cancel, nullptr, "application/octet-stream", digest.c_str()))
    return false;
  JsonDocument ack;
  return !deserializeJson(ack, response, DeserializationOption::NestingLimit(3)) && ack.size() == 4 &&
         ack["schema"] == "nooir.files.ack.v1" && ack["id"] == std::string(fileId) &&
         ack["bytes"] == std::to_string(bytes) && ack["sha256"] == digest;
#else
  (void)cancel;
  return false;
#endif
}

SyncV1Outbox::Result sendChanges(const Session& session, const SyncV1Outbox::Journal& journal, const bool* cancel) {
  if (!validSession(session) || !session.mayPush) return SyncV1Outbox::Result::Invalid;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  const auto audience = session.baseUrl + "/" + session.accountId;
  return journal.exchange({session.deviceId, audience}, [&](size_t bytes, const auto& read, const auto& receive) {
    return request(HTTP_METHOD_POST, session.baseUrl, FolioNooirSyncV1::Route::kSyncChanges, kMediaType,
                   "Bearer " + session.bearer, 200, SyncV1Outbox::kMaxResponseBytes, bytes, read, receive, cancel);
  });
#else
  (void)journal;
  (void)cancel;
  return SyncV1Outbox::Result::NetworkError;
#endif
}

bool fetchPendingFileGrants(
    const Session& session, const uint64_t nowMs,
    std::array<SyncV1RemoteContract::FileGrant, SyncV1RemoteContract::kMaxPendingFileGrants>& grants, size_t& count,
    const bool* cancel) {
  count = 0;
  grants = {};
  if (!validSession(session) || !session.mayReceiveFileGrants || (!session.mayReadFiles && !session.mayWriteFiles))
    return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  constexpr char mediaType[] = "application/vnd.nooir.file-grants.v1+json";
  std::string response;
  if (!request(
          HTTP_METHOD_GET, session.baseUrl, FolioNooirSyncV1::Route::kPendingFileGrants, mediaType,
          "Bearer " + session.bearer, 200, 8192, 0, {},
          [&](const uint8_t* data, const size_t size) {
            response.append(reinterpret_cast<const char*>(data), size);
            return true;
          },
          cancel))
    return false;
  return SyncV1RemoteContract::parseFileGrantQueue(response, nowMs, session.deviceId, session.mayReadFiles,
                                                   session.mayWriteFiles, grants, count);
#else
  (void)nowMs;
  (void)cancel;
  return false;
#endif
}

bool acknowledgeFileGrant(const Session& session, const std::string_view grantId, const std::string_view result,
                          const std::string_view resultCode, const bool* cancel) {
  if (!validSession(session) || !session.mayReceiveFileGrants || (!session.mayReadFiles && !session.mayWriteFiles) ||
      !SyncV1RemoteContract::validGrantId(grantId) || !SyncV1RemoteContract::validFileGrantResult(result) ||
      resultCode.size() > 32)
    return false;
  for (const char c : resultCode)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  constexpr char mediaType[] = "application/vnd.nooir.file-grants.v1+json";
  JsonDocument document;
  document["grantId"] = std::string(grantId);
  document["result"] = std::string(result);
  document["resultCode"] = std::string(resultCode);
  document["schema"] = "nooir.file-grant-ack.v1";
  std::string body;
  if (serializeJson(document, body) == 0 || body.size() > 512) return false;
  const std::string route = std::string(FolioNooirSyncV1::Route::kFileGrantAck) + std::string(grantId) + "/ack";
  size_t offset = 0;
  std::string response;
  return request(
             HTTP_METHOD_POST, session.baseUrl, route, mediaType, "Bearer " + session.bearer, 200, 1024, body.size(),
             [&](uint8_t* destination, const size_t size) {
               if (size > body.size() - offset) return false;
               std::memcpy(destination, body.data() + offset, size);
               offset += size;
               return true;
             },
             [&](const uint8_t* data, const size_t size) {
               response.append(reinterpret_cast<const char*>(data), size);
               return true;
             },
             cancel, nullptr, mediaType) &&
         SyncV1RemoteContract::validGrantAcknowledgement(response, grantId);
#else
  (void)cancel;
  return false;
#endif
}

bool fetchPendingPluginActions(
    const Session& session, const uint64_t nowMs,
    std::array<SyncV1RemoteContract::PluginAction, SyncV1RemoteContract::kMaxPendingPluginActions>& actions,
    size_t& count, const bool* cancel) {
  count = 0;
  actions = {};
  if (!validSession(session) || !session.mayManagePlugins || !nowMs) return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  constexpr char mediaType[] = "application/vnd.nooir.plugin-actions.v1+json";
  std::string response;
  if (!request(
          HTTP_METHOD_GET, session.baseUrl, FolioNooirSyncV1::Route::kPendingPluginActions, mediaType,
          "Bearer " + session.bearer, 200, 8192, 0, {},
          [&](const uint8_t* data, const size_t size) {
            response.append(reinterpret_cast<const char*>(data), size);
            return true;
          },
          cancel))
    return false;
  return SyncV1RemoteContract::parsePluginActionQueue(response, nowMs, session.deviceId, true, actions, count);
#else
  (void)cancel;
  return false;
#endif
}

bool fetchPluginPermission(const Session& session, const std::string_view pluginId, const std::string_view version,
                           const std::string_view catalogSha256, const uint32_t declaredCapabilities,
                           SyncV1RemoteContract::PluginPermission& permission, const bool* cancel) {
  permission = {};
  if (!validSession(session) || !session.mayManagePlugins || !validPluginToken(pluginId, 24, "_-") ||
      !validPluginToken(version, 20, ".-_+") || !validPluginDigest(catalogSha256))
    return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  constexpr char mediaType[] = "application/vnd.nooir.plugin-permission.v1+json";
  // '+' in a semantic version must be escaped so URLSearchParams does not
  // convert it into a space. The remaining accepted bytes are URI-safe.
  std::string encodedVersion;
  for (const char c : version) {
    if (c == '+')
      encodedVersion += "%2B";
    else
      encodedVersion += c;
  }
  const std::string route = std::string(FolioNooirSyncV1::Route::kPluginPermissions) +
                            "?pluginId=" + std::string(pluginId) + "&version=" + encodedVersion +
                            "&catalogSha256=" + std::string(catalogSha256);
  std::string response;
  if (!request(
          HTTP_METHOD_GET, session.baseUrl, route, mediaType, "Bearer " + session.bearer, 200, 1024, 0, {},
          [&](const uint8_t* data, const size_t size) {
            response.append(reinterpret_cast<const char*>(data), size);
            return true;
          },
          cancel))
    return false;
  return SyncV1RemoteContract::parsePluginPermission(response, session.deviceId, pluginId, version, catalogSha256,
                                                     declaredCapabilities, permission);
#else
  (void)cancel;
  (void)declaredCapabilities;
  return false;
#endif
}

bool acknowledgePluginAction(const Session& session, const std::string_view actionId, const std::string_view result,
                             const std::string_view resultCode, const bool* cancel) {
  if (!validSession(session) || !session.mayManagePlugins || !SyncV1RemoteContract::validGrantId(actionId) ||
      !SyncV1RemoteContract::validFileGrantResult(result) || resultCode.empty() || resultCode.size() > 32)
    return false;
  for (const char c : resultCode)
    if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-')) return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  constexpr char mediaType[] = "application/vnd.nooir.plugin-actions.v1+json";
  JsonDocument document;
  document["actionId"] = std::string(actionId);
  document["deviceId"] = session.deviceId;
  document["result"] = std::string(result);
  document["resultCode"] = std::string(resultCode);
  document["schema"] = "nooir.plugin-action-ack.v1";
  std::string body;
  if (serializeJson(document, body) == 0 || body.size() > 512) return false;
  const std::string route = std::string(FolioNooirSyncV1::Route::kPluginActionAck) + std::string(actionId) + "/ack";
  size_t offset = 0;
  std::string response;
  return request(
             HTTP_METHOD_POST, session.baseUrl, route, mediaType, "Bearer " + session.bearer, 200, 1024, body.size(),
             [&](uint8_t* destination, const size_t size) {
               if (size > body.size() - offset) return false;
               std::memcpy(destination, body.data() + offset, size);
               offset += size;
               return true;
             },
             [&](const uint8_t* data, const size_t size) {
               response.append(reinterpret_cast<const char*>(data), size);
               return true;
             },
             cancel, nullptr, mediaType) &&
         SyncV1RemoteContract::validPluginActionAcknowledgement(response, actionId);
#else
  (void)cancel;
  return false;
#endif
}
}  // namespace SyncV1Https
