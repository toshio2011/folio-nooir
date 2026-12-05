#include <util/NooirDeviceProfile.h>

#include <gtest/gtest.h>

using NooirDeviceProfile::Model;

TEST(NooirDeviceProfile, CoversAllFiveModelsWithDistinctHardwareFamilies) {
  ASSERT_EQ(NooirDeviceProfile::kProfiles.size(), 5u);
  EXPECT_TRUE(NooirDeviceProfile::isC3(Model::X3));
  EXPECT_TRUE(NooirDeviceProfile::isC3(Model::OriginalX4));
  EXPECT_FALSE(NooirDeviceProfile::isC3(Model::X4Pro));
  EXPECT_FALSE(NooirDeviceProfile::isC3(Model::X4Classic));
  EXPECT_FALSE(NooirDeviceProfile::isC3(Model::BooxPicco));
}

TEST(NooirDeviceProfile, KeepsC3MemoryAndRendererBoundariesExplicit) {
  for (const auto model : {Model::X3, Model::OriginalX4}) {
    const auto& profile = NooirDeviceProfile::forModel(model);
    EXPECT_FALSE(profile.hasPsram);
    EXPECT_FALSE(profile.nativeFonts);
    EXPECT_TRUE(profile.runtimeSelectable);
  }
}

TEST(NooirDeviceProfile, EnablesS3OnlyMemoryAndNativeFontAdapters) {
  for (const auto model : {Model::X4Pro, Model::X4Classic, Model::BooxPicco}) {
    const auto& profile = NooirDeviceProfile::forModel(model);
    EXPECT_EQ(profile.mcu, NooirDeviceProfile::Mcu::Esp32S3);
    EXPECT_TRUE(profile.hasPsram);
    EXPECT_TRUE(profile.nativeFonts);
    EXPECT_FALSE(profile.runtimeSelectable);
  }
}

TEST(NooirDeviceProfile, KeepsPhysicalButtonNavigationAcrossAllModels) {
  for (const auto& profile : NooirDeviceProfile::kProfiles) {
    EXPECT_TRUE(profile.hasPhysicalButtons);
  }

  for (const auto model : {Model::X3, Model::OriginalX4, Model::X4Classic}) {
    EXPECT_FALSE(NooirDeviceProfile::forModel(model).hasTouchscreen);
  }
}

TEST(NooirDeviceProfile, ExposesOnlyAuditedTouchAndPiccoSensorCapabilities) {
  EXPECT_TRUE(NooirDeviceProfile::forModel(Model::X4Pro).hasTouchscreen);
  EXPECT_FALSE(NooirDeviceProfile::forModel(Model::X4Pro).hasTiltSensor);
  EXPECT_FALSE(NooirDeviceProfile::forModel(Model::X4Pro).hasFunctionSwitch);

  const auto& picco = NooirDeviceProfile::forModel(Model::BooxPicco);
  EXPECT_TRUE(picco.hasTouchscreen);
  EXPECT_TRUE(picco.hasTiltSensor);
  EXPECT_TRUE(picco.hasFunctionSwitch);
}
