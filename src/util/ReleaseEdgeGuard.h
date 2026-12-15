#pragma once

namespace mappedinput {

// Swallow a button release after a modal consumed its press. The release may
// be observed in the same update as the press or may be cleared before the
// next activity update; an idle button means the pending guard can be retired.
class ReleaseEdgeGuard {
 public:
  void arm() { pending_ = true; }

  // Returns true only while consuming the guarded button state. If an edge was
  // lost between frames and the button is already idle, clear the stale guard
  // without blocking unrelated input such as a following touch.
  bool consume(const bool released, const bool pressed) {
    if (!pending_) return false;
    if (released) {
      pending_ = false;
      return true;
    }
    if (pressed) return true;
    pending_ = false;
    return false;
  }

 private:
  bool pending_ = false;
};

}  // namespace mappedinput
