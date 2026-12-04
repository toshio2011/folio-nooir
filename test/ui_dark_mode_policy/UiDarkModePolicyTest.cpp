#include "util/UiDarkModePolicy.h"

#include <gtest/gtest.h>

TEST(UiDarkModePolicy, DisabledPreferenceKeepsInteractiveUiLight) {
  EXPECT_FALSE(ui_dark_mode_policy::darkModeForActivity(false, false, false, false));
}

TEST(UiDarkModePolicy, EnabledPreferenceInvertsInteractiveMenusAndSettings) {
  EXPECT_TRUE(ui_dark_mode_policy::darkModeForActivity(true, false, false, false));
}

TEST(UiDarkModePolicy, ReaderAndSleepUseTheirIndependentPalettes) {
  EXPECT_TRUE(ui_dark_mode_policy::darkModeForActivity(false, true, true, false));
  EXPECT_FALSE(ui_dark_mode_policy::darkModeForActivity(true, false, true, false));
  EXPECT_FALSE(ui_dark_mode_policy::darkModeForActivity(true, true, false, true));
}
