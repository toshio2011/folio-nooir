#include "util/UiDarkModePolicy.h"

#include <gtest/gtest.h>

TEST(UiDarkModePolicy, DisabledPreferenceKeepsInteractiveUiLight) {
  EXPECT_FALSE(ui_dark_mode_policy::shouldInvertInteractiveUi(false, false, false));
}

TEST(UiDarkModePolicy, EnabledPreferenceInvertsInteractiveMenusAndSettings) {
  EXPECT_TRUE(ui_dark_mode_policy::shouldInvertInteractiveUi(true, false, false));
}

TEST(UiDarkModePolicy, ReaderAndSleepUseTheirIndependentPalettes) {
  EXPECT_FALSE(ui_dark_mode_policy::shouldInvertInteractiveUi(true, true, false));
  EXPECT_FALSE(ui_dark_mode_policy::shouldInvertInteractiveUi(true, false, true));
}
