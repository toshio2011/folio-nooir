#pragma once

namespace freeink {
struct S3TiltTestState {
  bool present = true;
  bool hasGyroscope = true;
  bool sleepSucceeds = true;
  bool wakeSucceeds = true;
  bool readSucceeds = true;
  unsigned int reads = 0;
  unsigned int wakes = 0;
  unsigned int sleeps = 0;
  float gx = 0;
  float gy = 0;
  float gz = 0;
};

S3TiltTestState& s3TiltTestState();

class Imu {
 public:
  struct Sample {
    float ax = 0;
    float ay = 0;
    float az = 0;
    float gx = 0;
    float gy = 0;
    float gz = 0;
  };

  bool begin() const { return s3TiltTestState().present; }
  bool hasGyroscope() const { return s3TiltTestState().hasGyroscope; }
  bool sleep() const {
    auto& state = s3TiltTestState();
    ++state.sleeps;
    return state.present && state.sleepSucceeds;
  }
  bool wake() const {
    auto& state = s3TiltTestState();
    ++state.wakes;
    return state.present && state.wakeSucceeds;
  }
  bool read(Sample& sample) const {
    auto& state = s3TiltTestState();
    ++state.reads;
    if (!state.present || !state.readSucceeds) return false;
    sample.gx = state.gx;
    sample.gy = state.gy;
    sample.gz = state.gz;
    return true;
  }
};
}  // namespace freeink

using Imu = freeink::Imu;
