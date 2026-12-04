#pragma once

#include <cstdint>

namespace PiccoFunctionSwitchPolicy {

constexpr uint8_t toggleTouchControls(const uint8_t current, const uint8_t touchOn, const uint8_t touchOff) {
  return current == touchOn ? touchOff : touchOn;
}

}  // namespace PiccoFunctionSwitchPolicy
