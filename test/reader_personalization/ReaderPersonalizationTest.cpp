#include <gtest/gtest.h>

#include <cstring>

#include "src/ReaderPersonalizationStore.h"
#include "src/util/ReaderFontPreference.h"

TEST(ReaderPersonalization, IdenticalSnapshotsCompareEqual) {
  ReaderSettingsSnapshot global{};
  ReaderSettingsSnapshot copy{};
  global.orientation = 1;
  global.fontSize = 2;
  global.epubPublisherFontFamilyId = UINT64_C(0x8ac43bdf10293847);
  std::strncpy(global.sdFontFamilyName, "Reader Serif", sizeof(global.sdFontFamilyName) - 1);
  copy = global;
  EXPECT_EQ(global, copy);
}

TEST(ReaderPersonalization, LayoutAndDisplayFieldsAreCompared) {
  ReaderSettingsSnapshot base{};
  ReaderSettingsSnapshot changed = base;
  changed.lineSpacingPercent++;
  EXPECT_NE(base, changed);

  changed = base;
  changed.screenMargin++;
  EXPECT_NE(base, changed);

  changed = base;
  changed.xtcPageFitMode++;
  EXPECT_NE(base, changed);

  changed = base;
  changed.xtcStatusBarMode++;
  EXPECT_NE(base, changed);

  changed = base;
  changed.readerStatusBarTop = 1;
  EXPECT_NE(base, changed);

  changed = base;
  changed.readerStatusBarBottom = 0;
  EXPECT_NE(base, changed);

  changed = base;
  changed.cbzViewMode++;
  EXPECT_NE(base, changed);

  changed = base;
  changed.cbzZoomLevel++;
  EXPECT_NE(base, changed);

  changed = base;
  changed.cbzReadingDirection++;
  EXPECT_NE(base, changed);

  changed = base;
  changed.autoPageTurnOption = 4;
  EXPECT_NE(base, changed);

  changed = base;
  changed.textDarkness = 2;
  EXPECT_NE(base, changed);

  changed = base;
  changed.wordSpacing = 8;
  EXPECT_NE(base, changed);

  changed = base;
  changed.characterSpacing = 10;
  EXPECT_NE(base, changed);

  changed = base;
  changed.sdFontFamilyName[0] = 'A';
  EXPECT_NE(base, changed);

  changed = base;
  changed.epubPublisherFontFamilyId = UINT64_C(0x1234);
  EXPECT_NE(base, changed);
}

TEST(ReaderPersonalization, ResetToGlobalCanBeDetectedWithoutPaddingSensitiveMemcmp) {
  ReaderSettingsSnapshot original{};
  ReaderSettingsSnapshot book = original;
  book.readerDarkMode = 1;
  EXPECT_NE(original, book);
  book.readerDarkMode = original.readerDarkMode;
  EXPECT_EQ(original, book);
}


TEST(ReaderFontPreference, PreservesLegacyIndicesAndPointMappings) {
  for (uint8_t index = 0; index < 4; ++index) {
    const uint8_t points = reader_font_preference::pointSizeFromLegacyIndex(index);
    EXPECT_EQ(points, static_cast<uint8_t>(12 + index * 2));
    EXPECT_EQ(reader_font_preference::legacyIndexFromPointSize(points), index);
  }
  EXPECT_EQ(reader_font_preference::pointSizeFromLegacyIndex(255), 14);
}
TEST(ReaderFontPreference, AcceptsBoundariesAndRejectsInvalidSizes) {
  EXPECT_TRUE(reader_font_preference::isPointSizeSupported(8));
  EXPECT_TRUE(reader_font_preference::isPointSizeSupported(22));
  EXPECT_FALSE(reader_font_preference::isPointSizeSupported(7));
  EXPECT_FALSE(reader_font_preference::isPointSizeSupported(23));
  EXPECT_EQ(reader_font_preference::legacyIndexFromPointSize(8), 0);
  EXPECT_EQ(reader_font_preference::legacyIndexFromPointSize(22), 3);
}
TEST(ReaderFontPreference, KeepsOpenDyslexicIdTwoReserved) {
  EXPECT_STREQ(reader_font_preference::familyIdFromLegacy(0, ""), "noto-serif");
  EXPECT_STREQ(reader_font_preference::familyIdFromLegacy(1, ""), "noto-sans");
  EXPECT_STREQ(reader_font_preference::familyIdFromLegacy(2, ""), "opendyslexic");
  EXPECT_TRUE(reader_font_preference::isKnownFamilyId("lexend-deca"));
  EXPECT_TRUE(reader_font_preference::isKnownFamilyId("bitter"));
  EXPECT_FALSE(reader_font_preference::isKnownFamilyId("unknown"));
  EXPECT_EQ(reader_font_preference::legacyFamilyForStableId("lexend-deca", 2), 0);
  EXPECT_EQ(reader_font_preference::legacyFamilyForStableId("bitter", 2), 0);
  EXPECT_EQ(reader_font_preference::legacyFamilyForStableId("noto-sans", 0), 1);
  EXPECT_EQ(reader_font_preference::legacyFamilyForStableId("opendyslexic", 0), 2);
}
