#pragma once

#include <algorithm>

namespace reader_overlay {

struct Geometry {
  int top = 0;
  int height = 0;
  int contentTop = 0;
  int contentHeight = 0;
};

// Keep reader menus as overlays so the current page remains visible. Match
// CrossInk's adaptive sheet proportions while retaining enough room for the
// existing paginated action list and device navigation hints.
inline Geometry geometryFor(const int screenY, const int screenHeight, const int topPadding, const int headerHeight,
                            const int subHeaderHeight, const int verticalSpacing, const int hintHeight,
                            const bool landscape) {
  Geometry geometry;
  const int fraction = landscape ? 65 : 50;
  geometry.height = std::clamp(screenHeight * fraction / 100, 1, screenHeight);
  geometry.top = screenY + screenHeight - geometry.height;
  geometry.contentTop = geometry.top + topPadding + headerHeight + subHeaderHeight + verticalSpacing;
  const int bottomPadding = verticalSpacing + hintHeight;
  geometry.contentHeight = std::max(1, screenY + screenHeight - bottomPadding - geometry.contentTop);
  return geometry;
}

}  // namespace reader_overlay
