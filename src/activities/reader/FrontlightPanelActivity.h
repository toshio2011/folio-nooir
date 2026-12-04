#pragma once

#include <HalFrontlight.h>

#if NOOIR_FRONTLIGHT_UI_ENABLED

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

class FrontlightPanelActivity final : public Activity {
 public:
  FrontlightPanelActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("FrontlightPanel", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool hasModalOverlay() const override { return true; }

 private:
  static constexpr unsigned long SAVE_DEBOUNCE_MS = 600;
  bool dirty = false;
  unsigned long saveAt = 0;

  void setBrightness(uint8_t value);
  void setWarmth(uint8_t value);
  void setLightOn(bool on);
  void savePending();
};

#endif
