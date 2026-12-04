#include "SyncStatistics.h"

#include <ArduinoJson.h>
#include <HalClock.h>
#include <KOReaderCredentialStore.h>
#include <ReadingStatsStore.h>
#include <base64.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

#include "util/StatisticsDate.h"

namespace SyncStatistics {
namespace {
constexpr size_t HISTORY_DAYS = 730;
constexpr size_t HISTORY_BYTES = 92;
const int64_t EPOCH_DAY = StatisticsDate::ordinal(20000101);

void appendSaturated(JsonArray array, const uint32_t value) {
  array.add(value);
}

uint32_t saturatedAdd(const uint32_t a, const uint32_t b) {
  return a > UINT32_MAX - b ? UINT32_MAX : a + b;
}

int64_t anchorOrdinal(const std::vector<ReadingDayStat>& days) {
  int64_t latest = StatisticsDate::ordinal(halClock.getDateKey());
  for (const auto& day : days) {
    const int64_t ordinal = StatisticsDate::ordinal(day.dateKey);
    if (ordinal > latest) latest = ordinal;
  }
  return latest;
}
}  // namespace

KOReaderSyncClient::Error uploadGlobalSnapshot() {
  if (!KOREADER_STORE.getSyncStats()) return KOReaderSyncClient::OK;
  if (!KOREADER_STORE.usesCrossPointSyncServer()) return KOReaderSyncClient::UNSUPPORTED;
  if (!KOREADER_STORE.hasCredentials()) return KOReaderSyncClient::NO_CREDENTIALS;

  const auto& days = READING_STATS.getDays();
  const int64_t anchor = anchorOrdinal(days);
  const int64_t anchorDay = anchor >= 0 ? std::max<int64_t>(0, anchor - EPOCH_DAY) : 0;
  std::array<uint8_t, HISTORY_BYTES> history{};
  std::array<uint32_t, 7> weekSeconds{};
  for (const auto& day : days) {
    const int64_t ordinal = StatisticsDate::ordinal(day.dateKey);
    const int64_t offset = anchor - ordinal;
    if (ordinal >= 0 && offset >= 0 && offset < static_cast<int64_t>(HISTORY_DAYS))
      history[static_cast<size_t>(offset) / 8] |= static_cast<uint8_t>(1u << (offset % 8));
    const int weekday = StatisticsDate::weekdayMondayFirst(day.dateKey);
    if (weekday >= 0 && weekday < static_cast<int>(weekSeconds.size()))
      weekSeconds[static_cast<size_t>(weekday)] = saturatedAdd(weekSeconds[static_cast<size_t>(weekday)], day.seconds);
  }

  JsonDocument payload;
  payload["device_id"] = KOReaderSyncClient::getDeviceId();
  payload["device"] = KOREADER_STORE.getDeviceName();
  payload["counter_id"] = READING_STATS.getCounterId();
  payload["v"] = 5;
  payload["sessions"] = READING_STATS.totalSessions();
  payload["seconds"] = READING_STATS.totalSeconds();
  payload["pages"] = READING_STATS.totalPagesTurned();
  // Completion state is stored separately from this counter lifetime and is
  // not reset with ReadingStatsStore. Avoid estimating a lifetime total from
  // current book status, which would double-count it after a stats reset.
  payload["completed"] = 0;
  JsonArray tod = payload["tod"].to<JsonArray>();
  for (uint8_t i = 0; i < 4; ++i) appendSaturated(tod, 0);  // Legacy store keeps no time-of-day buckets.
  JsonArray dow = payload["dow"].to<JsonArray>();
  for (const uint32_t seconds : weekSeconds) appendSaturated(dow, seconds);
  payload["anchor_day"] = static_cast<uint32_t>(std::min<int64_t>(anchorDay, UINT32_MAX));
  const String encodedHistory = base64::encode(history.data(), history.size());
  payload["history_b64"] = encodedHistory.c_str();
  payload["streak"] = READING_STATS.longestStreakDays();

  std::string body;
  if (measureJson(payload) > 2048) return KOReaderSyncClient::JSON_ERROR;
  body.reserve(measureJson(payload));
  serializeJson(payload, body);
  return KOReaderSyncClient::putGlobalStats(body);
}
}  // namespace SyncStatistics
