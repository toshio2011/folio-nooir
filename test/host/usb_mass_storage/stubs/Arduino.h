#pragma once
#include <cstdint>
#include <cstdio>
#include "test_state.h"
inline void delay(uint32_t ms) { usb_test::delays += ms; }
class UsbTestSerial {
 public:
  explicit operator bool() const { return true; }
  int printf(const char*, ...) const { return 0; }
};
inline UsbTestSerial Serial;
