#include <ArduinoJson.h>
#include <BookStateStore.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

#include <algorithm>

#include "SyncPendingTestRecorder.h"
#include "sync/SyncPending.h"

TEST(BookStateStore, SkipsUnchangedReadingWriteButPersistsProgressAndSessionChanges) {
  Storage.reset();
  SyncPendingTestRecorder::reset();
  BookStateStore& store = BOOK_STATES;
  JsonDocument doc;
  JsonArray books = doc["books"].to<JsonArray>();
  JsonObject book = books.add<JsonObject>();
  book["path"] = "/books/Unchanged.epub";
  book["status"] = static_cast<uint8_t>(BookStatus::Reading);
  book["progress"] = 50;
  book["startDate"] = uint32_t{20261022};
  book["lastOpenedDate"] = uint32_t{20261022};
  book["readingSeconds"] = uint32_t{120};
  book["sessions"] = uint16_t{2};
  book["pagesTurned"] = uint32_t{8};
  ASSERT_TRUE(store.fromJson(doc.as<JsonVariantConst>()));

  store.recordReading("/books/Unchanged.epub", 50, 0, 0);
  EXPECT_EQ(Storage.writeCount, 0U);
  EXPECT_TRUE(SyncPendingTestRecorder::marks().empty());

  store.recordReading("/books/Unchanged.epub", 51, 0, 0);
  EXPECT_GT(Storage.writeCount, 0U);
  auto marks = SyncPendingTestRecorder::marks();
  ASSERT_EQ(marks.size(), 1U);
  EXPECT_EQ(marks[0].path, "/books/Unchanged.epub");
  EXPECT_EQ(marks[0].bits, SyncPending::STATS_BIT);
  const BookState* changed = store.find("/books/Unchanged.epub");
  ASSERT_NE(changed, nullptr);
  EXPECT_EQ(changed->progressPercent, 51);

  Storage.writeCount = 0;
  store.recordReading("/books/Unchanged.epub", 51, 10, 2);
  EXPECT_GT(Storage.writeCount, 0U);
  marks = SyncPendingTestRecorder::marks();
  EXPECT_EQ(marks.size(), 2U);
  const BookState* sessionUpdated = store.find("/books/Unchanged.epub");
  ASSERT_NE(sessionUpdated, nullptr);
  EXPECT_EQ(sessionUpdated->readingSeconds, 130U);
  EXPECT_EQ(sessionUpdated->readingSessions, 3U);
  EXPECT_EQ(sessionUpdated->pagesTurned, 10U);
}

TEST(BookStateStore, PersistsFirstReadingObservationForAnUnknownBook) {
  Storage.reset();
  BookStateStore& store = BOOK_STATES;
  store.recordReading("/books/New.epub", 0, 0, 0);
  EXPECT_GT(Storage.writeCount, 0U);
  const BookState* created = store.find("/books/New.epub");
  ASSERT_NE(created, nullptr);
  EXPECT_EQ(created->lastOpenedDate, 20261022U);
}

TEST(BookStateStore, ResetClearsReadingStateButKeepsPersonalBookDataAndRereadingKeepsIt) {
  Storage.reset();
  BookStateStore& store = BOOK_STATES;
  JsonDocument doc;
  JsonArray books = doc["books"].to<JsonArray>();
  JsonObject book = books.add<JsonObject>();
  book["path"] = "/books/Reset.epub";
  book["status"] = static_cast<uint8_t>(BookStatus::Finished);
  book["progress"] = 100;
  book["startDate"] = uint32_t{20261001};
  book["finishDate"] = uint32_t{20261020};
  book["lastOpenedDate"] = uint32_t{20261020};
  book["readingSeconds"] = uint32_t{900};
  book["sessions"] = uint16_t{7};
  book["pagesTurned"] = uint32_t{123};
  book["rating"] = uint8_t{5};
  book["favorite"] = true;
  book["review"] = "A thoughtful reread.";
  ASSERT_TRUE(store.fromJson(doc.as<JsonVariantConst>()));

  ASSERT_TRUE(store.reset("/books/Reset.epub"));
  const BookState* reset = store.find("/books/Reset.epub");
  ASSERT_NE(reset, nullptr);
  EXPECT_EQ(reset->status, BookStatus::New);
  EXPECT_EQ(reset->progressPercent, 0);
  EXPECT_EQ(reset->startDate, 0U);
  EXPECT_EQ(reset->finishDate, 0U);
  EXPECT_EQ(reset->lastOpenedDate, 0U);
  EXPECT_EQ(reset->readingSeconds, 0U);
  EXPECT_EQ(reset->readingSessions, 0U);
  EXPECT_EQ(reset->pagesTurned, 0U);
  EXPECT_EQ(reset->rating, 5);
  EXPECT_TRUE(reset->favorite);
  EXPECT_EQ(store.getReview("/books/Reset.epub"), "A thoughtful reread.");
  EXPECT_GT(Storage.writeCount, 0U);

  store.recordReading("/books/Reset.epub", 10, 0, 0);
  const BookState* reread = store.find("/books/Reset.epub");
  ASSERT_NE(reread, nullptr);
  EXPECT_EQ(reread->rating, 5);
  EXPECT_TRUE(reread->favorite);
  EXPECT_EQ(store.getReview("/books/Reset.epub"), "A thoughtful reread.");
}

TEST(BookStateStore, PersonalDataRoundTripsAndReviewTruncationKeepsUtf8Boundaries) {
  Storage.reset();
  BookStateStore& store = BOOK_STATES;

  EXPECT_TRUE(store.updateRating("/books/Personal.epub", 4));
  EXPECT_TRUE(store.updateFavorite("/books/Personal.epub", true));
  std::string longReview;
  for (int i = 0; i < 171; ++i) longReview += "€";
  EXPECT_TRUE(store.updateReview("/books/Personal.epub", longReview));

  const BookState* state = store.find("/books/Personal.epub");
  ASSERT_NE(state, nullptr);
  EXPECT_EQ(store.getReview("/books/Personal.epub").size(), 510U);
  EXPECT_EQ(store.getReview("/books/Personal.epub").substr(507), "€");

  JsonDocument saved;
  store.toJson(saved);
  ASSERT_TRUE(store.fromJson(saved.as<JsonVariantConst>()));
  state = store.find("/books/Personal.epub");
  ASSERT_NE(state, nullptr);
  EXPECT_EQ(state->rating, 4);
  EXPECT_TRUE(state->favorite);
  EXPECT_EQ(store.getReview("/books/Personal.epub"), longReview.substr(0, 510));
}

TEST(BookStateStore, StatisticsAggregateRatingsFavoritesAndReadingTotals) {
  Storage.reset();
  BookStateStore& store = BOOK_STATES;
  JsonDocument doc;
  JsonArray books = doc["books"].to<JsonArray>();
  JsonObject ratedFavorite = books.add<JsonObject>();
  ratedFavorite["path"] = "/books/One.epub";
  ratedFavorite["rating"] = uint8_t{5};
  ratedFavorite["favorite"] = true;
  ratedFavorite["readingSeconds"] = uint32_t{120};
  ratedFavorite["sessions"] = uint16_t{2};
  ratedFavorite["pagesTurned"] = uint32_t{24};
  JsonObject rated = books.add<JsonObject>();
  rated["path"] = "/books/Two.epub";
  rated["rating"] = uint8_t{3};
  rated["readingSeconds"] = uint32_t{60};
  rated["sessions"] = uint16_t{1};
  rated["pagesTurned"] = uint32_t{8};
  JsonObject unratedFavorite = books.add<JsonObject>();
  unratedFavorite["path"] = "/books/Three.epub";
  unratedFavorite["favorite"] = true;
  ASSERT_TRUE(store.fromJson(doc.as<JsonVariantConst>()));

  const BookStateStatistics totals = store.getStatistics();
  EXPECT_EQ(totals.ratingPoints, 8U);
  EXPECT_EQ(totals.ratedBooks, 2U);
  EXPECT_EQ(totals.favoriteBooks, 2U);
  EXPECT_EQ(totals.readingSeconds, 180U);
  EXPECT_EQ(totals.readingSessions, 3U);
  EXPECT_EQ(totals.pagesTurned, 32U);
}

TEST(BookStateStore, LoadsAndCreatesRowsInPathOrderForFastLookup) {
  Storage.reset();
  BookStateStore& store = BOOK_STATES;
  JsonDocument doc;
  JsonArray books = doc["books"].to<JsonArray>();
  for (const char* path : {"/books/zeta.epub", "/books/alpha.epub", "/books/middle.epub"}) {
    JsonObject book = books.add<JsonObject>();
    book["path"] = path;
  }
  ASSERT_TRUE(store.fromJson(doc.as<JsonVariantConst>()));

  const auto& loaded = store.getBooks();
  ASSERT_EQ(loaded.size(), 3U);
  EXPECT_EQ(loaded[0].path, "/books/alpha.epub");
  EXPECT_EQ(loaded[1].path, "/books/middle.epub");
  EXPECT_EQ(loaded[2].path, "/books/zeta.epub");
  EXPECT_NE(store.find("/books/middle.epub"), nullptr);
  EXPECT_EQ(store.find("/books/missing.epub"), nullptr);

  EXPECT_TRUE(store.updateFavorite("/books/00-first.epub", true));
  const auto& afterInsert = store.getBooks();
  ASSERT_EQ(afterInsert.size(), 4U);
  EXPECT_EQ(afterInsert.front().path, "/books/00-first.epub");
  EXPECT_TRUE(std::is_sorted(afterInsert.begin(), afterInsert.end(), [](const BookState& left, const BookState& right) {
    return left.path < right.path;
  }));
}

TEST(BookStateStore, PathRenameAndFailedRemovalPreservePathOrder) {
  Storage.reset();
  BookStateStore& store = BOOK_STATES;
  JsonDocument doc;
  JsonArray books = doc["books"].to<JsonArray>();
  for (const char* path : {"/books/b.epub", "/books/d.epub", "/books/c.epub"}) {
    JsonObject book = books.add<JsonObject>();
    book["path"] = path;
  }
  ASSERT_TRUE(store.fromJson(doc.as<JsonVariantConst>()));

  store.updatePath("/books/d.epub", "/books/a.epub");
  ASSERT_NE(store.find("/books/a.epub"), nullptr);
  EXPECT_EQ(store.find("/books/d.epub"), nullptr);
  ASSERT_TRUE(std::is_sorted(store.getBooks().begin(), store.getBooks().end(),
                             [](const BookState& left, const BookState& right) {
                               return left.path < right.path;
                             }));

  Storage.failWrite = true;
  store.updatePath("/books/a.epub", "/books/z.epub");
  EXPECT_NE(store.find("/books/a.epub"), nullptr);
  EXPECT_EQ(store.find("/books/z.epub"), nullptr);
  EXPECT_TRUE(std::is_sorted(store.getBooks().begin(), store.getBooks().end(),
                             [](const BookState& left, const BookState& right) {
                               return left.path < right.path;
                             }));

  EXPECT_FALSE(store.removeByPath("/books/b.epub"));
  EXPECT_NE(store.find("/books/b.epub"), nullptr);
  EXPECT_TRUE(std::is_sorted(store.getBooks().begin(), store.getBooks().end(),
                             [](const BookState& left, const BookState& right) {
                               return left.path < right.path;
                             }));
}

TEST(BookStateStore, FailedPersonalDataWritesRollBackInMemory) {
  Storage.reset();
  BookStateStore& store = BOOK_STATES;
  EXPECT_TRUE(store.updateRating("/books/Stable.epub", 3));
  EXPECT_TRUE(store.updateFavorite("/books/Stable.epub", true));
  EXPECT_TRUE(store.updateReview("/books/Stable.epub", "Saved review"));
  Storage.failWrite = true;

  EXPECT_FALSE(store.updateFavorite("/books/Stable.epub", false));
  EXPECT_FALSE(store.updateReview("/books/Stable.epub", "Unsaved review"));
  EXPECT_FALSE(store.updateRating("/books/Stable.epub", 1));
  const BookState* state = store.find("/books/Stable.epub");
  ASSERT_NE(state, nullptr);
  EXPECT_EQ(state->rating, 3);
  EXPECT_TRUE(state->favorite);
  EXPECT_EQ(store.getReview("/books/Stable.epub"), "Saved review");
}

TEST(BookStateStore, FailedResetRestoresPreviousMemoryState) {
  Storage.reset();
  BookStateStore& store = BOOK_STATES;
  JsonDocument doc;
  JsonArray books = doc["books"].to<JsonArray>();
  JsonObject book = books.add<JsonObject>();
  book["path"] = "/books/Failed.epub";
  book["status"] = static_cast<uint8_t>(BookStatus::Reading);
  book["progress"] = 42;
  book["readingSeconds"] = uint32_t{300};
  book["sessions"] = uint16_t{2};
  book["pagesTurned"] = uint32_t{31};
  book["rating"] = uint8_t{4};
  book["favorite"] = true;
  book["review"] = "Keep this on disk.";
  ASSERT_TRUE(store.fromJson(doc.as<JsonVariantConst>()));
  Storage.failWrite = true;

  EXPECT_FALSE(store.reset("/books/Failed.epub"));
  const BookState* restored = store.find("/books/Failed.epub");
  ASSERT_NE(restored, nullptr);
  EXPECT_EQ(restored->status, BookStatus::Reading);
  EXPECT_EQ(restored->progressPercent, 42);
  EXPECT_EQ(restored->readingSeconds, 300U);
  EXPECT_EQ(restored->readingSessions, 2U);
  EXPECT_EQ(restored->pagesTurned, 31U);
  EXPECT_EQ(restored->rating, 4);
  EXPECT_TRUE(restored->favorite);
  EXPECT_EQ(store.getReview("/books/Failed.epub"), "Keep this on disk.");
}

TEST(BookStateStore, MigratesLegacyReviewsOutOfLibraryRowsAndRetainsThemOnFailure) {
  Storage.reset();
  BookStateStore& store = BOOK_STATES;
  JsonDocument doc;
  JsonArray books = doc["books"].to<JsonArray>();
  JsonObject book = books.add<JsonObject>();
  book["path"] = "/books/Legacy.epub";
  book["progress"] = uint8_t{27};
  book["review"] = "Migrated safely.";
  ASSERT_TRUE(store.fromJson(doc.as<JsonVariantConst>()));
  EXPECT_EQ(store.getReview("/books/Legacy.epub"), "Migrated safely.");

  JsonDocument compact;
  store.toJson(compact);
  EXPECT_FALSE(compact["books"][0].containsKey("review"));

  Storage.reset();
  Storage.failWrite = true;
  ASSERT_TRUE(store.fromJson(doc.as<JsonVariantConst>()));
  EXPECT_EQ(store.getReview("/books/Legacy.epub"), "Migrated safely.");
  JsonDocument retained;
  store.toJson(retained);
  EXPECT_EQ(retained["books"][0]["review"].as<std::string>(), "Migrated safely.");
}

TEST(BookStateStore, ReviewSidecarsRecoverFromBackupAndRejectOversizedDocuments) {
  Storage.reset();
  BookStateStore& store = BOOK_STATES;
  ASSERT_TRUE(store.updateReview("/books/Bounded.epub", "Bounded review."));

  auto reviewFile = std::find_if(Storage.files.begin(), Storage.files.end(), [](const auto& entry) {
    return entry.first.rfind("/.crosspoint/book-reviews/", 0) == 0 && entry.first.size() > 5 &&
           entry.first.substr(entry.first.size() - 5) == ".json";
  });
  ASSERT_NE(reviewFile, Storage.files.end());
  const std::string path = reviewFile->first;
  const std::string validDocument = reviewFile->second;
  Storage.files[path + ".bak"] = validDocument;
  Storage.files[path] = "{";

  JsonDocument empty;
  ASSERT_TRUE(store.fromJson(empty.as<JsonVariantConst>()));
  EXPECT_EQ(store.getReview("/books/Bounded.epub"), "Bounded review.");

  Storage.files.erase(path + ".bak");
  Storage.files[path] = std::string(5000, 'x');
  ASSERT_TRUE(store.fromJson(empty.as<JsonVariantConst>()));
  EXPECT_TRUE(store.getReview("/books/Bounded.epub").empty());
}
