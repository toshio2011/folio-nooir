#pragma once

#include "activities/Activity.h"
#include "components/OptionPopup.h"
#include "util/ButtonNavigator.h"
#include "util/StatusBarLayoutModel.h"

class StatusBarSlotEditorActivity final : public Activity {
 public:
  StatusBarSlotEditorActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                              status_bar_layout_model::Slot slot)
      : Activity("StatusBarSlotEditor", renderer, mappedInput), slot(slot) {}

  void onEnter() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  ButtonNavigator buttonNavigator;
  OptionPopup optionPopup;
  status_bar_layout_model::Slot slot;
  int visibleFieldCount = status_bar_layout_model::kFieldCount;
  int selectedIndex = 0;

  void handleSelection();
};
