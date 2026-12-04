#pragma once

class TestHalClock {
 public:
  bool hasUsableTime() const { return true; }
};

inline TestHalClock halClock;
