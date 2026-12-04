#include "ReadingStatsStore.h"

#include <HalClock.h>
#include <Logging.h>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <string>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <esp_system.h>
#endif

#include "util/StatisticsDate.h"

namespace {
constexpr char LEGACY_COUNTER_ID[] = "00000000000000000000000000000000";

bool validCounterId(const char* value) {
  if (!value || strlen(value) != 32) return false;
  for (size_t i = 0; i < 32; ++i)
    if (!((value[i] >= '0' && value[i] <= '9') || (value[i] >= 'a' && value[i] <= 'f'))) return false;
  return true;
}

std::string newCounterId() {
  uint8_t bytes[16]{};
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  esp_fill_random(bytes, sizeof(bytes));
#else
  static uint32_t sequence = 0;
  uint32_t state = 0x9e3779b9u + ++sequence;
  for (auto& byte : bytes) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    byte = static_cast<uint8_t>(state);
  }
#endif
  // `HEX` is an ESP32 Arduino Print format macro, so keep this identifier
  // distinct in firmware builds.
  static constexpr char kHexDigits[] = "0123456789abcdef";
  std::string id(32, '0');
  for (size_t i = 0; i < sizeof(bytes); ++i) {
    id[i * 2] = kHexDigits[bytes[i] >> 4];
    id[i * 2 + 1] = kHexDigits[bytes[i] & 0x0f];
  }
  return id;
}

// Return a monotonically increasing day number for a Gregorian date. This is
// used only when the statistics screen is opened, so it adds no work to the
// reader/page-turn path.
int64_t dayOrdinal(const uint32_t dateKey) {
  if (dateKey == 0) return -1;
  const int y = static_cast<int>(dateKey / 10000);
  const unsigned m = static_cast<unsigned>((dateKey / 100) % 100);
  const unsigned d = static_cast<unsigned>(dateKey % 100);
  if (y < 1 || m < 1 || m > 12 || d < 1 || d > 31) return -1;
  const int adjustedYear = y - (m <= 2 ? 1 : 0);
  const int era = (adjustedYear >= 0 ? adjustedYear : adjustedYear - 399) / 400;
  const unsigned yearOfEra = static_cast<unsigned>(adjustedYear - era * 400);
  const unsigned monthPrime = m > 2 ? m - 3 : m + 9;
  const unsigned dayOfYear = (153 * monthPrime + 2) / 5 + d - 1;
  const unsigned dayOfEra = yearOfEra * 365 + yearOfEra / 4 - yearOfEra / 100 + dayOfYear;
  return static_cast<int64_t>(era) * 146097 + static_cast<int64_t>(dayOfEra);
}
}  // namespace

void ReadingStatsStore::toJson(JsonDocument& doc) const {
  doc["counter_id"] = counterId;
  JsonArray array = doc["days"].to<JsonArray>();
  for (const auto& day : days) {
    JsonObject item = array.add<JsonObject>();
    item["date"] = day.dateKey;
    item["seconds"] = day.seconds;
    item["sessions"] = day.sessions;
    item["pages"] = day.pagesTurned;
  }
}

bool ReadingStatsStore::fromJson(JsonVariantConst doc) {
  days.clear();
  const char* storedCounterId = doc["counter_id"].as<const char*>();
  if (validCounterId(storedCounterId)) {
    counterId = storedCounterId;
  } else {
    // Existing installs are the legacy lifetime. The CrossPoint API maps the
    // all-zero id to that lifetime so an upgrade does not double-count totals.
    counterId = LEGACY_COUNTER_ID;
    requestResave();
  }
  JsonArrayConst array = doc["days"].as<JsonArrayConst>();
  // Keep the undated aggregate alongside the full dated retention window.
  days.reserve(std::min(array.size(), MAX_DAYS + 1));
  size_t datedCount = 0;
  for (JsonObjectConst item : array) {
    ReadingDayStat day;
    day.dateKey = item["date"] | 0;
    day.seconds = item["seconds"] | 0;
    day.sessions = item["sessions"] | 0;
    day.pagesTurned = item["pages"] | 0;
    if (day.seconds == 0 && day.sessions == 0 && day.pagesTurned == 0) continue;

    const auto existing = std::find_if(days.begin(), days.end(), [&](const ReadingDayStat& saved) {
      return saved.dateKey == day.dateKey;
    });
    if (existing != days.end()) {
      existing->seconds += std::min(day.seconds, UINT32_MAX - existing->seconds);
      existing->sessions = static_cast<uint16_t>(
          std::min<uint32_t>(UINT16_MAX, static_cast<uint32_t>(existing->sessions) + day.sessions));
      existing->pagesTurned += std::min(day.pagesTurned, UINT32_MAX - existing->pagesTurned);
      continue;
    }

    if (day.dateKey != 0 && datedCount >= MAX_DAYS) {
      const auto oldest = std::min_element(days.begin(), days.end(), [](const ReadingDayStat& left,
                                                                       const ReadingDayStat& right) {
        if ((left.dateKey == 0) != (right.dateKey == 0)) return left.dateKey != 0;
        return left.dateKey < right.dateKey;
      });
      if (oldest != days.end() && oldest->dateKey != 0 && day.dateKey > oldest->dateKey) {
        *oldest = day;
      }
      continue;
    }
    if (day.dateKey == 0 && days.size() >= MAX_DAYS + 1) {
      const auto oldest = std::min_element(days.begin(), days.end(), [](const ReadingDayStat& left,
                                                                       const ReadingDayStat& right) {
        if ((left.dateKey == 0) != (right.dateKey == 0)) return left.dateKey != 0;
        return left.dateKey < right.dateKey;
      });
      if (oldest != days.end() && oldest->dateKey != 0) *oldest = day;
      continue;
    }
    days.push_back(day);
    if (day.dateKey != 0) ++datedCount;
  }
  std::sort(days.begin(), days.end(), [](const ReadingDayStat& a, const ReadingDayStat& b) {
    return a.dateKey < b.dateKey;
  });
  return true;
}

void ReadingStatsStore::recordSession(const uint32_t dateKey, const uint32_t elapsedSeconds,
                                      const uint32_t pagesTurned) {
  if (elapsedSeconds == 0 && pagesTurned == 0) return;
  if (counterId.empty()) counterId = newCounterId();

  auto it = std::find_if(days.begin(), days.end(),
                         [&](const ReadingDayStat& day) { return day.dateKey == dateKey; });
  if (it == days.end()) {
    const size_t datedCount = static_cast<size_t>(std::count_if(days.begin(), days.end(), [](const ReadingDayStat& day) {
      return day.dateKey != 0;
    }));
    if (dateKey != 0 && datedCount >= MAX_DAYS) {
      const auto oldest = std::min_element(days.begin(), days.end(), [](const ReadingDayStat& left,
                                                                       const ReadingDayStat& right) {
        if ((left.dateKey == 0) != (right.dateKey == 0)) return left.dateKey != 0;
        return left.dateKey < right.dateKey;
      });
      if (oldest != days.end() && oldest->dateKey != 0) days.erase(oldest);
    } else if (dateKey == 0 && days.size() >= MAX_DAYS + 1) {
      const auto oldest = std::min_element(days.begin(), days.end(), [](const ReadingDayStat& left,
                                                                       const ReadingDayStat& right) {
        if ((left.dateKey == 0) != (right.dateKey == 0)) return left.dateKey != 0;
        return left.dateKey < right.dateKey;
      });
      if (oldest != days.end() && oldest->dateKey != 0) days.erase(oldest);
    }
    days.push_back(ReadingDayStat{dateKey, 0, 0, 0});
    it = std::prev(days.end());
  }

  it->seconds += std::min(elapsedSeconds, UINT32_MAX - it->seconds);
  if (it->sessions < UINT16_MAX) ++it->sessions;
  it->pagesTurned += std::min(pagesTurned, UINT32_MAX - it->pagesTurned);
  std::sort(days.begin(), days.end(), [](const ReadingDayStat& a, const ReadingDayStat& b) {
    return a.dateKey < b.dateKey;
  });
  if (!saveToFile()) LOG_ERR("RSTAT", "Failed to persist reading session statistics");
}

std::string ReadingStatsStore::getCounterId() {
  if (counterId.empty()) {
    counterId = newCounterId();
    if (!saveToFile()) LOG_ERR("RSTAT", "Failed to persist CrossPoint stats counter id");
  }
  return counterId;
}

uint32_t ReadingStatsStore::totalSeconds() const {
  uint32_t total = 0;
  for (const auto& day : days) total += std::min(day.seconds, UINT32_MAX - total);
  return total;
}

uint32_t ReadingStatsStore::totalSessions() const {
  uint32_t total = 0;
  for (const auto& day : days) total += std::min<uint32_t>(day.sessions, UINT32_MAX - total);
  return total;
}

uint32_t ReadingStatsStore::totalPagesTurned() const {
  uint32_t total = 0;
  for (const auto& day : days) total += std::min(day.pagesTurned, UINT32_MAX - total);
  return total;
}

uint32_t ReadingStatsStore::secondsForDate(const uint32_t dateKey) const {
  const auto it = std::find_if(days.begin(), days.end(),
                               [&](const ReadingDayStat& day) { return day.dateKey == dateKey; });
  return it == days.end() ? 0 : it->seconds;
}

uint16_t ReadingStatsStore::sessionsForDate(const uint32_t dateKey) const {
  const auto it = std::find_if(days.begin(), days.end(),
                               [&](const ReadingDayStat& day) { return day.dateKey == dateKey; });
  return it == days.end() ? 0 : it->sessions;
}

uint32_t ReadingStatsStore::pagesForDate(const uint32_t dateKey) const {
  const auto it = std::find_if(days.begin(), days.end(),
                               [&](const ReadingDayStat& day) { return day.dateKey == dateKey; });
  return it == days.end() ? 0 : it->pagesTurned;
}

uint32_t ReadingStatsStore::currentStreakDays() const {
  const int64_t today = StatisticsDate::ordinal(halClock.getDateKey());
  if (today < 0) return 0;

  int64_t previous = -1;
  uint32_t streak = 0;
  for (auto it = days.rbegin(); it != days.rend(); ++it) {
    const int64_t ordinal = StatisticsDate::ordinal(it->dateKey);
    if (ordinal < 0) continue;
    if (previous < 0) {
      if (ordinal != today && ordinal != today - 1) return 0;
      ++streak;
      previous = ordinal;
      continue;
    }
    if (ordinal == previous) continue;
    if (previous - ordinal != 1) break;
    ++streak;
    previous = ordinal;
  }
  return streak;
}

uint32_t ReadingStatsStore::longestStreakDays() const {
  int64_t previous = -1;
  uint32_t current = 0;
  uint32_t longest = 0;
  for (const auto& day : days) {
    const int64_t ordinal = dayOrdinal(day.dateKey);
    if (ordinal < 0) continue;
    if (previous >= 0 && ordinal - previous == 1) {
      ++current;
    } else {
      current = 1;
    }
    previous = ordinal;
    longest = std::max(longest, current);
  }
  return longest;
}

bool ReadingStatsStore::clearAll() {
  if (days.empty()) return true;
  days.clear();
  counterId = newCounterId();
  if (!saveToFile()) {
    LOG_ERR("RSTAT", "Failed to clear reading statistics");
    return false;
  }
  return true;
}
