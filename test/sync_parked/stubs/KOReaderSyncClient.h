#pragma once

#include <cstdint>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <ArduinoJson.h>

// Just the progress shapes SyncParked stores and returns.
struct KOReaderRichPosition {
  uint32_t pctQ = 0;
  uint16_t spineIndex = 0;
  uint16_t pageNumber = 0;
  uint16_t totalPages = 1;
  std::optional<uint16_t> paragraphIndex;
  std::string xpath;
};

struct KOReaderProgress {
  std::string document;
  std::string progress;
  float percentage = 0;
  std::string device;
  std::string deviceId;
  int64_t timestamp = 0;
  std::optional<KOReaderRichPosition> position;
};

struct KOReaderProgressChange {
  static constexpr size_t MAX_ALIASES = 8;
  std::string document;
  std::string aliases[MAX_ALIASES];
  uint8_t aliasCount = 0;
  float percentage = 0;
  std::string progress;
  std::optional<KOReaderRichPosition> position;
  std::string device;
  int64_t timestamp = 0;
};

struct KOReaderRichPositionView {
  uint32_t pctQ = 0;
  uint16_t spineIndex = 0;
  uint16_t pageNumber = 0;
  uint16_t totalPages = 1;
  std::optional<uint16_t> paragraphIndex;
  std::string_view xpath;
};

struct KOReaderProgressChangeView {
  static constexpr size_t MAX_ALIASES = KOReaderProgressChange::MAX_ALIASES;
  std::string_view document;
  std::array<std::string_view, MAX_ALIASES> aliases{};
  uint8_t aliasCount = 0;
  float percentage = 0;
  std::string_view progress;
  std::optional<KOReaderRichPositionView> position;
  std::string_view device;
  int64_t timestamp = 0;
};

struct KOReaderProgressChangesPage {
  uint32_t cursor = 0;
  bool more = false;
  uint8_t count = 0;
};

struct KOReaderRejectedSession {
  std::string id;
  std::string reason;
};

using KOReaderProgressChangeVisitor = bool (*)(const KOReaderProgressChangeView&, void* context);

class KOReaderSyncClient {
 public:
  enum Error {
    OK = 0,
    NO_CREDENTIALS,
    NETWORK_ERROR,
    AUTH_FAILED,
    SERVER_ERROR,
    JSON_ERROR,
    NOT_FOUND,
    LOW_MEMORY,
    USER_EXISTS,
    UNSUPPORTED,
    CANCELLED,
    ACCOUNT_MISMATCH,
  };

  inline static Error testError = OK;
  inline static uint32_t testCursor = 0;
  inline static bool testMore = false;
  inline static uint32_t lastSince = 0;
  inline static std::vector<KOReaderProgressChangeView> testChanges;
  inline static bool ackAllSessions = true;
  inline static bool ackFirstSession = false;
  inline static std::vector<std::string> sessionAckIds;
  inline static std::string lastSessionBody;
  inline static Error sessionUploadError = OK;

  static std::vector<std::string> sessionIdsFromBody(const std::string& body) {
    static constexpr std::string_view marker = "\"session_id\":\"";
    std::vector<std::string> ids;
    size_t position = 0;
    while ((position = body.find(marker, position)) != std::string::npos) {
      position += marker.size();
      const size_t end = body.find('"', position);
      if (end == std::string::npos || end - position > 64) break;
      ids.emplace_back(body, position, end - position);
      position = end + 1;
    }
    return ids;
  }

  static std::string getDeviceId() { return "nooir-host-test"; }

  static Error putReadingSessions(const std::string& body, std::vector<std::string>& acknowledged,
                                  std::vector<KOReaderRejectedSession>& rejected) {
    lastSessionBody = body;
    acknowledged.clear();
    rejected.clear();
    if (sessionUploadError != OK) return sessionUploadError;
    const auto sentIds = sessionIdsFromBody(body);
    if (!ackAllSessions) {
      if (ackFirstSession) {
        if (!sentIds.empty()) acknowledged.push_back(sentIds.front());
      } else {
        acknowledged = sessionAckIds;
      }
      return OK;
    }
    acknowledged = sentIds;
    return OK;
  }

  static Error getProgressChanges(const uint32_t since, KOReaderProgressChangeVisitor visitor, void* context,
                                  KOReaderProgressChangesPage& outPage) {
    lastSince = since;
    if (testError != OK) return testError;
    for (const auto& change : testChanges)
      if (!visitor(change, context)) return CANCELLED;
    outPage = {testCursor, testMore, static_cast<uint8_t>(testChanges.size())};
    return OK;
  }
};
