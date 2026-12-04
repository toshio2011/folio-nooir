#pragma once

// A physical two-position switch has a state at boot. Ignore that baseline;
// only a later, debounced change represents a user action.
class SlideSwitchToggle {
 public:
  bool update(const bool on) {
    const bool moved = initialized && on != lastPosition;
    lastPosition = on;
    initialized = true;
    return moved;
  }

 private:
  bool initialized = false;
  bool lastPosition = false;
};
