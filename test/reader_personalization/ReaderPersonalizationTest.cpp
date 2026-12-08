#include <gtest/gtest.h>

#include <cstring>

#include "src/ReaderPersonalizationStore.h"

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

TEST(ReaderPersonalization, SharedStableFontFamilyAndPhysicalSizeAreCompared) {
  ReaderSettingsSnapshot base{};
  ReaderSettingsSnapshot changed = base;
  std::strncpy(changed.readerFontFamilyId, "bitter", sizeof(changed.readerFontFamilyId) - 1);
  EXPECT_NE(base, changed);

  changed = base;
  changed.fontSizePt = 19;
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
