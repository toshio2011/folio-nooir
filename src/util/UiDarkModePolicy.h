#pragma once

namespace ui_dark_mode_policy {

// Reader pages and their stacked child menus use the per-book Reader setting.
// The global UI preference applies elsewhere; Sleep owns a separate artwork
// palette and therefore stays outside both UI polarity settings.
inline bool darkModeForActivity(const bool uiEnabled, const bool readerEnabled, const bool readerContext,
                                const bool sleepActivity) {
  if (sleepActivity) return false;
  return readerContext ? readerEnabled : uiEnabled;
}

}  // namespace ui_dark_mode_policy
