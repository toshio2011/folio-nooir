#include <gtest/gtest.h>

#include "network/FirmwareWritePolicy.h"

TEST(FirmwareWritePolicy, CompileTimeFlagMatchesProfileConfiguration) {
#if defined(NOOIR_DISABLE_FIRMWARE_FLASHING) && NOOIR_DISABLE_FIRMWARE_FLASHING
  EXPECT_FALSE(firmware_write_policy::kFirmwareWritesEnabled);
#else
  EXPECT_TRUE(firmware_write_policy::kFirmwareWritesEnabled);
#endif
}
