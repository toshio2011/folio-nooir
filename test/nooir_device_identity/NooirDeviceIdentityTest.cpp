#include <gtest/gtest.h>

#include "NooirDeviceIdentity.h"

TEST(NooirDeviceIdentity, PiccoProfileReportsPiccoWithoutX3Probe) {
  const HalGPIO x3PinState{true};
  const HalGPIO x4PinState{false};

  EXPECT_EQ(nooir::device_identity::currentModel(x3PinState), nooir::device_identity::Model::Picco);
  EXPECT_EQ(nooir::device_identity::currentModel(x4PinState), nooir::device_identity::Model::Picco);
  EXPECT_STREQ(nooir::device_identity::statusName(nooir::device_identity::currentModel(x4PinState)), "Picco");
}
