#pragma once

#include <cstdint>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

class WhatsNewActivity final : public Activity {
 public:
  static constexpr uint16_t RELEASE_VERSION = 168;

  WhatsNewActivity(GfxRenderer& renderer, MappedInputManager& input);
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  ButtonNavigator buttonNavigator_;
  int selected_ = 0;
};
