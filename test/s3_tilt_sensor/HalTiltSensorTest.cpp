#include <gtest/gtest.h>

#include "HalTiltSensor.h"
#include "Imu.h"

unsigned long s3TiltTestMillis = 1000;

namespace freeink {
S3TiltTestState& s3TiltTestState() {
  static S3TiltTestState state;
  return state;
}
}  // namespace freeink

namespace {
class HalTiltSensorTest : public ::testing::Test {
 protected:
  void SetUp() override {
    freeink::s3TiltTestState() = {};
    s3TiltTestMillis = 1000;
    sensor.begin();
    ASSERT_TRUE(sensor.isAvailable());
    ASSERT_EQ(1u, freeink::s3TiltTestState().sleeps);
  }

  void pollAfterWake() {
    sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
    ASSERT_EQ(1u, freeink::s3TiltTestState().wakes);
    s3TiltTestMillis += 650;
    sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  }

  HalTiltSensor sensor;
};

struct OrientationCase {
  uint8_t orientation;
  float gx;
  float gy;
  bool expectedForward;
};

class OrientationMappingTest : public HalTiltSensorTest,
                               public ::testing::WithParamInterface<OrientationCase> {};

TEST_P(OrientationMappingTest, MapsTheActiveGyroAxisAndDirectionToPageNavigation) {
  const auto testCase = GetParam();
  auto& state = freeink::s3TiltTestState();
  state.gx = testCase.gx;
  state.gy = testCase.gy;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, testCase.orientation, true);
  s3TiltTestMillis += 650;

  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, testCase.orientation, true);

  EXPECT_EQ(testCase.expectedForward, sensor.wasTiltedForward());
  EXPECT_EQ(!testCase.expectedForward, sensor.wasTiltedBack());
  EXPECT_TRUE(sensor.hadActivity());
  EXPECT_FALSE(sensor.hadActivity());
  EXPECT_EQ(1u, state.reads);
}

INSTANTIATE_TEST_SUITE_P(
    DeviceOrientations, OrientationMappingTest,
    ::testing::Values(OrientationCase{CrossPointOrientation::PORTRAIT, 300.0f, 0.0f, true},
                      OrientationCase{CrossPointOrientation::INVERTED, 300.0f, 0.0f, false},
                      OrientationCase{CrossPointOrientation::LANDSCAPE_CW, 0.0f, 300.0f, false},
                      OrientationCase{CrossPointOrientation::LANDSCAPE_CCW, 0.0f, 300.0f, true}));

TEST_F(HalTiltSensorTest, StaysAsleepOutsideReaderAndAppliesStabilizationAndPollCadence) {
  auto& state = freeink::s3TiltTestState();
  state.gx = 400.0f;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, false);
  EXPECT_EQ(0u, state.wakes);
  EXPECT_EQ(0u, state.reads);
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(1u, state.wakes);
  s3TiltTestMillis += 299;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(0u, state.reads);
  s3TiltTestMillis += 100;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(1u, state.reads);
  EXPECT_FALSE(sensor.wasTiltedForward());
  s3TiltTestMillis += 201;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(2u, state.reads);
  EXPECT_TRUE(sensor.wasTiltedForward());
}

TEST_F(HalTiltSensorTest, LeavesAccelerometerOnlySensorUnavailableAndAsleep) {
  freeink::s3TiltTestState().hasGyroscope = false;
  HalTiltSensor accelerometerOnly;
  accelerometerOnly.begin();
  EXPECT_FALSE(accelerometerOnly.isAvailable());
  EXPECT_EQ(2u, freeink::s3TiltTestState().sleeps);
  accelerometerOnly.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(0u, freeink::s3TiltTestState().wakes);
  EXPECT_EQ(0u, freeink::s3TiltTestState().reads);
}

TEST_F(HalTiltSensorTest, RetriesInitialStandbyFailureOutsideReader) {
  auto& state = freeink::s3TiltTestState();
  state.sleepSucceeds = false;
  HalTiltSensor startupSensor;
  startupSensor.begin();
  ASSERT_TRUE(startupSensor.isAvailable());
  ASSERT_EQ(2u, state.sleeps);  // Fixture sensor plus startupSensor.

  state.sleepSucceeds = true;
  startupSensor.update(CrossPointTiltPageTurn::TILT_OFF, CrossPointOrientation::PORTRAIT, false);
  EXPECT_EQ(3u, state.sleeps);
  EXPECT_EQ(0u, state.wakes);
  EXPECT_EQ(0u, state.reads);
}

TEST_F(HalTiltSensorTest, RetriesReaderWakeFailureWithoutPollingUntilAwake) {
  auto& state = freeink::s3TiltTestState();
  state.wakeSucceeds = false;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(1u, state.wakes);
  EXPECT_EQ(0u, state.reads);

  state.wakeSucceeds = true;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(2u, state.wakes);
  EXPECT_EQ(0u, state.reads);
}

TEST_F(HalTiltSensorTest, DisablingTiltSleepsTheImuAndClearsPendingPageEvents) {
  freeink::s3TiltTestState().gx = 400.0f;
  pollAfterWake();
  ASSERT_TRUE(sensor.wasTiltedForward());

  sensor.update(CrossPointTiltPageTurn::TILT_OFF, CrossPointOrientation::PORTRAIT, true);

  EXPECT_EQ(2u, freeink::s3TiltTestState().sleeps);
  EXPECT_FALSE(sensor.wasTiltedForward());
  EXPECT_FALSE(sensor.wasTiltedBack());
  EXPECT_FALSE(sensor.hadActivity());
}

TEST_F(HalTiltSensorTest, RequiresNeutralPositionBeforeAnotherGesture) {
  auto& state = freeink::s3TiltTestState();
  state.gx = 400.0f;
  pollAfterWake();
  ASSERT_TRUE(sensor.wasTiltedForward());

  s3TiltTestMillis += 650;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_FALSE(sensor.wasTiltedForward());
  EXPECT_FALSE(sensor.wasTiltedBack());

  state.gx = 0.0f;
  s3TiltTestMillis += 50;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  state.gx = -400.0f;
  s3TiltTestMillis += 650;
  sensor.update(CrossPointTiltPageTurn::TILT_NORMAL, CrossPointOrientation::PORTRAIT, true);
  EXPECT_TRUE(sensor.wasTiltedBack());
}
}  // namespace
