#pragma once

class HalGPIO {
 public:
  explicit HalGPIO(const bool isX3) : isX3_(isX3) {}
  bool deviceIsX3() const { return isX3_; }

 private:
  bool isX3_;
};
