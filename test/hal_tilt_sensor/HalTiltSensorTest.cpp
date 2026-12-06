#include <gtest/gtest.h>

#include "HalTiltSensor.h"
#include "util/SlideSwitchToggle.h"

unsigned long g_tiltSensorTestMillis = 0;
unsigned Imu::beginCalls = 0;
unsigned Imu::readCalls = 0;
unsigned Imu::sleepCalls = 0;
unsigned Imu::wakeCalls = 0;
bool Imu::available = true;
bool Imu::gyroscope = true;
bool Imu::sleepSucceeds = true;
bool Imu::asleep = true;
Imu::Sample Imu::sample{};

bool Imu::begin() {
  ++beginCalls;
  return available;
}
bool Imu::hasGyroscope() const { return gyroscope; }
bool Imu::read(Sample& out) {
  ++readCalls;
  out = sample;
  return true;
}
bool Imu::sleep() {
  ++sleepCalls;
  if (!sleepSucceeds) {
    asleep = false;
    return false;
  }
  asleep = true;
  return true;
}
bool Imu::wake() {
  ++wakeCalls;
  asleep = false;
  return true;
}
void Imu::reset() {
  beginCalls = readCalls = sleepCalls = wakeCalls = 0;
  available = gyroscope = sleepSucceeds = true;
  asleep = true;
  sample = {};
  g_tiltSensorTestMillis = 0;
}
void Imu::setAvailable(const bool value) { available = value; }
void Imu::setGyroscope(const bool value) { gyroscope = value; }
void Imu::setSleepSucceeds(const bool value) { sleepSucceeds = value; }
void Imu::setSample(const float gx, const float gy, const float gz) { sample = {0, 0, 0, gx, gy, gz}; }

namespace {
constexpr uint8_t kEnabled = CrossPointTiltPageTurn::TILT_NORMAL;

bool trigger(const uint8_t orientation, const uint8_t mode, const float gx, const float gy) {
  Imu::reset();
  HalTiltSensor sensor;
  sensor.begin();
  sensor.update(mode, orientation, true);  // wake and start stabilization
  Imu::setSample(gx, gy, 0);
  g_tiltSensorTestMillis = 300;
  sensor.update(mode, orientation, true);
  g_tiltSensorTestMillis = 600;
  sensor.update(mode, orientation, true);
  const bool forward = sensor.wasTiltedForward();
  const bool backward = sensor.wasTiltedBack();
  return forward && !backward;
}
}  // namespace

TEST(HalTiltSensor, StaysAsleepOutsideReaderAndWakesOnlyForEnabledReader) {
  Imu::reset();
  HalTiltSensor sensor;
  sensor.begin();
  EXPECT_TRUE(sensor.isAvailable());
  EXPECT_TRUE(Imu::asleep);

  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, false);
  EXPECT_TRUE(Imu::asleep);
  EXPECT_EQ(Imu::wakeCalls, 0u);
  EXPECT_EQ(Imu::readCalls, 0u);

  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_FALSE(Imu::asleep);
  EXPECT_EQ(Imu::wakeCalls, 1u);

  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, false);
  EXPECT_TRUE(Imu::asleep);
  EXPECT_EQ(Imu::sleepCalls, 2u);
  EXPECT_EQ(Imu::readCalls, 0u);
}

TEST(HalTiltSensor, RequiresGyroscopeAndLeavesAccelerometerOnlyPartAsleep) {
  Imu::reset();
  Imu::setGyroscope(false);
  HalTiltSensor sensor;
  sensor.begin();
  EXPECT_FALSE(sensor.isAvailable());
  EXPECT_TRUE(Imu::asleep);
  EXPECT_EQ(Imu::sleepCalls, 1u);
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_EQ(Imu::wakeCalls, 0u);
}

TEST(HalTiltSensor, RetriesStartupStandbyFailureWhileTiltIsDisabled) {
  Imu::reset();
  Imu::setSleepSucceeds(false);
  HalTiltSensor sensor;
  sensor.begin();
  ASSERT_TRUE(sensor.isAvailable());
  EXPECT_FALSE(Imu::asleep);
  ASSERT_EQ(Imu::sleepCalls, 1u);

  Imu::setSleepSucceeds(true);
  sensor.update(CrossPointTiltPageTurn::TILT_OFF, CrossPointOrientation::PORTRAIT, false);
  EXPECT_TRUE(Imu::asleep);
  EXPECT_EQ(Imu::sleepCalls, 2u);
  EXPECT_EQ(Imu::wakeCalls, 0u);
  EXPECT_EQ(Imu::readCalls, 0u);
}

TEST(HalTiltSensor, MapsDirectionThroughAllFourOrientations) {
  EXPECT_TRUE(trigger(CrossPointOrientation::PORTRAIT, kEnabled, 300, 0));
  EXPECT_FALSE(trigger(CrossPointOrientation::PORTRAIT, CrossPointTiltPageTurn::TILT_INVERTED, 300, 0));
  EXPECT_FALSE(trigger(CrossPointOrientation::INVERTED, kEnabled, 300, 0));
  EXPECT_FALSE(trigger(CrossPointOrientation::LANDSCAPE_CW, kEnabled, 0, 300));
  EXPECT_TRUE(trigger(CrossPointOrientation::LANDSCAPE_CCW, kEnabled, 0, 300));
}

TEST(HalTiltSensor, HeldTiltProducesOneConsumableEventUntilNeutralRearm) {
  Imu::reset();
  HalTiltSensor sensor;
  sensor.begin();
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  Imu::setSample(320, 0, 0);
  g_tiltSensorTestMillis = 300;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  g_tiltSensorTestMillis = 600;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_TRUE(sensor.wasTiltedForward());
  EXPECT_FALSE(sensor.wasTiltedForward());

  g_tiltSensorTestMillis = 1200;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_FALSE(sensor.wasTiltedForward());

  Imu::setSample(0, 0, 0);
  g_tiltSensorTestMillis = 1250;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  Imu::setSample(320, 0, 0);
  g_tiltSensorTestMillis = 1300;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_TRUE(sensor.wasTiltedForward());
}

TEST(HalTiltSensor, DisableOrReaderExitClearsQueuedEventsAndRequiresFreshWake) {
  Imu::reset();
  HalTiltSensor sensor;
  sensor.begin();
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  Imu::setSample(320, 0, 0);
  g_tiltSensorTestMillis = 300;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  g_tiltSensorTestMillis = 600;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_TRUE(sensor.hadActivity());

  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, false);
  EXPECT_TRUE(Imu::asleep);
  EXPECT_FALSE(sensor.wasTiltedForward());
  EXPECT_FALSE(sensor.hadActivity());

  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_FALSE(Imu::asleep);
  EXPECT_EQ(Imu::readCalls, 2u);  // Only the first wake's two post-stabilization polls.
}

TEST(HalTiltSensor, HeldTiltAcrossReaderSleepWakeDoesNotDuplicateTurn) {
  Imu::reset();
  HalTiltSensor sensor;
  sensor.begin();
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  Imu::setSample(320, 0, 0);
  g_tiltSensorTestMillis = 300;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  g_tiltSensorTestMillis = 600;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_TRUE(sensor.wasTiltedForward());

  g_tiltSensorTestMillis = 650;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, false);
  EXPECT_TRUE(Imu::asleep);
  g_tiltSensorTestMillis = 700;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_FALSE(Imu::asleep);

  g_tiltSensorTestMillis = 1000;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_FALSE(sensor.wasTiltedForward());

  Imu::setSample(0, 0, 0);
  g_tiltSensorTestMillis = 1250;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  Imu::setSample(320, 0, 0);
  g_tiltSensorTestMillis = 1350;
  sensor.update(kEnabled, CrossPointOrientation::PORTRAIT, true);
  EXPECT_TRUE(sensor.wasTiltedForward());
}

TEST(PiccoFunctionSwitch, UsesBootPositionAsBaselineAndTriggersOnlyOnLaterEdges) {
  SlideSwitchToggle toggle;
  EXPECT_FALSE(toggle.update(false));
  EXPECT_FALSE(toggle.update(false));
  EXPECT_TRUE(toggle.update(true));
  EXPECT_FALSE(toggle.update(true));
  EXPECT_TRUE(toggle.update(false));
}
