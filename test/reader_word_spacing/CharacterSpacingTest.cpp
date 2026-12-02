#include <gtest/gtest.h>

#include <CharacterSpacing.h>

TEST(CharacterSpacing, IndexMapsToBoundedHalfPixelLevels) {
  EXPECT_EQ(-5, characterSpacing::levelFromIndex(0));
  EXPECT_EQ(0, characterSpacing::levelFromIndex(5));
  EXPECT_EQ(5, characterSpacing::levelFromIndex(10));
  EXPECT_EQ(0, characterSpacing::levelFromIndex(255));
}

TEST(CharacterSpacing, AccumulatesHalfPixelStepsWithoutRoundingEachGapUp) {
  EXPECT_EQ(1, characterSpacing::pixelsForGaps(1, 1));
  EXPECT_EQ(1, characterSpacing::pixelsForGaps(2, 1));
  EXPECT_EQ(2, characterSpacing::pixelsForGaps(4, 1));
  EXPECT_EQ(0, characterSpacing::pixelsForGaps(1, -1));
  EXPECT_EQ(-1, characterSpacing::pixelsForGaps(2, -1));
  EXPECT_EQ(-2, characterSpacing::pixelsForGaps(4, -1));
}

TEST(CharacterSpacing, DoesNotTrackSpacesMarksOrFormatControls) {
  EXPECT_TRUE(characterSpacing::isBoundary('a', 'B'));
  EXPECT_FALSE(characterSpacing::isBoundary('a', ' '));
  EXPECT_FALSE(characterSpacing::isBoundary('a', 0x00A0));  // no-break space
  EXPECT_FALSE(characterSpacing::isBoundary('a', 0x0301));  // combining acute
  EXPECT_FALSE(characterSpacing::isBoundary('a', 0x200D));  // zero-width joiner
  EXPECT_FALSE(characterSpacing::isBoundary('a', 0xFE0F));  // variation selector
}
