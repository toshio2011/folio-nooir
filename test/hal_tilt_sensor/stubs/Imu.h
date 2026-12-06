#pragma once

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

  bool begin();
  bool hasGyroscope() const;
  bool read(Sample& sample);
  bool sleep();
  bool wake();

  static void reset();
  static void setAvailable(bool value);
  static void setGyroscope(bool value);
  static void setSleepSucceeds(bool value);
  static void setSample(float gx, float gy, float gz);
  static unsigned beginCalls;
  static unsigned readCalls;
  static unsigned sleepCalls;
  static unsigned wakeCalls;
  static bool available;
  static bool gyroscope;
  static bool sleepSucceeds;
  static bool asleep;
  static Sample sample;
};
