#include <ArduinoJson.h>
#include <CrossPointSettings.h>
#include <HalStorage.h>
#include <PersistableStore.h>
#include <gtest/gtest.h>

#include <cstdio>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>

#include "src/ReaderPersonalizationStore.h"

CrossPointSettings SETTINGS;

namespace {
constexpr size_t kMaxProfileBytes = 4096;
constexpr const char* kBookSettingsDir = "/.crosspoint/reader-books";

std::string profilePathFor(const std::string& bookPath) {
  uint64_t hash = UINT64_C(14695981039346656037);
  for (const unsigned char ch : bookPath) {
    hash ^= ch;
    hash *= UINT64_C(1099511628211);
  }
  char name[24];
  std::snprintf(name, sizeof(name), "%016llx.json", static_cast<unsigned long long>(hash));
  return std::string(kBookSettingsDir) + "/" + name;
}

std::string readFixture(const char* filename, const std::string& bookPath) {
  std::ifstream file(std::string(READER_PERSONALIZATION_FIXTURE_DIR) + "/" + filename);
  if (!file) return {};
  std::ostringstream contents;
  contents << file.rdbuf();
  std::string json = contents.str();
  const std::string marker = "__BOOK_PATH__";
  const size_t position = json.find(marker);
  if (position != std::string::npos) json.replace(position, marker.size(), bookPath);
  return json;
}

void installFixture(const char* filename, const std::string& bookPath) {
  Storage.inject(profilePathFor(bookPath), readFixture(filename, bookPath));
}

bool readProfile(const std::string& path, JsonDocument& document) {
  return PersistableStoreBase::readDocFromFile(path.c_str(), document, nullptr, nullptr, kMaxProfileBytes);
}

void clearActiveBook() {
  if (ReaderPersonalizationStore::isActive()) {
    ReaderPersonalizationStore::resetBookToGlobal();
    ReaderPersonalizationStore::leaveBook();
  }
}

class ReaderPersonalizationStorePersistenceTest : public ::testing::Test {
 protected:
  void SetUp() override {
    clearActiveBook();
    Storage.reset();
    SETTINGS = CrossPointSettings{};
  }
  void TearDown() override { clearActiveBook(); }
};

TEST_F(ReaderPersonalizationStorePersistenceTest, FreshInstallSavesAndReloadsAllCurrentFields) {
  const std::string bookPath = "/books/fresh-install.epub";
  const std::string profilePath = profilePathFor(bookPath);
  SETTINGS.epubPublisherFontFamilyId = UINT64_C(0x1122334455667788);
  SETTINGS.wordSpacing = 7;
  std::strncpy(SETTINGS.sdFontFamilyName, "Publisher Serif", sizeof(SETTINGS.sdFontFamilyName) - 1);

  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
  EXPECT_FALSE(ReaderPersonalizationStore::hasBookOverride());
  EXPECT_EQ(SETTINGS.wordSpacing, 7);
  EXPECT_STREQ(SETTINGS.sdFontFamilyName, "Publisher Serif");

  SETTINGS.readerDarkMode = 1;
  ASSERT_TRUE(ReaderPersonalizationStore::saveCurrent());

  JsonDocument saved;
  ASSERT_TRUE(readProfile(profilePath, saved));
  EXPECT_EQ(saved["schema"].as<uint8_t>(), ReaderPersonalizationStore::SCHEMA_VERSION);
  EXPECT_EQ(saved["reader"]["epubPublisherFontFamilyId"].as<uint64_t>(), UINT64_C(0x1122334455667788));
  EXPECT_EQ(saved["reader"]["wordSpacing"].as<uint8_t>(), 7);
  EXPECT_STREQ(saved["reader"]["sdFontFamilyName"].as<const char*>(), "Publisher Serif");

  ASSERT_TRUE(ReaderPersonalizationStore::leaveBook());
  SETTINGS.readerDarkMode = 0;
  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
  EXPECT_EQ(SETTINGS.readerDarkMode, 1);
  EXPECT_EQ(SETTINGS.epubPublisherFontFamilyId, UINT64_C(0x1122334455667788));
}

TEST_F(ReaderPersonalizationStorePersistenceTest, IncompleteC3S3AndPiccoProfilesInheritAndPreserveUnknownFields) {
  struct Case {
    const char* fixture;
    const char* bookPath;
    const char* owner;
    uint8_t orientation;
  };
  const Case cases[] = {
      {"c3_incomplete_v1.json", "/books/c3-legacy.epub", "C3", 3},
      {"s3_incomplete_v1.json", "/books/s3-legacy.epub", "S3", 1},
      {"picco_incomplete_v1.json", "/books/picco-legacy.epub", "Picco", 2},
  };

  for (const Case& item : cases) {
    clearActiveBook();
    Storage.reset();
    SETTINGS = CrossPointSettings{};
    SETTINGS.wordSpacing = 7;
    SETTINGS.characterSpacing = 8;
    SETTINGS.epubPublisherFontFamilyId = UINT64_C(0x12345678);
    SETTINGS.readerDarkMode = 1;
    std::strncpy(SETTINGS.sdFontFamilyName, "Inherited SD Serif", sizeof(SETTINGS.sdFontFamilyName) - 1);
    installFixture(item.fixture, item.bookPath);

    ASSERT_TRUE(ReaderPersonalizationStore::enterBook(item.bookPath));
    EXPECT_EQ(SETTINGS.orientation, item.orientation);
    EXPECT_EQ(SETTINGS.wordSpacing, 7);
    EXPECT_EQ(SETTINGS.characterSpacing, 8);
    EXPECT_EQ(SETTINGS.epubPublisherFontFamilyId, UINT64_C(0x12345678));
    EXPECT_STREQ(SETTINGS.sdFontFamilyName, "Inherited SD Serif");
    if (std::strcmp(item.owner, "Picco") == 0) {
      EXPECT_EQ(SETTINGS.readerDarkMode, 0);  // Explicit default in this fixture.
    } else {
      EXPECT_EQ(SETTINGS.readerDarkMode, 1);  // Missing means inherit.
    }

    SETTINGS.characterSpacing = 6;
    ASSERT_TRUE(ReaderPersonalizationStore::saveCurrent());
    JsonDocument saved;
    ASSERT_TRUE(readProfile(profilePathFor(item.bookPath), saved));
    EXPECT_STREQ(saved["device"]["owner"].as<const char*>(), item.owner);
    EXPECT_EQ(saved["reader"]["characterSpacing"].as<uint8_t>(), 6);
    if (std::strcmp(item.owner, "C3") == 0) {
      EXPECT_EQ(saved["device"]["frontButtonMap"][0].as<uint8_t>(), 1);
      EXPECT_STREQ(saved["reader"]["futureFaceSelector"]["family"].as<const char*>(), "Editorial");
      EXPECT_EQ(saved["reader"]["futureFaceSelector"]["weight"].as<uint16_t>(), 500);
    }

    ASSERT_TRUE(ReaderPersonalizationStore::leaveBook());
    ASSERT_TRUE(ReaderPersonalizationStore::enterBook(item.bookPath));
    EXPECT_EQ(SETTINGS.orientation, item.orientation);
    EXPECT_EQ(SETTINGS.wordSpacing, 7);
    EXPECT_EQ(SETTINGS.characterSpacing, 6);
    EXPECT_EQ(SETTINGS.epubPublisherFontFamilyId, UINT64_C(0x12345678));
  }
}

TEST_F(ReaderPersonalizationStorePersistenceTest, ExplicitDefaultsOverrideInheritedPreferences) {
  const std::string bookPath = "/books/explicit-defaults.epub";
  installFixture("explicit_defaults_v1.json", bookPath);
  SETTINGS.orientation = 3;
  SETTINGS.fontSize = 3;
  SETTINGS.epubPublisherFontFamilyId = UINT64_C(0x12345678);
  SETTINGS.readerDarkMode = 1;
  SETTINGS.wordSpacing = 7;
  std::strncpy(SETTINGS.sdFontFamilyName, "Inherited Serif", sizeof(SETTINGS.sdFontFamilyName) - 1);

  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
  EXPECT_EQ(SETTINGS.orientation, 0);
  EXPECT_EQ(SETTINGS.fontSize, 0);
  EXPECT_EQ(SETTINGS.epubPublisherFontFamilyId, 0u);
  EXPECT_EQ(SETTINGS.readerDarkMode, 0);
  EXPECT_STREQ(SETTINGS.sdFontFamilyName, "");
  EXPECT_EQ(SETTINGS.wordSpacing, 7);  // Absent, unlike explicit zero.
  EXPECT_EQ(SETTINGS.characterSpacing, 5);

  SETTINGS.characterSpacing = 9;
  ASSERT_TRUE(ReaderPersonalizationStore::saveCurrent());
  ASSERT_TRUE(ReaderPersonalizationStore::leaveBook());
  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
  EXPECT_EQ(SETTINGS.epubPublisherFontFamilyId, 0u);
  EXPECT_STREQ(SETTINGS.sdFontFamilyName, "");
  EXPECT_EQ(SETTINGS.wordSpacing, 7);
  EXPECT_EQ(SETTINGS.characterSpacing, 9);
}

TEST_F(ReaderPersonalizationStorePersistenceTest, MalformedAndUnsupportedProfilesDoNotResetOrOverwriteSettings) {
  struct Case {
    const char* fixture;
    const char* bookPath;
  };
  const Case cases[] = {
      {"malformed_field_v1.json", "/books/malformed-field.epub"},
      {"unsupported_schema.json", "/books/unsupported-schema.epub"},
  };

  for (const Case& item : cases) {
    clearActiveBook();
    Storage.reset();
    SETTINGS = CrossPointSettings{};
    SETTINGS.orientation = 3;
    SETTINGS.wordSpacing = 7;
    installFixture(item.fixture, item.bookPath);
    const std::string profilePath = profilePathFor(item.bookPath);
    const std::string before = Storage.files.at(profilePath);

    EXPECT_FALSE(ReaderPersonalizationStore::enterBook(item.bookPath));
    EXPECT_EQ(SETTINGS.orientation, 3);
    EXPECT_EQ(SETTINGS.wordSpacing, 7);
    EXPECT_FALSE(ReaderPersonalizationStore::saveCurrent());
    EXPECT_EQ(Storage.files.at(profilePath), before);
    clearActiveBook();
  }

  const std::string bookPath = "/books/truncated-profile.epub";
  const std::string profilePath = profilePathFor(bookPath);
  const std::string malformed = R"json({"schema":1,"reader":)json";
  Storage.inject(profilePath, malformed);
  SETTINGS = CrossPointSettings{};
  SETTINGS.orientation = 2;
  EXPECT_FALSE(ReaderPersonalizationStore::enterBook(bookPath));
  EXPECT_EQ(SETTINGS.orientation, 2);
  EXPECT_EQ(Storage.files.at(profilePath), malformed);
}

TEST_F(ReaderPersonalizationStorePersistenceTest, OversizedUnknownProfileIsRejectedWithoutTruncation) {
  const std::string bookPath = "/books/oversized-profile.epub";
  const std::string profilePath = profilePathFor(bookPath);
  std::string oversized = R"json({"schema":1,"bookPath":")json";
  oversized += bookPath;
  oversized += R"json(","reader":{},"future":")json";
  oversized.append(kMaxProfileBytes + 64, 'x');
  oversized += R"json("})json";
  Storage.inject(profilePath, oversized);
  SETTINGS.orientation = 3;

  EXPECT_FALSE(ReaderPersonalizationStore::enterBook(bookPath));
  EXPECT_EQ(SETTINGS.orientation, 3);
  EXPECT_EQ(Storage.files.at(profilePath), oversized);
}

TEST_F(ReaderPersonalizationStorePersistenceTest, RepeatedSaveReloadCyclesRetainFutureFieldsAndPreferences) {
  const std::string bookPath = "/books/repeated-reload.epub";
  installFixture("s3_incomplete_v1.json", bookPath);
  SETTINGS.wordSpacing = 5;
  SETTINGS.readerDarkMode = 1;

  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
  for (uint8_t cycle = 0; cycle < 4; ++cycle) {
    SETTINGS.readerDarkMode = cycle % 2;
    SETTINGS.wordSpacing = static_cast<uint8_t>(5 + cycle);
    ASSERT_TRUE(ReaderPersonalizationStore::saveCurrent());

    JsonDocument saved;
    ASSERT_TRUE(readProfile(profilePathFor(bookPath), saved));
    EXPECT_STREQ(saved["device"]["owner"].as<const char*>(), "S3");
    EXPECT_TRUE(saved["device"]["streamingFonts"].as<bool>());

    ASSERT_TRUE(ReaderPersonalizationStore::leaveBook());
    ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
    EXPECT_EQ(SETTINGS.readerDarkMode, cycle % 2);
    EXPECT_EQ(SETTINGS.wordSpacing, static_cast<uint8_t>(5 + cycle));
  }
}

TEST_F(ReaderPersonalizationStorePersistenceTest, FailedAtomicReplacementKeepsThePreviousProfile) {
  const std::string bookPath = "/books/atomic-replacement.epub";
  const std::string profilePath = profilePathFor(bookPath);
  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
  SETTINGS.readerDarkMode = 1;
  ASSERT_TRUE(ReaderPersonalizationStore::saveCurrent());
  const std::string original = Storage.files.at(profilePath);

  SETTINGS.screenMargin = 9;
  Storage.failWrite = true;
  EXPECT_FALSE(ReaderPersonalizationStore::saveCurrent());
  EXPECT_EQ(Storage.files.at(profilePath), original);

  Storage.failWrite = false;
  ASSERT_TRUE(ReaderPersonalizationStore::saveCurrent());
  JsonDocument saved;
  ASSERT_TRUE(readProfile(profilePath, saved));
  EXPECT_EQ(saved["reader"]["screenMargin"].as<uint8_t>(), 9);
}

TEST_F(ReaderPersonalizationStorePersistenceTest, ValidBackupRecoversAfterMalformedPrimary) {
  const std::string bookPath = "/books/backup-recovery.epub";
  const std::string profilePath = profilePathFor(bookPath);
  const std::string valid = readFixture("c3_incomplete_v1.json", bookPath);
  Storage.inject(profilePath, R"json({"schema":)json");
  Storage.inject(profilePath + ".bak", valid);
  SETTINGS.wordSpacing = 6;
  std::strncpy(SETTINGS.sdFontFamilyName, "Backup Inherited Serif", sizeof(SETTINGS.sdFontFamilyName) - 1);

  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
  EXPECT_EQ(SETTINGS.orientation, 3);
  EXPECT_EQ(SETTINGS.wordSpacing, 6);
  EXPECT_STREQ(SETTINGS.sdFontFamilyName, "Backup Inherited Serif");
}
}  // namespace


TEST_F(ReaderPersonalizationStorePersistenceTest, LegacyFontSettingsMigrateAndDualWriteForDowngrade) {
  const std::string bookPath = "/books/legacy-font.epub";
  const std::string path = profilePathFor(bookPath);
  Storage.inject(path, R"json({"schema":1,"bookPath":"/books/legacy-font.epub","reader":{
    "fontFamily":2,"fontSize":3,"sdFontFamilyName":"OpenDyslexic","wordSpacing":6}})json");

  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
  EXPECT_EQ(SETTINGS.fontFamily, 2);  // Reserved legacy ID, never Lexend.
  EXPECT_STREQ(SETTINGS.readerFontFamilyId, "opendyslexic");
  EXPECT_EQ(SETTINGS.fontSizePt, 18);
  EXPECT_EQ(SETTINGS.fontSize, 3);
  EXPECT_STREQ(SETTINGS.sdFontFamilyName, "OpenDyslexic");
  EXPECT_EQ(SETTINGS.wordSpacing, 6);

  SETTINGS.fontSizePt = 22;
  std::strncpy(SETTINGS.readerFontFamilyId, "bitter", sizeof(SETTINGS.readerFontFamilyId) - 1);
  ASSERT_TRUE(ReaderPersonalizationStore::saveCurrent());
  JsonDocument saved;
  ASSERT_TRUE(readProfile(path, saved));
  EXPECT_EQ(saved["reader"]["fontSizePt"].as<uint8_t>(), 22);
  EXPECT_EQ(saved["reader"]["fontSize"].as<uint8_t>(), 3);  // Nearest safe legacy value.
  EXPECT_STREQ(saved["reader"]["readerFontFamilyId"].as<const char*>(), "bitter");
  EXPECT_EQ(saved["reader"]["fontFamily"].as<uint8_t>(), 0);  // Safe Noto fallback on downgrade.

  ASSERT_TRUE(ReaderPersonalizationStore::leaveBook());
  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
  EXPECT_STREQ(SETTINGS.readerFontFamilyId, "bitter");
  EXPECT_EQ(SETTINGS.fontSizePt, 22);
}

TEST_F(ReaderPersonalizationStorePersistenceTest, InvalidPhysicalSizeFallsBackToSavedLegacyIndex) {
  const std::string bookPath = "/books/invalid-font-size.epub";
  Storage.inject(profilePathFor(bookPath), R"json({
    "schema":1,"bookPath":"/books/invalid-font-size.epub",
    "reader":{"fontSize":2,"fontSizePt":23}
  })json");
  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(bookPath));
  EXPECT_EQ(SETTINGS.fontSizePt, 16);
  EXPECT_EQ(SETTINGS.fontSize, 2);
}


TEST_F(ReaderPersonalizationStorePersistenceTest, NamedPresetRetainsStableFamilyAndPhysicalSize) {
  ReaderSettingsSnapshot preset{};
  preset.fontFamily = 0;
  preset.fontSize = 3;
  std::strncpy(preset.readerFontFamilyId, "bitter", sizeof(preset.readerFontFamilyId) - 1);
  preset.fontSizePt = 22;

  ASSERT_TRUE(ReaderPersonalizationStore::savePreset("large serif", preset));
  ReaderSettingsSnapshot loaded{};
  ASSERT_TRUE(ReaderPersonalizationStore::loadPreset("large serif", loaded));
  EXPECT_STREQ(loaded.readerFontFamilyId, "bitter");
  EXPECT_EQ(loaded.fontSizePt, 22);
  EXPECT_EQ(loaded.fontSize, 3);
}
