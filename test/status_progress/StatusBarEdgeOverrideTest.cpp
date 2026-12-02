#include <gtest/gtest.h>

#include "util/StatusBarEdgeOverride.h"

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

}  // namespace
