#pragma once

#include <cstdint>

namespace mappedinput {

// A held touch can open a context action before release. Consume the matching
// release tap so one contact can never activate both the hold action and the
// ordinary tap action. The state is per contact and needs no allocation.
class TouchLongPressLatch {
 public:
  void beginContact() { fired_ = false; }

  bool fireOnce(const bool tapCandidate, const uint32_t heldMs, const uint32_t thresholdMs) {
    if (!tapCandidate || fired_ || heldMs < thresholdMs) return false;
    fired_ = true;
    return true;
  }

  bool suppressReleaseTap() {
    if (!fired_) return false;
    fired_ = false;
    return true;
  }

 private:
  bool fired_ = false;
};

}  // namespace mappedinput
