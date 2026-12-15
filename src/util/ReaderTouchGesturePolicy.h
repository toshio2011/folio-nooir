#pragma once

#include <cstdint>

namespace ReaderTouchGesturePolicy {

enum class Action : uint8_t { None, FrontlightPanel, ReaderMenu };

struct Directions {
  bool previous;
  bool next;
  friend constexpr bool operator==(const Directions&, const Directions&) = default;
};

constexpr int magnitude(const int value) { return value < 0 ? -value : value; }

constexpr bool touchActivityCanInterruptReader(const bool readerTouchEnabled, const bool touchActivity) {
  return readerTouchEnabled && touchActivity;
}

// Multiple input sources may report the same page-turn direction in one
// frame. Coalesce that to one action; cancel an opposing pair to avoid an
// unpredictable double turn when touch, tilt or a button arrives together.
constexpr Directions coalescePageTurn(const bool previous, const bool next, const bool touchPrevious,
                                     const bool touchNext) {
  const bool mergedPrevious = previous || touchPrevious;
  const bool mergedNext = next || touchNext;
  if (mergedPrevious && mergedNext) return {false, false};
  return {mergedPrevious, mergedNext};
}

// Reader swipe shortcuts use logical screen coordinates. Existing top-edge menu
// behavior can retain its band per format, and bottom-up always reserves the
// existing Home gesture. Other vertical swipes route to the configured action.
constexpr Action classify(const bool touchAvailable, const bool readerTouchEnabled, const bool modalOwnsInput,
                          const bool physicalInputThisFrame, const bool preserveTopEdgeMenu,
                          const bool frontlightShortcutEnabled,
                          const bool menuShortcutEnabled, const int sx, const int sy, const int ex, const int ey,
                          const int width, const int height) {
  if (!touchAvailable || !readerTouchEnabled || modalOwnsInput || physicalInputThisFrame || width <= 0 || height <= 0)
    return Action::None;

  const int dx = ex - sx;
  const int dy = ey - sy;
  if (magnitude(dy) <= magnitude(dx)) return Action::None;

  const int topEdge = height * 14 / 100;
  const int bottomEdge = height - topEdge;
  const int minimumTravel = height / 10 > 48 ? height / 10 : 48;
  if (magnitude(dy) < minimumTravel) return Action::None;
  if (dy > 0) {
    if (preserveTopEdgeMenu && sy <= topEdge) return Action::None;  // Keep Nooir's existing edge menu.
    return frontlightShortcutEnabled ? Action::FrontlightPanel : Action::None;
  }
  if (sy >= bottomEdge) return Action::None;  // Preserve the existing bottom-edge Home gesture.
  return menuShortcutEnabled ? Action::ReaderMenu : Action::None;
}

}  // namespace ReaderTouchGesturePolicy
