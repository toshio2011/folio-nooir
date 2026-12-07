#include <gtest/gtest.h>

#include "HalTiltSensor.h"
#include "Imu.h"

unsigned long s3TiltRetryMillis = 1000;
namespace freeink {
S3TiltRetryState& s3TiltRetryState() {
  static S3TiltRetryState state;
  return state;
}
}  // namespace freeink

TEST(S3TiltRetryTest, RetriesStartupStandbyFailureWhileTiltIsDisabled) {
  auto& state = freeink::s3TiltRetryState();
  state = {};
  state.sleepSucceeds = false;
  HalTiltSensor sensor;
  sensor.begin();
  ASSERT_TRUE(sensor.isAvailable());
  ASSERT_EQ(1u, state.sleeps);

  state.sleepSucceeds = true;
  sensor.update(CrossPointTiltPageTurn::TILT_OFF, CrossPointOrientation::PORTRAIT, false);
  EXPECT_EQ(2u, state.sleeps);
  EXPECT_EQ(0u, state.wakes);
  EXPECT_EQ(0u, state.reads);
}

TEST(S3TiltRetryTest, RetriesWakeFailureWithoutPollingUntilWakeSucceeds) {
  auto& state = freeink::s3TiltRetryState();
  state = {};
  HalTiltSensor sensor;
  sensor.begin();
  ASSERT_EQ(1u, state.sleeps);

  state.wakeSucceeds = false;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(1u, state.wakes);
  EXPECT_EQ(0u, state.reads);

  state.wakeSucceeds = true;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(2u, state.wakes);
  EXPECT_EQ(0u, state.reads);
}

TEST(S3TiltRetryTest, RejectsAccelerometerOnlyPartsForTilt) {
  auto& state = freeink::s3TiltRetryState();
  state = {};
  state.hasGyroscope = false;
  HalTiltSensor sensor;
  sensor.begin();

  EXPECT_FALSE(sensor.isAvailable());
  EXPECT_EQ(1u, state.sleeps);
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(0u, state.wakes);
  EXPECT_EQ(0u, state.reads);
}

TEST(S3TiltRetryTest, DoesNotWakeTiltSensorOutsideReader) {
  auto& state = freeink::s3TiltRetryState();
  state = {};
  HalTiltSensor sensor;
  sensor.begin();
  ASSERT_TRUE(sensor.isAvailable());

  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, false);
  EXPECT_EQ(0u, state.wakes);
  EXPECT_EQ(0u, state.reads);

  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(1u, state.wakes);
  EXPECT_EQ(0u, state.reads);
}
