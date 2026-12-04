#pragma once

namespace SettingsControlAvailability {

// Capability groups describe controls whose visibility depends on hardware.
// Persistence deliberately does not consult this policy: all model fields are
// stored on every profile so switching models never drops an existing value.
enum class Control {
  Common,
  TouchReaderControls,
  TouchReaderGestures,
  FrontButtonFollowOrientation,
  SunlightFadingFix,
  TiltPageTurn,
};

struct DeviceCapabilities {
  bool touch;
  bool tiltSensor;
};

constexpr bool isAvailable(const Control control, const DeviceCapabilities device) {
  switch (control) {
    case Control::TouchReaderControls: return device.touch;
    case Control::TouchReaderGestures: return device.touch;
    case Control::FrontButtonFollowOrientation:
    case Control::SunlightFadingFix: return !device.touch;
    case Control::TiltPageTurn: return device.tiltSensor;
    case Control::Common: return true;
  }
  return false;
}

}  // namespace SettingsControlAvailability
