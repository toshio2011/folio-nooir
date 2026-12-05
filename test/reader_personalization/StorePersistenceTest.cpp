#include <gtest/gtest.h>

#include <cstring>
#include <string>

#include <CrossPointSettings.h>
#include <HalStorage.h>
#include <PersistableStore.h>

#include "src/ReaderPersonalizationStore.h"

CrossPointSettings SETTINGS;

namespace {
constexpr char kBookPath[] = "/000-publisher-font-fixture.epub";
constexpr char kProfilePath[] = "/.crosspoint/reader-books/98cd97c7424fe1b5.json";

const char* kLegacyProfile = R"json({
  "schema":1,
  "bookPath":"/000-publisher-font-fixture.epub",
  "reader":{
    "orientation":0,"fontFamily":0,"fontSize":3,"lineSpacingPercent":100,
    "paragraphAlignment":0,"extraParagraphSpacing":0,"forceParagraphIndents":0,
    "screenMargin":5,"hyphenationEnabled":0,"embeddedStyle":1,"readerDarkMode":0,
    "textAntiAliasing":0,"focusReadingEnabled":0,"guideDots":0,"highlightColor":0,
    "imageRendering":0,"xtcReadingDirection":0,"xtcPageFitMode":0
  }
})json";

class ReaderPersonalizationStorePersistenceTest : public ::testing::Test {
 protected:
  void SetUp() override {
    ReaderPersonalizationStore::leaveBook();
    Storage.reset();
    SETTINGS = CrossPointSettings{};
  }
  void TearDown() override { ReaderPersonalizationStore::leaveBook(); }
};

TEST_F(ReaderPersonalizationStorePersistenceTest, LegacyProfileMissingOptionalSdFontInheritsGlobalValue) {
  Storage.inject(kProfilePath, kLegacyProfile);
  std::strncpy(SETTINGS.sdFontFamilyName, "OpenDyslexic", sizeof(SETTINGS.sdFontFamilyName) - 1);
  SETTINGS.epubPublisherFontFamilyId = UINT64_C(0x12345678);

  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(kBookPath));
  EXPECT_STREQ(SETTINGS.sdFontFamilyName, "OpenDyslexic");
  EXPECT_EQ(SETTINGS.epubPublisherFontFamilyId, UINT64_C(0x12345678));
}

TEST_F(ReaderPersonalizationStorePersistenceTest, ExplicitReaderDefaultFamilyZeroSurvivesColdReload) {
  SETTINGS.epubPublisherFontFamilyId = UINT64_C(0x12345678);
  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(kBookPath));
  SETTINGS.epubPublisherFontFamilyId = 0;
  ASSERT_TRUE(ReaderPersonalizationStore::saveCurrent());

  JsonDocument document;
  ASSERT_TRUE(PersistableStoreBase::readDocFromFile(kProfilePath, document));
  ASSERT_TRUE(document["reader"]["epubPublisherFontFamilyId"].is<uint64_t>());
  EXPECT_EQ(document["reader"]["epubPublisherFontFamilyId"].as<uint64_t>(), 0u);

  ASSERT_TRUE(ReaderPersonalizationStore::leaveBook());
  SETTINGS.epubPublisherFontFamilyId = UINT64_C(0x12345678);
  ASSERT_TRUE(ReaderPersonalizationStore::enterBook(kBookPath));
  EXPECT_EQ(SETTINGS.epubPublisherFontFamilyId, 0u);
}
}  // namespace
