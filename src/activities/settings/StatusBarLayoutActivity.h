#pragma once

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

class StatusBarLayoutActivity final : public Activity {
 public:
  StatusBarLayoutActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("StatusBarLayout", renderer, mappedInput) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  ButtonNavigator buttonNavigator;
  int selectedIndex = 0;

  void handleSelection();
};
