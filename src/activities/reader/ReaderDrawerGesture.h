#pragma once

#include <cstdint>

// Input-only policy for the future Pro Reader drawer adapter. This classifies
// a completed logical-coordinate swipe; it owns no actions, settings, animation,
// persistence, or rendering state. Classic callers must pass touchSupported=false.
namespace reader_drawer {

enum class Edge : std::uint8_t { Left, Right };
enum class GestureAction : std::uint8_t { None, Open, Dismiss };

struct Swipe {
  int startX;
  int startY;
  int endX;
  int endY;
};

constexpr int kDefaultEdgeWidth = 24;
constexpr int kDefaultMinimumTravel = 56;
constexpr int kDefaultCrossAxisLimit = 80;

constexpr GestureAction classifySwipe(const bool touchSupported, const bool touchControlsEnabled,
                                      const bool drawerOpen, const Edge edge, const int screenWidth,
                                      const int drawerWidth, const Swipe swipe,
                                      const int edgeWidth = kDefaultEdgeWidth,
                                      const int minimumTravel = kDefaultMinimumTravel,
                                      const int crossAxisLimit = kDefaultCrossAxisLimit) {
  if (!touchSupported || !touchControlsEnabled || screenWidth <= 0 || drawerWidth <= 0 ||
      drawerWidth > screenWidth || edgeWidth <= 0 || minimumTravel <= 0 || crossAxisLimit < 0 ||
      swipe.startX < 0 || swipe.startX >= screenWidth || swipe.endX < 0 || swipe.endX >= screenWidth) {
    return GestureAction::None;
  }

  const std::int32_t dx = static_cast<std::int32_t>(swipe.endX) - swipe.startX;
  const std::int32_t dy = static_cast<std::int32_t>(swipe.endY) - swipe.startY;
  const std::int32_t absDy = dy < 0 ? -dy : dy;
  if (absDy > crossAxisLimit) return GestureAction::None;

  if (edge == Edge::Left) {
    if (!drawerOpen && swipe.startX < edgeWidth && dx >= minimumTravel && swipe.endX < drawerWidth) {
      return GestureAction::Open;
    }
    if (drawerOpen && swipe.startX < drawerWidth && dx <= -minimumTravel) {
      return GestureAction::Dismiss;
    }
  } else {
    if (!drawerOpen && swipe.startX >= screenWidth - edgeWidth && dx <= -minimumTravel &&
        swipe.endX >= screenWidth - drawerWidth) {
      return GestureAction::Open;
    }
    if (drawerOpen && swipe.startX >= screenWidth - drawerWidth && dx >= minimumTravel) {
      return GestureAction::Dismiss;
    }
  }

  return GestureAction::None;
}

}  // namespace reader_drawer
