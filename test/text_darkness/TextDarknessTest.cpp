#include <gtest/gtest.h>

#include "GfxRenderer/TextDarkness.h"

TEST(TextDarkness, NormalPreservesAllSourceCoverage) {
  for (uint8_t ink = 0; ink <= 3; ++ink) EXPECT_EQ(textDarkness::coverage(ink, 0), ink);
}

TEST(TextDarkness, DarkDeepensOnlyLightAntialiasedEdges) {
  EXPECT_EQ(textDarkness::coverage(0, 1), 0);
  EXPECT_EQ(textDarkness::coverage(1, 1), 2);
  EXPECT_EQ(textDarkness::coverage(2, 1), 2);
  EXPECT_EQ(textDarkness::coverage(3, 1), 3);
}

TEST(TextDarkness, DarkerDeepensBothGrayLevelsWithoutExpandingGlyphs) {
  EXPECT_EQ(textDarkness::coverage(0, 2), 0);
  EXPECT_EQ(textDarkness::coverage(1, 2), 2);
  EXPECT_EQ(textDarkness::coverage(2, 2), 3);
  EXPECT_EQ(textDarkness::coverage(3, 2), 3);
}

TEST(TextDarkness, UnknownLevelFallsBackToNormal) {
  for (uint8_t ink = 0; ink <= 3; ++ink) EXPECT_EQ(textDarkness::coverage(ink, 255), ink);
}
