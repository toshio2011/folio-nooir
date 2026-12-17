#include "SyncV1Https.h"

#include "util/UrlUtils.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <strings.h>

#include <algorithm>
#include <cstring>
#include <memory>
#include <new>
#endif

namespace SyncV1Https {
namespace {
[[maybe_unused]] constexpr char kMediaType[] = "application/vnd.nooir.sync.v1+json";

bool validSession(const Session& session) {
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

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
struct ResponseHeaders {
  bool validContentType = false;
  bool seen = false;
  static esp_err_t handle(esp_http_client_event_t* event) {
    if (event->event_id == HTTP_EVENT_ON_HEADER && strcasecmp(event->header_key, "Content-Type") == 0) {
      auto& headers = *static_cast<ResponseHeaders*>(event->user_data);
      headers.validContentType = !headers.seen && std::strcmp(event->header_value, kMediaType) == 0;
      headers.seen = true;
    }
    return ESP_OK;
  }
};

bool post(const Session& session, size_t bodyBytes, const SyncV1Outbox::ReadBody& readBody,
          const SyncV1Outbox::WriteResponse& receive, const bool* cancel) {
  if (cancel && *cancel) return false;
  const std::string url = session.baseUrl + FolioNooirSyncV1::Route::kSyncChanges;
  const auto bearer = "Bearer " + session.bearer;
  ResponseHeaders headers;
  esp_http_client_config_t config{};
  config.url = url.c_str();
  config.method = HTTP_METHOD_POST;
  config.crt_bundle_attach = esp_crt_bundle_attach;
  config.disable_auto_redirect = true;
  config.timeout_ms = 15000;
  config.event_handler = ResponseHeaders::handle;
  config.user_data = &headers;
  const auto client = esp_http_client_init(&config);
  if (!client) return false;
  const auto stream = [&] {
    if (esp_http_client_set_header(client, "Authorization", bearer.c_str()) != ESP_OK ||
        esp_http_client_set_header(client, "Content-Type", kMediaType) != ESP_OK ||
        esp_http_client_set_header(client, "Accept", kMediaType) != ESP_OK ||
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
    if (length < 0 || length > static_cast<int64_t>(SyncV1Outbox::kMaxResponseBytes) ||
        esp_http_client_get_status_code(client) != 200 || !headers.validContentType)
      return false;
    while (!(cancel && *cancel)) {
      const int count = esp_http_client_read(client, reinterpret_cast<char*>(chunk.get()), kChunkBytes);
      if (count < 0) return false;
      if (!count) return esp_http_client_is_complete_data_received(client);
      if (!receive(chunk.get(), count)) return false;
    }
    return false;
  };
  const bool transferred = stream();
  esp_http_client_cleanup(client);
  return transferred;
}
#endif
}  // namespace

SyncV1Outbox::Result sendChanges(const Session& session, const SyncV1Outbox::Journal& journal, const bool* cancel) {
  if (!validSession(session)) return SyncV1Outbox::Result::Invalid;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  const auto audience = session.baseUrl + "/" + session.accountId;
  return journal.exchange({session.deviceId, audience}, [&](size_t bytes, const auto& read, const auto& receive) {
    return post(session, bytes, read, receive, cancel);
  });
#else
  (void)journal;
  (void)cancel;
  return SyncV1Outbox::Result::NetworkError;
#endif
}
}  // namespace SyncV1Https
