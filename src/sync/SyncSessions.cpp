#include "SyncSessions.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <ClockWeatherSyncService.h>
#include <HalClock.h>
#include <KOReaderCredentialStore.h>
#include <Logging.h>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <esp_system.h>
#endif

#include <algorithm>
#include <cctype>
#include <ctime>
#include <string>
#include <utility>
#include <vector>

#include "KOReaderDocumentId.h"
#include "SyncFiles.h"

namespace SyncSessions {
namespace {
constexpr uint8_t VERSION = 1;
constexpr size_t MAX_URL_LENGTH = 512;
constexpr size_t MAX_USERNAME_LENGTH = 64;
constexpr int64_t MIN_EPOCH = 100000;
constexpr uint32_t MAX_SESSION_SECONDS = 7 * 24 * 60 * 60;

struct Session {
  std::string id;
  std::string document;
  int64_t startedAt = 0;
  int64_t endedAt = 0;
  uint32_t seconds = 0;
  int16_t utcOffsetMinutes = 0;
};

bool isDocumentId(const std::string& value) {
  if (value.size() != 32) return false;
  for (const char ch : value)
    if (!((ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'))) return false;
  return true;
}

bool validSessionId(const std::string& value) {
  if (value.empty() || value.size() > 64) return false;
  for (const char ch : value)
    if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_' ||
          ch == '-'))
      return false;
  return true;
}

bool validSession(const Session& session) {
  if (!validSessionId(session.id) || !isDocumentId(session.document) || session.startedAt < MIN_EPOCH ||
      session.endedAt < session.startedAt || session.seconds < 10 || session.seconds > MAX_SESSION_SECONDS ||
      session.utcOffsetMinutes < -840 || session.utcOffsetMinutes > 840)
    return false;
  const int64_t span = session.endedAt - session.startedAt;
  return span >= session.seconds && span <= MAX_SESSION_SECONDS;
}

bool currentAccount(std::string& baseUrl, std::string& username) {
  baseUrl = KOREADER_STORE.getBaseUrl();
  username = KOREADER_STORE.getUsername();
  return !baseUrl.empty() && baseUrl.size() <= MAX_URL_LENGTH && !username.empty() &&
         username.size() <= MAX_USERNAME_LENGTH;
}

bool readSession(SyncFiles::Reader& reader, Session& session) {
  return reader.string16(session.id, 64) && reader.string16(session.document, 32) && reader.pod(session.startedAt) &&
         reader.pod(session.endedAt) && reader.pod(session.seconds) && reader.pod(session.utcOffsetMinutes) &&
         validSession(session);
}

bool writeSession(SyncFiles::Writer& writer, const Session& session) {
  return writer.string16(session.id) && writer.string16(session.document) && writer.pod(session.startedAt) &&
         writer.pod(session.endedAt) && writer.pod(session.seconds) && writer.pod(session.utcOffsetMinutes);
}

enum class LoadResult : uint8_t { OK, ACCOUNT_MISMATCH, INVALID };

LoadResult load(std::vector<Session>& sessions, const std::string& baseUrl, const std::string& username) {
  sessions.clear();
  SyncFiles::Reader reader(PATH);
  bool missing = false;
  const auto source = reader.open(&missing);
  if (source == SyncFiles::Reader::Source::None) {
    if (missing) return LoadResult::OK;
    LOG_ERR("SYNC", "Session outbox is unreadable; preserving it and refusing new writes");
    return LoadResult::INVALID;
  }

  uint8_t version = 0;
  std::string storedUrl;
  std::string storedUsername;
  uint8_t count = 0;
  if (!reader.pod(version) || version != VERSION || !reader.string16(storedUrl, MAX_URL_LENGTH) ||
      !reader.string16(storedUsername, MAX_USERNAME_LENGTH) || !reader.pod(count) || count > MAX_PENDING) {
    reader.close();
    LOG_ERR("SYNC", "Session outbox header is invalid; preserving it");
    return LoadResult::INVALID;
  }
  if ((storedUrl != baseUrl || storedUsername != username) && count > 0) {
    reader.close();
    LOG_INF("SYNC", "Session outbox belongs to another account; keeping it queued");
    return LoadResult::ACCOUNT_MISMATCH;
  }

  sessions.reserve(count);
  for (uint8_t i = 0; i < count; ++i) {
    Session session;
    if (!readSession(reader, session)) {
      reader.close();
      sessions.clear();
      LOG_ERR("SYNC", "Session outbox record is invalid; preserving it");
      return LoadResult::INVALID;
    }
    sessions.push_back(std::move(session));
  }
  const bool complete = reader.atEnd();
  reader.close();
  if (!complete) {
    sessions.clear();
    LOG_ERR("SYNC", "Session outbox has an invalid tail; preserving it");
    return LoadResult::INVALID;
  }
  return LoadResult::OK;
}

bool save(const std::vector<Session>& sessions, const std::string& baseUrl, const std::string& username) {
  if (sessions.size() > MAX_PENDING) return false;
  SyncFiles::Writer writer(PATH);
  const uint8_t count = static_cast<uint8_t>(sessions.size());
  if (!writer.open() || !writer.pod(VERSION) || !writer.string16(baseUrl) || !writer.string16(username) ||
      !writer.pod(count))
    return false;
  for (const auto& session : sessions)
    if (!validSession(session) || !writeSession(writer, session)) return false;
  return writer.commit();
}

bool currentOffset(int16_t& offsetMinutes) {
  const int32_t seconds = ClockWeatherSyncService::locationOffsetSeconds();
  if (seconds < -43200 || seconds > 50400) return false;
  offsetMinutes = static_cast<int16_t>(seconds / 60);
  return true;
}

bool isPageBasedDocument(const std::string& path) {
  const size_t dot = path.rfind('.');
  if (dot == std::string::npos) return false;
  std::string extension = path.substr(dot);
  std::transform(extension.begin(), extension.end(), extension.begin(), [](const unsigned char ch) {
    return static_cast<char>(std::tolower(ch));
  });
  return extension == ".xtc" || extension == ".xtch";
}

std::string newSessionId(const std::vector<Session>& existing) {
  // `HEX` is an ESP32 Arduino Print format macro.
  static constexpr char kHexDigits[] = "0123456789abcdef";
  for (uint8_t attempt = 0; attempt < 4; ++attempt) {
    uint8_t bytes[16]{};
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
    esp_fill_random(bytes, sizeof(bytes));
#else
    static uint32_t sequence = 0;
    uint32_t state = 0x53455353u + ++sequence + millis();
    for (auto& byte : bytes) {
      state ^= state << 13;
      state ^= state >> 17;
      state ^= state << 5;
      byte = static_cast<uint8_t>(state);
    }
#endif
    std::string id(32, '0');
    for (size_t i = 0; i < sizeof(bytes); ++i) {
      id[i * 2] = kHexDigits[bytes[i] >> 4];
      id[i * 2 + 1] = kHexDigits[bytes[i] & 0x0f];
    }
    const bool duplicate = std::any_of(existing.begin(), existing.end(), [&](const Session& session) {
      return session.id == id;
    });
    if (!duplicate) return id;
  }
  return {};
}

void removeAcknowledged(std::vector<Session>& sessions, const std::vector<std::string>& acknowledged,
                        size_t& removed) {
  removed = 0;
  sessions.erase(std::remove_if(sessions.begin(), sessions.end(), [&](const Session& session) {
                   const bool found = std::find(acknowledged.begin(), acknowledged.end(), session.id) !=
                                      acknowledged.end();
                   if (found) ++removed;
                   return found;
                 }),
                 sessions.end());
}
}  // namespace

bool recordBookSession(const std::string& path, const uint32_t seconds) {
  if (!KOREADER_STORE.getSyncStats() || !KOREADER_STORE.usesCrossPointSyncServer()) return true;
  if (!KOREADER_STORE.hasCredentials()) return true;
  if (seconds < 10 || seconds > MAX_SESSION_SECONDS) return true;
  if (!halClock.hasUsableTime()) return true;
  const int64_t endedAt = static_cast<int64_t>(time(nullptr));
  if (endedAt < MIN_EPOCH) return true;
  const int64_t startedAt = endedAt - seconds;

  const std::string document =
      !isPageBasedDocument(path) && KOREADER_STORE.getMatchMethod() == DocumentMatchMethod::FILENAME
          ? KOReaderDocumentId::calculateFromFilename(path)
          : KOReaderDocumentId::calculate(path);
  if (!isDocumentId(document)) {
    LOG_ERR("SYNC", "Could not identify book for measured session");
    return false;
  }

  std::string baseUrl;
  std::string username;
  if (!currentAccount(baseUrl, username)) return false;
  std::vector<Session> sessions;
  const LoadResult loaded = load(sessions, baseUrl, username);
  if (loaded != LoadResult::OK) return false;
  if (sessions.size() >= MAX_PENDING) {
    LOG_ERR("SYNC", "Session outbox full (%u); aggregate stats remain available", static_cast<unsigned>(MAX_PENDING));
    return false;
  }

  Session session;
  session.id = newSessionId(sessions);
  if (session.id.empty()) return false;
  session.document = document;
  session.startedAt = startedAt;
  session.endedAt = endedAt;
  session.seconds = seconds;
  if (!currentOffset(session.utcOffsetMinutes)) return true;
  if (!validSession(session)) return true;
  sessions.push_back(std::move(session));
  const bool saved = save(sessions, baseUrl, username);
  if (!saved) LOG_ERR("SYNC", "Cannot persist measured session outbox");
  return saved;
}

KOReaderSyncClient::Error uploadPending() {
  if (!KOREADER_STORE.getSyncStats()) return KOReaderSyncClient::OK;
  if (!KOREADER_STORE.usesCrossPointSyncServer()) return KOReaderSyncClient::UNSUPPORTED;
  if (!KOREADER_STORE.hasCredentials()) return KOReaderSyncClient::NO_CREDENTIALS;
  std::string baseUrl;
  std::string username;
  if (!currentAccount(baseUrl, username)) return KOReaderSyncClient::NO_CREDENTIALS;

  std::vector<Session> sessions;
  const LoadResult loaded = load(sessions, baseUrl, username);
  if (loaded == LoadResult::ACCOUNT_MISMATCH) return KOReaderSyncClient::ACCOUNT_MISMATCH;
  if (loaded != LoadResult::OK) return KOReaderSyncClient::JSON_ERROR;
  while (!sessions.empty()) {
    const size_t batchCount = std::min(sessions.size(), MAX_BATCH);
    JsonDocument payload;
    payload["device_id"] = KOReaderSyncClient::getDeviceId();
    JsonArray items = payload["items"].to<JsonArray>();
    for (size_t i = 0; i < batchCount; ++i) {
      const auto& session = sessions[i];
      JsonObject item = items.add<JsonObject>();
      item["session_id"] = session.id;
      item["document"] = session.document;
      item["started_at"] = session.startedAt;
      item["ended_at"] = session.endedAt;
      item["seconds"] = session.seconds;
      item["utc_offset_minutes"] = session.utcOffsetMinutes;
    }
    std::string body;
    const size_t bodySize = measureJson(payload);
    if (!bodySize || bodySize > 4096) return KOReaderSyncClient::JSON_ERROR;
    body.reserve(bodySize);
    serializeJson(payload, body);

    std::vector<std::string> acknowledged;
    std::vector<KOReaderRejectedSession> rejected;
    const auto result = KOReaderSyncClient::putReadingSessions(body, acknowledged, rejected);
    if (result != KOReaderSyncClient::OK) return result;
    std::vector<std::string> batchAcknowledged;
    batchAcknowledged.reserve(batchCount);
    for (size_t i = 0; i < batchCount; ++i) {
      if (std::find(acknowledged.begin(), acknowledged.end(), sessions[i].id) != acknowledged.end())
        batchAcknowledged.push_back(sessions[i].id);
    }
    size_t removed = 0;
    removeAcknowledged(sessions, batchAcknowledged, removed);
    if (removed && !save(sessions, baseUrl, username)) {
      // A retry is safe because the stable IDs make the server operation
      // idempotent. Keep reporting failure until the local clear is durable.
      LOG_ERR("SYNC", "Server acknowledged sessions but the outbox clear failed");
      return KOReaderSyncClient::SERVER_ERROR;
    }
    for (const auto& refusal : rejected) {
      if (std::find(batchAcknowledged.begin(), batchAcknowledged.end(), refusal.id) != batchAcknowledged.end())
        LOG_ERR("SYNC", "Server refused measured session id=%s reason=%s; acknowledged for safe queue removal",
                refusal.id.c_str(), refusal.reason.c_str());
    }
    if (removed != batchCount) {
      LOG_ERR("SYNC", "Session batch acknowledged %u of %u IDs; retaining the rest", static_cast<unsigned>(removed),
              static_cast<unsigned>(batchCount));
      return KOReaderSyncClient::SERVER_ERROR;
    }
  }
  return KOReaderSyncClient::OK;
}

size_t pendingCount() {
  std::string baseUrl;
  std::string username;
  if (!currentAccount(baseUrl, username)) return 0;
  std::vector<Session> sessions;
  if (load(sessions, baseUrl, username) != LoadResult::OK) return 0;
  return sessions.size();
}
}  // namespace SyncSessions
