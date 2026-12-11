#include <gtest/gtest.h>

#include <array>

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

TEST(XtcReaderSettingsDrawer, CategorizesEverySupportedRowExactlyOnce) {
  std::array<bool, xtc_reader_settings_drawer::ROW_COUNT> seen{};
  for (const auto category : {reader_settings_drawer::Category::Reader, reader_settings_drawer::Category::Display,
                              reader_settings_drawer::Category::Controls}) {
    const auto rows = xtc_reader_settings_drawer::rowsForCategory(category);
    ASSERT_NE(rows.rows, nullptr);
    for (int i = 0; i < rows.count; ++i) {
      ASSERT_LT(rows.rows[i], xtc_reader_settings_drawer::ROW_COUNT);
      EXPECT_FALSE(seen[rows.rows[i]]);
      seen[rows.rows[i]] = true;
      EXPECT_EQ(xtc_reader_settings_drawer::categoryForRow(rows.rows[i]), category);
    }
  }
  for (const bool found : seen) EXPECT_TRUE(found);
}
