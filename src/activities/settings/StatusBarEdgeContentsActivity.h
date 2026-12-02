#pragma once

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/ButtonNavigator.h"

// Choose which shared Reader status elements appear at one edge. Each value
// can inherit the established common setting or explicitly show/hide the item.
class StatusBarEdgeContentsActivity final : public Activity {
 public:
  StatusBarEdgeContentsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, bool topPosition)
      : Activity("StatusBarEdgeContents", renderer, mappedInput), topPosition(topPosition) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  ButtonNavigator buttonNavigator;
  OptionPopup optionPopup;
  bool topPosition;
  int selectedIndex = 0;
  int visibleItemCount = 0;

  uint8_t& selectedSetting(int index);
  void handleSelection();
};
