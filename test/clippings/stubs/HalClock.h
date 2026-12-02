#pragma once

#include <cstdint>

class TestHalClock {
 public:
  uint32_t getDateKey() const { return 20261202; }
};

inline TestHalClock halClock;
