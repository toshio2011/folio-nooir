#pragma once
namespace freeink {
struct S3TiltRetryState {
  bool present = true;
  bool hasGyroscope = true;
  bool sleepSucceeds = true;
  bool wakeSucceeds = true;
  bool readSucceeds = true;
  unsigned int sleeps = 0;
  unsigned int wakes = 0;
  unsigned int reads = 0;
};
S3TiltRetryState& s3TiltRetryState();
class Imu {
 public:
  struct Sample {
    float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0;
  };
  bool begin() const { return s3TiltRetryState().present; }
  bool hasGyroscope() const { return s3TiltRetryState().hasGyroscope; }
  bool sleep() const {
    auto& s = s3TiltRetryState();
    ++s.sleeps;
    return s.present && s.sleepSucceeds;
  }
  bool wake() const {
    auto& s = s3TiltRetryState();
    ++s.wakes;
    return s.present && s.wakeSucceeds;
  }
  bool read(Sample&) const {
    auto& s = s3TiltRetryState();
    ++s.reads;
    return s.present && s.readSucceeds;
  }
};
}  // namespace freeink
using Imu = freeink::Imu;
