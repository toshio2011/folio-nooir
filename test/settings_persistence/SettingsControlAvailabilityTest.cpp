#include <util/SettingsControlAvailability.h>

#include <gtest/gtest.h>

using SettingsControlAvailability::Control;
using SettingsControlAvailability::DeviceCapabilities;

TEST(SettingsControlAvailability, TouchAndNonTouchControlsRemainDeviceSpecific) {
  constexpr DeviceCapabilities x4{false, false};
  constexpr DeviceCapabilities x3{true, true};

  EXPECT_FALSE(SettingsControlAvailability::isAvailable(Control::TouchReaderControls, x4));
  EXPECT_TRUE(SettingsControlAvailability::isAvailable(Control::FrontButtonFollowOrientation, x4));
  EXPECT_TRUE(SettingsControlAvailability::isAvailable(Control::SunlightFadingFix, x4));
  EXPECT_FALSE(SettingsControlAvailability::isAvailable(Control::TiltPageTurn, x4));

  EXPECT_TRUE(SettingsControlAvailability::isAvailable(Control::TouchReaderControls, x3));
  EXPECT_FALSE(SettingsControlAvailability::isAvailable(Control::FrontButtonFollowOrientation, x3));
  EXPECT_FALSE(SettingsControlAvailability::isAvailable(Control::SunlightFadingFix, x3));
  EXPECT_TRUE(SettingsControlAvailability::isAvailable(Control::TiltPageTurn, x3));
}

TEST(SettingsControlAvailability, TouchDeviceWithoutImuKeepsTiltControlHidden) {
  constexpr DeviceCapabilities touchWithoutImu{true, false};
  EXPECT_TRUE(SettingsControlAvailability::isAvailable(Control::TouchReaderControls, touchWithoutImu));
  EXPECT_FALSE(SettingsControlAvailability::isAvailable(Control::TiltPageTurn, touchWithoutImu));
}

