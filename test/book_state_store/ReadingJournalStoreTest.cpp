#include <HalStorage.h>
#include <ReadingJournalStore.h>
#include <gtest/gtest.h>

TEST(ReadingJournalStore, DateSidecarsRoundTripUtf8AndMultilineNotes) {
  Storage.reset();
  const std::string note = "Quiet chapter today.\n\nThe ending felt hopeful — 章.";
  ASSERT_TRUE(ReadingJournalStore::save(20261130, note));
  std::string loaded;
  ASSERT_TRUE(ReadingJournalStore::load(20261130, loaded));
  EXPECT_EQ(loaded, note);
  EXPECT_TRUE(Storage.files.contains("/.crosspoint/journal/20261130.json"));
}

TEST(ReadingJournalStore, RejectsInvalidDatesOversizedNotesAndControlBytes) {
  Storage.reset();
  EXPECT_FALSE(ReadingJournalStore::save(20260230, "Invalid date"));
  EXPECT_FALSE(ReadingJournalStore::save(20261130, std::string(ReadingJournalStore::MAX_NOTE_BYTES + 1, 'x')));
  EXPECT_FALSE(ReadingJournalStore::save(20261130, std::string("bad\0note", 8)));
  std::string loaded;
  EXPECT_FALSE(ReadingJournalStore::load(20260230, loaded));
  EXPECT_TRUE(ReadingJournalStore::load(20261130, loaded));
  EXPECT_TRUE(loaded.empty());
}

TEST(ReadingJournalStore, RecoversDateMatchingBackupWithoutAcceptingAnotherDate) {
  Storage.reset();
  Storage.files["/.crosspoint/journal/20261130.json"] = "not json";
  Storage.files["/.crosspoint/journal/20261130.json.bak"] =
      R"({"schema":1,"date":20261130,"note":"Recovered journal"})";
  std::string loaded;
  ASSERT_TRUE(ReadingJournalStore::load(20261130, loaded));
  EXPECT_EQ(loaded, "Recovered journal");

  Storage.files["/.crosspoint/journal/20261130.json.bak"] =
      R"({"schema":1,"date":20261129,"note":"Wrong day"})";
  EXPECT_FALSE(ReadingJournalStore::load(20261130, loaded));
}
