#pragma once

#include <BoardConfig.h>

#if (defined(NOOIR_S3_SDK_COMPAT) && NOOIR_S3_SDK_COMPAT) || \
    (defined(NOOIR_SIM_FRONTLIGHT) && NOOIR_SIM_FRONTLIGHT)
#if defined(FREEINK_CAP_FRONTLIGHT) && FREEINK_CAP_FRONTLIGHT
#define NOOIR_FRONTLIGHT_UI_ENABLED 1
#else
#define NOOIR_FRONTLIGHT_UI_ENABLED 0
#endif
#else
#define NOOIR_FRONTLIGHT_UI_ENABLED 0
#endif

#if NOOIR_FRONTLIGHT_UI_ENABLED

#include <FrontlightManager.h>

// Shared application-facing interface. S3 profiles provide the implementation
// with the FreeInk frontlight adapter; the C3-only build has no frontlight path.
class HalFrontlight {
 public:
  static HalFrontlight& getInstance() { return instance; }

  void begin(uint8_t brightness, uint8_t warmth, bool on);
  void prepareForDeepSleep();

  bool present() const { return manager.present(); }
  bool hasColorTemperature() const { return manager.hasColorTemperature(); }
  void setBrightness(uint8_t percent);
  void setWarmth(uint8_t warmPercent);
  void setOn(bool on);

  uint8_t brightness() const { return lastBrightness; }
  uint8_t warmth() const { return manager.colorTemperature(); }
  bool isOn() const { return lit; }

 private:
  HalFrontlight() = default;

  FrontlightManager manager;
  uint8_t lastBrightness = 60;
  bool lit = false;

  static HalFrontlight instance;
};

#define Frontlight HalFrontlight::getInstance()

#endif
