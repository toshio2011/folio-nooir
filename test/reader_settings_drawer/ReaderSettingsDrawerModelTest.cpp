#include <gtest/gtest.h>

#include <array>
#include <limits>
#include <tuple>
#include <utility>

#include "activities/reader/ReaderOverlayGeometry.h"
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

TEST(ReaderSettingsDrawerLayout, FitsScaledFontsInPortraitAndLandscape) {
  using reader_settings_drawer::geometryFor;
  for (const auto [width, height] : {std::pair{480, 800}, std::pair{800, 480}}) {
    for (const int uiLineHeight : {8, 10, 14}) {  // UI scale roles: 80%, 100%, and 120%.
      const auto geometry = geometryFor(height, uiLineHeight, 8, false, reader_settings_drawer::ROW_COUNT, width);
      const int targetPercent = height > width ? 50 : 65;
      EXPECT_GE(geometry.rowHeight, uiLineHeight + 7);
      EXPECT_GE(geometry.headerHeight, uiLineHeight + 7);
      EXPECT_LE(geometry.panelHeight * 100, height * targetPercent);
      EXPECT_GE(geometry.top, 0);
      EXPECT_LE(geometry.top + geometry.panelHeight, height);
      EXPECT_EQ(geometry.visibleRowAt(geometry.rowTop(0)), 0);
      EXPECT_EQ(geometry.visibleRowAt(geometry.rowTop(geometry.visibleRows - 1)), geometry.visibleRows - 1);
      EXPECT_LE(geometry.rowsTop() + geometry.visibleRows * geometry.rowStep() - geometry.rowGap,
                geometry.top + geometry.panelHeight - geometry.hintHeight - 8);
    }
  }
}

TEST(ReaderSettingsDrawerLayout, LeavesTheReadingPageVisibleAboveEveryProfileDrawer) {
  using reader_settings_drawer::geometryFor;
  for (const auto [width, height] :
       {std::pair{480, 800}, std::pair{800, 480}, std::pair{528, 792}, std::pair{792, 528}}) {
    for (const bool touch : {false, true}) {
      for (const int lineHeight : {8, 10, 14}) {
        const auto geometry =
            geometryFor(height, lineHeight, lineHeight, touch, touch ? 7 : reader_settings_drawer::ROW_COUNT, width);
        const int targetPercent = height > width ? 50 : 65;
        EXPECT_GT(geometry.top, 0);
        EXPECT_LE(geometry.panelHeight * 100, height * targetPercent);
        EXPECT_GE(geometry.visibleRows, 1);
        EXPECT_LE(geometry.top + geometry.panelHeight, height);
        EXPECT_LE(geometry.rowsTop() + geometry.visibleRows * geometry.rowStep() - geometry.rowGap,
                  geometry.top + geometry.panelHeight - geometry.hintHeight);
      }
    }
  }
}

TEST(ReaderSettingsDrawerLayout, LeavesHeaderAndNavigationHintOutsideTouchRows) {
  const auto geometry = reader_settings_drawer::geometryFor(480, 14, 10, true, 7, 800);
  EXPECT_EQ(geometry.visibleRowAt(geometry.top), -1);
  EXPECT_EQ(geometry.visibleRowAt(geometry.top + geometry.handleHeight + geometry.tabHeight - 1), -1);
  EXPECT_EQ(geometry.visibleRowAt(geometry.rowsTop() - 1), -1);
  const int rowBottom = geometry.rowTop(geometry.visibleRows - 1) + geometry.rowHeight;
  EXPECT_EQ(geometry.visibleRowAt(rowBottom), -1);
  EXPECT_EQ(geometry.visibleRowAt(geometry.top + geometry.panelHeight - 1), -1);
  EXPECT_GE(geometry.visibleRows, 1);
  EXPECT_LE(geometry.visibleRows, 4);
}

TEST(ReaderSettingsDrawerLayout, RetainsCategoryTabSpaceForButtonProfiles) {
  const auto geometry = reader_settings_drawer::geometryFor(792, 10, 8, false, reader_settings_drawer::ROW_COUNT, 528);
  EXPECT_EQ(52, geometry.tabHeight);
  EXPECT_GT(geometry.rowsTop(), geometry.top + geometry.tabHeight);
  EXPECT_GE(geometry.visibleRows, 1);
  EXPECT_LE(geometry.top + geometry.panelHeight, 792);
}

TEST(ReaderSettingsDrawerLayout, KeepsFourLandscapeRowsVisibleWithLargeUiMetrics) {
  const auto geometry = reader_settings_drawer::geometryFor(480, 24, 24, false, reader_settings_drawer::ROW_COUNT, 800);
  EXPECT_EQ(52, geometry.tabHeight);
  EXPECT_GE(geometry.visibleRows, 4);
  EXPECT_LE(geometry.rowsTop() + geometry.visibleRows * geometry.rowStep() - geometry.rowGap,
            geometry.top + geometry.panelHeight - geometry.hintHeight - 8);
}

TEST(ReaderSettingsDrawerLayout, TouchSheetFitsPortraitAndLandscapeAtUiScaleExtremes) {
  for (const int height : {800, 480}) {
    for (const int lineHeight : {8, 10, 14}) {
      const auto geometry =
          reader_settings_drawer::geometryFor(height, lineHeight, lineHeight, true, 7, height == 800 ? 480 : 800);
      EXPECT_GE(geometry.visibleRows, 1);
      EXPECT_LE(geometry.visibleRows, 4);
      EXPECT_GE(geometry.top, 0);
      EXPECT_LE(geometry.top + geometry.panelHeight, height);
      EXPECT_EQ(geometry.visibleRowAt(geometry.rowTop(0)), 0);
      EXPECT_EQ(geometry.visibleRowAt(geometry.rowTop(geometry.visibleRows - 1)), geometry.visibleRows - 1);
      EXPECT_EQ(geometry.visibleRowAt(geometry.top + geometry.panelHeight - 1), -1);
    }
  }
}

TEST(ReaderActionMenuOverlay, KeepsTheReaderPageVisibleAcrossDeviceOrientations) {
  for (const auto& [screenY, screenHeight, landscape] :
       {std::tuple{0, 800, false}, std::tuple{0, 480, true}, std::tuple{14, 792, false}, std::tuple{14, 528, true}}) {
    const auto geometry = reader_overlay::geometryFor(screenY, screenHeight, 16, 48, 38, 10, 40, landscape);
    EXPECT_GT(geometry.top, screenY);
    EXPECT_LE(geometry.top + geometry.height, screenY + screenHeight);
    EXPECT_LE(geometry.height * 100, screenHeight * (landscape ? 65 : 50));
    EXPECT_GT(geometry.contentTop, geometry.top);
    EXPECT_GT(geometry.contentHeight, 0);
    EXPECT_LE(geometry.contentTop + geometry.contentHeight, screenY + screenHeight - 50);
  }
}

TEST(ReaderActionMenuOverlay, UsesCompactFooterForInvertedPortraitButtons) {
  EXPECT_TRUE(reader_overlay::needsCompactButtonFooter(true, false, false));
  EXPECT_FALSE(reader_overlay::needsCompactButtonFooter(false, false, false));
  EXPECT_FALSE(reader_overlay::needsCompactButtonFooter(true, false, true));
  EXPECT_TRUE(reader_overlay::needsCompactButtonFooter(false, true, false));
}

TEST(ReaderActionMenuOverlay, UsesCompactFooterAtLargeUiScale) {
  EXPECT_TRUE(reader_overlay::needsCompactButtonFooter(false, false, false, true));
  EXPECT_FALSE(reader_overlay::needsCompactButtonFooter(false, false, false, false));
  EXPECT_FALSE(reader_overlay::needsCompactButtonFooter(false, false, true, true));
}

TEST(ReaderSettingsDrawerCategories, KeepsEveryEpubRowInOneCategory) {
  std::array<bool, reader_settings_drawer::ROW_COUNT> seen{};
  for (const auto category : {reader_settings_drawer::Category::Reader, reader_settings_drawer::Category::Display,
                              reader_settings_drawer::Category::Controls}) {
    const auto rows = reader_settings_drawer::rowsForCategory(category);
    ASSERT_NE(rows.rows, nullptr);
    ASSERT_GT(rows.count, 0);
    for (int i = 0; i < rows.count; ++i) {
      const int row = rows.rows[i];
      ASSERT_GE(row, 0);
      ASSERT_LT(row, reader_settings_drawer::ROW_COUNT);
      EXPECT_FALSE(seen[row]);
      seen[row] = true;
      EXPECT_EQ(reader_settings_drawer::categoryForRow(row), category);
    }
  }
  for (const bool found : seen) EXPECT_TRUE(found);
}

TEST(ReaderSettingsDebounce, ReschedulesUntilTheQuietPeriodExpires) {
  reader_settings_drawer::DebouncedAction action(reader_settings_drawer::SETTINGS_RELAYOUT_DEBOUNCE_MS);
  action.schedule(100);
  EXPECT_FALSE(action.takeIfDue(279));
  action.schedule(200);
  EXPECT_FALSE(action.takeIfDue(379));
  EXPECT_TRUE(action.takeIfDue(380));
  EXPECT_FALSE(action.takeIfDue(381));
}

TEST(ReaderSettingsDebounce, FlushConsumesOnePendingAction) {
  reader_settings_drawer::DebouncedAction action(reader_settings_drawer::SETTINGS_SAVE_DEBOUNCE_MS);
  action.schedule(10);
  EXPECT_TRUE(action.takePending());
  EXPECT_FALSE(action.takePending());
}

TEST(ReaderSettingsDebounce, HandlesMillisCounterWraparound) {
  reader_settings_drawer::DebouncedAction action(20);
  action.schedule(std::numeric_limits<uint32_t>::max() - 10u);
  EXPECT_FALSE(action.takeIfDue(8));
  EXPECT_TRUE(action.takeIfDue(9));
}

TEST(ReaderSettingsDrawerTransitions, CoversEveryCategoryPairAndRestoresShrunkPanels) {
  using reader_settings_drawer::Category;
  using reader_settings_drawer::geometryFor;
  using reader_settings_drawer::requiresUnderlyingPageRestore;
  const std::array<Category, 3> categories{Category::Reader, Category::Display, Category::Controls};

  for (const auto [width, height] : {std::pair{480, 800}, std::pair{800, 480}}) {
    std::array<std::array<bool, 3>, 3> visited{};
    for (size_t from = 0; from < categories.size(); ++from) {
      const auto previousRows = reader_settings_drawer::rowsForCategory(categories[from]);
      const auto previous = geometryFor(height, 14, 10, true, previousRows.count, width);
      for (size_t to = 0; to < categories.size(); ++to) {
        const auto nextRows = reader_settings_drawer::rowsForCategory(categories[to]);
        const auto next = geometryFor(height, 14, 10, true, nextRows.count, width);
        visited[from][to] = true;
        const bool shrinks = next.top > previous.top;
        EXPECT_EQ(requiresUnderlyingPageRestore(previous, next), shrinks)
            << "transition " << from << " -> " << to << " at " << width << "x" << height;
      }
    }
    for (const auto& row : visited) {
      for (const bool tested : row) EXPECT_TRUE(tested);
    }
    const auto displayRows = reader_settings_drawer::rowsForCategory(Category::Display);
    const auto controlsRows = reader_settings_drawer::rowsForCategory(Category::Controls);
    const auto display = geometryFor(height, 14, 10, true, displayRows.count, width);
    const auto controls = geometryFor(height, 14, 10, true, controlsRows.count, width);
    EXPECT_TRUE(requiresUnderlyingPageRestore(display, controls));
    EXPECT_FALSE(requiresUnderlyingPageRestore(controls, display));
  }
}
