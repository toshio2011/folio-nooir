#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>

// Shared policy for touch shortcuts in a Reader. Coordinates passed here are
// already transformed by GfxRenderer to the live logical orientation.
namespace reader_touch_policy {

enum class Action : uint8_t { None, OpenReaderMenu, OpenFrontlightPanel, GoHome };

struct Context {
  bool touchCapable = false;
  bool readerTouchEnabled = false;
  bool frontlightCapable = false;
  bool readerActive = false;
  bool modalActive = false;
  bool drawerOpen = false;
};

struct Bindings {
  bool swipeUpOpensMenu = true;
  bool swipeDownOpensFrontlight = true;
  bool legacyTopSwipeOpensMenu = true;
  bool bottomSwipeReturnsHome = true;
};

inline Action classify(const int startX, const int startY, const int endX, const int endY, const int width,
                       const int height, const Context context, const Bindings bindings = {}) {
  if (!context.touchCapable || !context.readerTouchEnabled || !context.readerActive || context.modalActive ||
      context.drawerOpen || width <= 0 || height <= 0) {
    return Action::None;
  }

  const int dx = endX - startX;
  const int dy = endY - startY;
  const int travel = std::abs(dy);
  const int minimumTravel = std::max(48, height / 12);
  const int crossAxisLimit = std::max(32, width / 10);
  if (travel < minimumTravel || std::abs(dx) > crossAxisLimit) return Action::None;

  const int topEdgeBottom = height / 7;
  const int bottomEdgeTop = height - height / 7;

  // Keep the legacy bottom-edge Home gesture ahead of the new anywhere-up
  // Reader Menu gesture. Each physical swipe can therefore trigger one action.
  if (dy < 0 && bindings.bottomSwipeReturnsHome && startY >= bottomEdgeTop) return Action::GoHome;
  if (dy < 0 && bindings.swipeUpOpensMenu) return Action::OpenReaderMenu;

  // Preserve Nooir's existing top-edge menu shortcut. Other downward swipes
  // can open the capability-gated frontlight panel.
  if (dy > 0 && bindings.legacyTopSwipeOpensMenu && startY < topEdgeBottom) return Action::OpenReaderMenu;
  if (dy > 0 && bindings.swipeDownOpensFrontlight && context.frontlightCapable) {
    return Action::OpenFrontlightPanel;
  }
  return Action::None;
}

}  // namespace reader_touch_policy
