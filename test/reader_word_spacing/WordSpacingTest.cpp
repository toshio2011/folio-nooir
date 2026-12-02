#include <gtest/gtest.h>

#include <Epub/WordSpacing.h>

TEST(WordSpacing, NeutralLevelLeavesNaturalGapsAlone) {
  EXPECT_EQ(WordSpacing::level(4), 0);
  EXPECT_EQ(WordSpacing::extra(14, 4), 0);
}

TEST(WordSpacing, WideLevelsAddTenPixelsPerStep) {
  EXPECT_EQ(WordSpacing::level(8), 4);
  EXPECT_EQ(WordSpacing::extra(14, 5), 10);
  EXPECT_EQ(WordSpacing::extra(14, 8), 40);
}

TEST(WordSpacing, TightLevelsNeverCloseTheGapCompletely) {
  EXPECT_EQ(WordSpacing::level(0), -4);
  EXPECT_EQ(WordSpacing::extra(5, 0), -4);
  EXPECT_EQ(WordSpacing::extra(1, 0), 0);
}

TEST(WordSpacing, OutOfRangePreferenceClampsToWidestValue) {
  EXPECT_EQ(WordSpacing::level(255), 4);
}
