#pragma once

namespace ui_dark_mode_policy {

// The global UI preference applies to interactive screens. Reader rendering
// has its own per-book polarity, while Sleep owns a separate artwork palette.
inline bool shouldInvertInteractiveUi(const bool enabled, const bool readerActivity,
                                     const bool sleepActivity) {
  return enabled && !readerActivity && !sleepActivity;
}

}  // namespace ui_dark_mode_policy
