#pragma once

namespace status_bar_geometry {

// The top progress strip hugs the screen edge, with its text lane below it.
// A hidden strip contributes no gap. Values are already bounded by the
// persisted status-bar settings before reaching this layout helper.
constexpr int topTextY(const int marginTop, const int progressHeight, const int progressMargin,
                       const int textPadding = 4) noexcept {
  const int progressLane = progressHeight > 0 ? progressHeight + progressMargin : 0;
  return marginTop + progressLane + textPadding;
}

}  // namespace status_bar_geometry
