#include <ArduinoJson.h>
#include <BookMetadataOverridesStore.h>
#include <HalStorage.h>
#include <gtest/gtest.h>

TEST(BookMetadataOverrides, TagsAndCollectionsNormalizePersistAndSurviveUnrelatedEdits) {
  Storage.reset();
  BookMetadataOverridesStore& store = BOOK_METADATA_OVERRIDES;
  JsonDocument empty;
  ASSERT_TRUE(store.fromJson(empty.as<JsonVariantConst>()));

  const std::string tags = " Fantasy, Mystery, fantasy, YA ";
  const std::string collection = "  Lunar Cycle  ";
  ASSERT_TRUE(store.update("/books/one.epub", "Title", "Author", "Summary", &tags, &collection));
  const BookMetadataOverride* saved = store.find("/books/one.epub");
  ASSERT_NE(saved, nullptr);
  EXPECT_EQ(saved->tags, "Fantasy,Mystery,YA");
  EXPECT_EQ(saved->collection, "Lunar Cycle");

  const auto listedTags = store.listTags();
  ASSERT_EQ(listedTags.size(), 3U);
  EXPECT_EQ(listedTags[0], "Fantasy");
  EXPECT_EQ(listedTags[1], "Mystery");
  EXPECT_EQ(listedTags[2], "YA");
  EXPECT_EQ(store.listCollections(), (std::vector<std::string>{"Lunar Cycle"}));

  ASSERT_TRUE(store.update("/books/one.epub", "Renamed", "Author", "Updated summary"));
  saved = store.find("/books/one.epub");
  ASSERT_NE(saved, nullptr);
  EXPECT_EQ(saved->tags, "Fantasy,Mystery,YA");
  EXPECT_EQ(saved->collection, "Lunar Cycle");

  JsonDocument roundTrip;
  store.toJson(roundTrip);
  ASSERT_TRUE(store.fromJson(roundTrip.as<JsonVariantConst>()));
  saved = store.find("/books/one.epub");
  ASSERT_NE(saved, nullptr);
  EXPECT_EQ(saved->tags, "Fantasy,Mystery,YA");
  EXPECT_EQ(saved->collection, "Lunar Cycle");
}

TEST(BookMetadataOverrides, RejectsOversizedOrExcessiveTagsWithoutChangingSavedValue) {
  Storage.reset();
  BookMetadataOverridesStore& store = BOOK_METADATA_OVERRIDES;
  JsonDocument empty;
  ASSERT_TRUE(store.fromJson(empty.as<JsonVariantConst>()));

  const std::string initialTags = "Cozy, Mystery";
  const std::string initialCollection = "Weekend Reads";
  ASSERT_TRUE(store.update("/books/one.epub", "Title", "Author", "", &initialTags, &initialCollection));

  const std::string tooManyTags = "a,b,c,d,e";
  EXPECT_FALSE(store.update("/books/one.epub", "Changed", "Author", "", &tooManyTags, nullptr));
  const std::string longTag(25, 'x');
  EXPECT_FALSE(store.update("/books/one.epub", "Changed", "Author", "", &longTag, nullptr));
  const std::string tooLongCollection(BookMetadataOverridesStore::MAX_COLLECTION_BYTES + 1, 'x');
  EXPECT_FALSE(store.update("/books/one.epub", "Changed", "Author", "", nullptr, &tooLongCollection));

  const BookMetadataOverride* unchanged = store.find("/books/one.epub");
  ASSERT_NE(unchanged, nullptr);
  EXPECT_EQ(unchanged->title, "Title");
  EXPECT_EQ(unchanged->tags, "Cozy,Mystery");
  EXPECT_EQ(unchanged->collection, "Weekend Reads");
}
