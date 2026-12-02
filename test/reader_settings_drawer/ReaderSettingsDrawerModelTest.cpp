#include <gtest/gtest.h>

#include "activities/reader/ReaderSettingsDrawerModel.h"

TEST(ReaderSettingsDrawerModel, KeepsSelectionWithinTheRows) {
  using reader_settings_drawer::clampSelection;
  EXPECT_EQ(0, clampSelection(-1));
  EXPECT_EQ(4, clampSelection(4));
  EXPECT_EQ(reader_settings_drawer::ROW_COUNT - 1, clampSelection(255));
}

TEST(ReaderSettingsDrawerModel, IncludesIndependentStatusBarRows) {
  using reader_settings_drawer::Row;
  EXPECT_EQ(reader_settings_drawer::ROW_COUNT, 13);
  EXPECT_EQ(static_cast<int>(Row::StatusBarTop), 9);
  EXPECT_EQ(static_cast<int>(Row::StatusBarBottom), 10);
  EXPECT_EQ(static_cast<int>(Row::Presets), 11);
}

TEST(ReaderSettingsDrawerModel, ScrollsOnlyFarEnoughToKeepSelectionVisible) {
  using reader_settings_drawer::firstVisibleRow;
  EXPECT_EQ(0, firstVisibleRow(0));
  EXPECT_EQ(0, firstVisibleRow(3));
  EXPECT_EQ(1, firstVisibleRow(4));
  EXPECT_EQ(reader_settings_drawer::ROW_COUNT - reader_settings_drawer::VISIBLE_ROWS,
            firstVisibleRow(reader_settings_drawer::ROW_COUNT - 1));
}

TEST(ReaderSettingsDrawerModel, StepsEnumsInBothDirectionsAndWraps) {
  using reader_settings_drawer::stepEnum;
  EXPECT_EQ(1, stepEnum(0, 1, 3));
  EXPECT_EQ(2, stepEnum(0, -1, 3));
  EXPECT_EQ(0, stepEnum(2, 1, 3));
  EXPECT_EQ(0, stepEnum(255, 0, 3));
}

TEST(ReaderSettingsDrawerModel, StepsRangesWithoutCrossingBounds) {
  using reader_settings_drawer::stepRange;
  EXPECT_EQ(70, stepRange(70, -1, 70, 200, 5));
  EXPECT_EQ(200, stepRange(198, 1, 70, 200, 5));
  EXPECT_EQ(87, stepRange(82, 1, 70, 200, 5));
}

TEST(ReaderSettingsDrawerModel, ScalesTxtLineHeightWithASafeMinimum) {
  using reader_settings_drawer::scaledLineHeight;
  EXPECT_EQ(12, scaledLineHeight(16, 80));
  EXPECT_EQ(24, scaledLineHeight(16, 150));
  EXPECT_EQ(1, scaledLineHeight(0, 100));
}
