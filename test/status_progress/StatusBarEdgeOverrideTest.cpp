#include <gtest/gtest.h>

#include "util/StatusBarEdgeOverride.h"
#include "util/StatusBarSettingsModel.h"

namespace {

TEST(StatusBarEdgeOverrides, InheritPreservesTheSharedSetting) {
  EXPECT_TRUE(status_bar_edge_override::resolveVisibility(2, true));
  EXPECT_FALSE(status_bar_edge_override::resolveVisibility(2, false));
  EXPECT_EQ(status_bar_edge_override::resolveMode(2, 1, 0, 2), 1);
  EXPECT_EQ(status_bar_edge_override::resolveMode(2, 0, 0, 2), 0);
}

TEST(StatusBarEdgeOverrides, HideAndShowAreIndependentPerEdge) {
  EXPECT_FALSE(status_bar_edge_override::resolveVisibility(0, true));
  EXPECT_TRUE(status_bar_edge_override::resolveVisibility(1, false));
}

TEST(StatusBarEdgeOverrides, ShowRetainsConfiguredModeOrUsesSafeVisibleFallback) {
  EXPECT_EQ(status_bar_edge_override::resolveMode(1, 2, 0, 1), 2);
  EXPECT_EQ(status_bar_edge_override::resolveMode(1, 0, 0, 1), 1);
}

TEST(StatusBarEdgeOverrides, InvalidStoredValuesFallBackToSharedSettings) {
  EXPECT_TRUE(status_bar_edge_override::resolveVisibility(255, true));
  EXPECT_EQ(status_bar_edge_override::resolveMode(255, 2, 0, 1), 2);
}

TEST(StatusBarSettingsModel, PreservesValidOptions) {
  EXPECT_EQ(0, status_bar_settings_model::normalizeOption(0, 3, 2));
  EXPECT_EQ(1, status_bar_settings_model::normalizeOption(1, 3, 2));
  EXPECT_EQ(2, status_bar_settings_model::normalizeOption(2, 3, 2));
}

TEST(StatusBarSettingsModel, InvalidStoredOptionUsesTheFieldFallback) {
  EXPECT_EQ(1, status_bar_settings_model::normalizeOption(255, 3, 1));
  EXPECT_EQ(2, status_bar_settings_model::normalizeOption(255, 3, 2));
}

}  // namespace
