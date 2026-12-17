#pragma once

#include "activities/Activity.h"
#include "components/OptionPopup.h"

class SyncV1EnrollmentActivity final : public Activity {
 public:
  SyncV1EnrollmentActivity(GfxRenderer& renderer, MappedInputManager& input)
      : Activity("SyncV1Enrollment", renderer, input) {}
  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;

 private:
  void showMenu();
  void pairRelay();
  void chooseUpload();
  enum class Action { None, Pair, Pull, Upload, Disconnect, Exit };
  OptionPopup menu_;
  Action action_ = Action::None;
  bool reopen_ = true;
  bool ownsWifi_ = false;
  StrId status_ = StrId::STR_SYNC_V1_CONSENT;
};
