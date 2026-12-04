#include <ArduinoJson.h>
#include <HalStorage.h>
#include <ReadingStatsStore.h>
#include <gtest/gtest.h>

#include "util/StatisticsDate.h"

TEST(ReadingStatsStore, SkipsEmptySessionWritesAndPersistsRealSessionOnce) {
  Storage.reset();
  ReadingStatsStore& store = READING_STATS;
  JsonDocument empty;
  empty["days"].to<JsonArray>();
  ASSERT_TRUE(store.fromJson(empty.as<JsonVariantConst>()));
  Storage.writeCount = 0;

  store.recordSession(20261028, 0, 0);
  EXPECT_EQ(Storage.writeCount, 0U);
  EXPECT_EQ(store.totalSessions(), 0U);

  store.recordSession(20261028, 45, 3);
  EXPECT_EQ(Storage.writeCount, 1U);
  EXPECT_EQ(store.totalSeconds(), 45U);
  EXPECT_EQ(store.totalSessions(), 1U);
  EXPECT_EQ(store.totalPagesTurned(), 3U);

  Storage.writeCount = 0;
  store.recordSession(20261028, 0, 0);
  EXPECT_EQ(Storage.writeCount, 0U);
  EXPECT_EQ(store.totalSessions(), 1U);
}

TEST(ReadingStatsStore, KeepsUndatedSessionsInTotalsAndRoundTripsThem) {
  Storage.reset();
  ReadingStatsStore& store = READING_STATS;
  JsonDocument empty;
  empty["days"].to<JsonArray>();
  ASSERT_TRUE(store.fromJson(empty.as<JsonVariantConst>()));

  store.recordSession(0, 125, 7);
  ASSERT_EQ(store.getDays().size(), 1U);
  EXPECT_EQ(store.getDays().front().dateKey, 0U);
  EXPECT_EQ(store.secondsForDate(0), 125U);
  EXPECT_EQ(store.totalSessions(), 1U);
  EXPECT_EQ(store.totalPagesTurned(), 7U);

  JsonDocument saved;
  store.toJson(saved);
  ASSERT_TRUE(store.fromJson(saved.as<JsonVariantConst>()));
  EXPECT_EQ(store.secondsForDate(0), 125U);
  EXPECT_EQ(store.totalSessions(), 1U);
  EXPECT_EQ(store.totalPagesTurned(), 7U);
}

TEST(ReadingStatsStore, PreservesUndatedAggregateAndLatest730DatedEntries) {
  Storage.reset();
  ReadingStatsStore& store = READING_STATS;
  JsonDocument source;
  JsonArray days = source["days"].to<JsonArray>();
  JsonObject undated = days.add<JsonObject>();
  undated["date"] = 0;
  undated["seconds"] = 30;
  undated["sessions"] = 1;
  undated["pages"] = 2;

  uint32_t oldestDate = 0;
  uint32_t latestDate = 0;
  for (int offset = 0; offset < 730; ++offset) {
    const uint32_t date = StatisticsDate::addDays(20250101, offset);
    ASSERT_NE(date, 0U);
    JsonObject item = days.add<JsonObject>();
    item["date"] = date;
    item["seconds"] = 60;
    item["sessions"] = 1;
    item["pages"] = 1;
    if (offset == 0) oldestDate = date;
    latestDate = date;
  }

  ASSERT_TRUE(store.fromJson(source.as<JsonVariantConst>()));
  ASSERT_EQ(store.getDays().size(), 731U);
  EXPECT_EQ(store.secondsForDate(0), 30U);
  EXPECT_EQ(store.secondsForDate(oldestDate), 60U);
  EXPECT_EQ(store.secondsForDate(latestDate), 60U);

  const uint32_t nextDate = StatisticsDate::addDays(latestDate, 1);
  ASSERT_NE(nextDate, 0U);
  store.recordSession(nextDate, 90, 3);
  EXPECT_EQ(store.getDays().size(), 731U);
  EXPECT_EQ(store.secondsForDate(0), 30U);
  EXPECT_EQ(store.secondsForDate(oldestDate), 0U);
  EXPECT_EQ(store.secondsForDate(nextDate), 90U);
}

TEST(ReadingStatsStore, ExistingCounterlessFileAdoptsLegacyLifetime) {
  Storage.reset();
  ReadingStatsStore& store = READING_STATS;
  JsonDocument source;
  JsonArray days = source["days"].to<JsonArray>();
  JsonObject day = days.add<JsonObject>();
  day["date"] = 20261028;
  day["seconds"] = 90;
  day["sessions"] = 1;
  day["pages"] = 4;
  ASSERT_TRUE(store.fromJson(source.as<JsonVariantConst>()));
  EXPECT_EQ(store.getCounterId(), "00000000000000000000000000000000");
  JsonDocument saved;
  store.toJson(saved);
  EXPECT_EQ(saved["counter_id"].as<std::string>(), "00000000000000000000000000000000");
  EXPECT_EQ(store.totalSeconds(), 90U);
}

TEST(ReadingStatsStore, ClearingCountersStartsANewLifetime) {
  Storage.reset();
  ReadingStatsStore& store = READING_STATS;
  JsonDocument source;
  source["counter_id"] = "0123456789abcdef0123456789abcdef";
  JsonArray days = source["days"].to<JsonArray>();
  JsonObject day = days.add<JsonObject>();
  day["date"] = 20261028;
  day["seconds"] = 90;
  day["sessions"] = 1;
  day["pages"] = 4;
  ASSERT_TRUE(store.fromJson(source.as<JsonVariantConst>()));
  const std::string original = store.getCounterId();
  ASSERT_TRUE(store.clearAll());
  const std::string reset = store.getCounterId();
  EXPECT_NE(reset, original);
  ASSERT_EQ(reset.size(), 32U);
  for (const char c : reset) EXPECT_TRUE((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'));
}
