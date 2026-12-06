#include <gtest/gtest.h>

#include <array>

#include "activities/reader/TxtReaderSettingsDrawerModel.h"

TEST(TxtReaderSettingsDrawer, ContainsOnlyControlsSupportedByPlainText) {
  using txt_reader_settings_drawer::Row;
  EXPECT_EQ(txt_reader_settings_drawer::ROW_COUNT, 15);
  EXPECT_EQ(static_cast<int>(Row::TextDarkness), 6);
  EXPECT_EQ(static_cast<int>(Row::DarkMode), 7);
  EXPECT_EQ(static_cast<int>(Row::StatusBarTop), 8);
  EXPECT_EQ(static_cast<int>(Row::AutoPageTurn), 10);
  EXPECT_EQ(static_cast<int>(Row::PageNote), 11);
  EXPECT_EQ(static_cast<int>(Row::Annotations), 12);
  EXPECT_EQ(static_cast<int>(Row::Presets), 13);
  EXPECT_EQ(static_cast<int>(Row::MoreSettings), 14);
}

TEST(TxtReaderSettingsDrawer, KeepsSelectionAndScrollingBounded) {
  using txt_reader_settings_drawer::clampSelection;
  using txt_reader_settings_drawer::firstVisibleRow;
  EXPECT_EQ(clampSelection(-1), 0);
  EXPECT_EQ(clampSelection(99), txt_reader_settings_drawer::ROW_COUNT - 1);
  EXPECT_EQ(firstVisibleRow(0), 0);
  EXPECT_EQ(firstVisibleRow(3), 0);
  EXPECT_EQ(firstVisibleRow(4), 1);
  EXPECT_EQ(firstVisibleRow(txt_reader_settings_drawer::ROW_COUNT - 1),
            txt_reader_settings_drawer::ROW_COUNT - txt_reader_settings_drawer::VISIBLE_ROWS);
}

TEST(TxtReaderSettingsDrawer, CategorizesEverySupportedRowExactlyOnce) {
  std::array<bool, txt_reader_settings_drawer::ROW_COUNT> seen{};
  for (const auto category : {reader_settings_drawer::Category::Reader, reader_settings_drawer::Category::Display,
                              reader_settings_drawer::Category::Controls}) {
    const auto rows = txt_reader_settings_drawer::rowsForCategory(category);
    ASSERT_NE(rows.rows, nullptr);
    for (int i = 0; i < rows.count; ++i) {
      ASSERT_LT(rows.rows[i], txt_reader_settings_drawer::ROW_COUNT);
      EXPECT_FALSE(seen[rows.rows[i]]);
      seen[rows.rows[i]] = true;
      EXPECT_EQ(txt_reader_settings_drawer::categoryForRow(rows.rows[i]), category);
    }
  }
  for (const bool found : seen) EXPECT_TRUE(found);
}
