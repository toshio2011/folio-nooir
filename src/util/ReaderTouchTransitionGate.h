#pragma once

// Require a neutral touch frame after Reader touch is enabled or disabled.
// This prevents a contact active during a lock/switch change from being
// reinterpreted as a tap or shortcut on the other side of it.
class ReaderTouchTransitionGate {
 public:
  void arm() { waitingForNeutralFrame = true; }

  void update(const bool touchActivityThisFrame) {
    if (waitingForNeutralFrame && !touchActivityThisFrame) waitingForNeutralFrame = false;
  }

  bool allowsTouch() const { return !waitingForNeutralFrame; }

 private:
  bool waitingForNeutralFrame = false;
};
