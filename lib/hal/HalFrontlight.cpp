#include "HalFrontlight.h"

#if NOOIR_FRONTLIGHT_UI_ENABLED

HalFrontlight HalFrontlight::instance;

void HalFrontlight::begin(const uint8_t initialBrightness, const uint8_t initialWarmth, const bool on) {
  manager.begin();
  manager.setColorTemperature(initialWarmth);
  lastBrightness = initialBrightness > 100 ? 100 : initialBrightness;
  lit = on && lastBrightness > 0;
  manager.setBrightness(lit ? lastBrightness : 0);
}

void HalFrontlight::prepareForDeepSleep() { manager.prepareForDeepSleep(); }

void HalFrontlight::setBrightness(const uint8_t percent) {
  lastBrightness = percent > 100 ? 100 : percent;
  lit = lastBrightness > 0;
  manager.setBrightness(lastBrightness);
}

void HalFrontlight::setWarmth(const uint8_t warmPercent) { manager.setColorTemperature(warmPercent); }

void HalFrontlight::setOn(const bool on) {
  lit = on && lastBrightness > 0;
  manager.setBrightness(lit ? lastBrightness : 0);
}

#endif  // NOOIR_FRONTLIGHT_UI_ENABLED
