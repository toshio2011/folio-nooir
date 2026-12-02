#include <gtest/gtest.h>

#include "src/activities/reader/XtcReaderSettingsDrawerModel.h"

using xtc_reader_settings_drawer::Row;

TEST(XtcReaderSettingsDrawer, SelectionAndScrollingAreBounded) {
  EXPECT_EQ(xtc_reader_settings_drawer::clampSelection(-1), 0);
  EXPECT_EQ(xtc_reader_settings_drawer::clampSelection(xtc_reader_settings_drawer::ROW_COUNT),
            xtc_reader_settings_drawer::ROW_COUNT - 1);
  EXPECT_EQ(xtc_reader_settings_drawer::firstVisibleRow(static_cast<int>(Row::DarkMode)), 0);
  EXPECT_EQ(xtc_reader_settings_drawer::firstVisibleRow(static_cast<int>(Row::MoreSettings)), 6);
}

TEST(XtcReaderSettingsDrawer, EnumValuesWrapAndClampInvalidInputs) {
  EXPECT_EQ(xtc_reader_settings_drawer::stepEnum(0, -1, 3), 2);
  EXPECT_EQ(xtc_reader_settings_drawer::stepEnum(2, 1, 3), 0);
  EXPECT_EQ(xtc_reader_settings_drawer::stepEnum(200, 1, 3), 0);
  EXPECT_EQ(xtc_reader_settings_drawer::stepEnum(1, 0, 3), 1);
}

TEST(XtcReaderSettingsDrawer, ContainsOnlyRasterRelevantOptions) {
  EXPECT_EQ(xtc_reader_settings_drawer::ROW_COUNT, 10);
  EXPECT_EQ(static_cast<int>(Row::PageNote), 6);
  EXPECT_EQ(static_cast<int>(Row::Annotations), 7);
  EXPECT_EQ(static_cast<int>(Row::Presets), 8);
  EXPECT_EQ(static_cast<int>(Row::MoreSettings), 9);
  EXPECT_EQ(static_cast<int>(Row::PageFit), 1);
  EXPECT_EQ(static_cast<int>(Row::StatusBar), 2);
  EXPECT_EQ(static_cast<int>(Row::AutoPageTurn), 3);
}
