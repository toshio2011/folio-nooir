#include "FrontlightPanelActivity.h"

#if NOOIR_FRONTLIGHT_UI_ENABLED

#include <GfxRenderer.h>
#include <HalDisplay.h>
#include <I18n.h>

#include <algorithm>

#include "CrossPointSettings.h"
#include "components/UITheme.h"
#include "fontIds.h"

namespace {
constexpr uint8_t STEP = 5;
constexpr int MARGIN = 28;
}

void FrontlightPanelActivity::onEnter() {
  Activity::onEnter();
  if (!Frontlight.present()) {
    finish();
    return;
  }
  requestUpdate();
}

void FrontlightPanelActivity::onExit() {
  savePending();
  Activity::onExit();
}

void FrontlightPanelActivity::setBrightness(const uint8_t value) {
  const uint8_t next = std::min<uint8_t>(100, value);
  if (SETTINGS.frontlightBrightness == next) return;
  SETTINGS.frontlightBrightness = next;
  Frontlight.setBrightness(next);
  if (next > 0 && SETTINGS.frontlightOn == 0) setLightOn(true);
  dirty = true;
  saveAt = millis() + SAVE_DEBOUNCE_MS;
  requestUpdate();
}

void FrontlightPanelActivity::setWarmth(const uint8_t value) {
  const uint8_t next = std::min<uint8_t>(100, value);
  if (SETTINGS.frontlightWarmth == next) return;
  SETTINGS.frontlightWarmth = next;
  Frontlight.setWarmth(next);
  dirty = true;
  saveAt = millis() + SAVE_DEBOUNCE_MS;
  requestUpdate();
}

void FrontlightPanelActivity::setLightOn(const bool on) {
  if ((SETTINGS.frontlightOn != 0) == on) return;
  SETTINGS.frontlightOn = on ? 1 : 0;
  Frontlight.setOn(on);
  dirty = true;
  saveAt = millis() + SAVE_DEBOUNCE_MS;
  requestUpdate();
}

void FrontlightPanelActivity::savePending() {
  if (!dirty) return;
  dirty = false;
  (void)SETTINGS.saveToFile();
}

void FrontlightPanelActivity::loop() {
  if (!Frontlight.present()) {
    finish();
    return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    savePending();
    finish();
    return;
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    setLightOn(SETTINGS.frontlightOn == 0);
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Left)) {
    setBrightness(SETTINGS.frontlightBrightness > STEP ? SETTINGS.frontlightBrightness - STEP : 0);
  }
  if (mappedInput.wasReleased(MappedInputManager::Button::Right)) {
    setBrightness(std::min<uint8_t>(100, SETTINGS.frontlightBrightness + STEP));
  }
  if (Frontlight.hasColorTemperature() && mappedInput.wasReleased(MappedInputManager::Button::Down)) {
    setWarmth(SETTINGS.frontlightWarmth > STEP ? SETTINGS.frontlightWarmth - STEP : 0);
  }
  if (Frontlight.hasColorTemperature() && mappedInput.wasReleased(MappedInputManager::Button::Up)) {
    setWarmth(std::min<uint8_t>(100, SETTINGS.frontlightWarmth + STEP));
  }

  int x = 0;
  int y = 0;
  if (mappedInput.isScreenTouchHeld(x, y)) {
    const int width = renderer.getScreenWidth();
    const int trackWidth = std::max(1, width - MARGIN * 2);
    const int brightnessY = renderer.getScreenHeight() * 42 / 100;
    const int warmthY = renderer.getScreenHeight() * 64 / 100;
    const uint8_t value = static_cast<uint8_t>(std::clamp((x - MARGIN) * 100 / trackWidth, 0, 100));
    if (y >= brightnessY - 24 && y <= brightnessY + 32) {
      setBrightness(value);
    } else if (Frontlight.hasColorTemperature() && y >= warmthY - 24 && y <= warmthY + 32) {
      setWarmth(value);
    }
  }

  if (dirty && static_cast<int32_t>(millis() - saveAt) >= 0) savePending();
}

void FrontlightPanelActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  const int trackWidth = std::max(1, width - MARGIN * 2);
  const int brightnessY = height * 42 / 100;
  const int warmthY = height * 64 / 100;

  renderer.drawCenteredText(UI_12_FONT_ID, height * 12 / 100, I18N.get(StrId::STR_FRONTLIGHT), true,
                            EpdFontFamily::BOLD);
  renderer.drawCenteredText(UI_10_FONT_ID, height * 26 / 100,
                            I18N.get(SETTINGS.frontlightOn ? StrId::STR_STATE_ON : StrId::STR_STATE_OFF), true);

  renderer.drawText(UI_10_FONT_ID, MARGIN, brightnessY - 30, I18N.get(StrId::STR_BRIGHTNESS), true);
  renderer.drawRect(MARGIN, brightnessY, trackWidth, 12);
  const int brightnessFill = trackWidth * SETTINGS.frontlightBrightness / 100;
  if (brightnessFill > 0) renderer.fillRect(MARGIN + 2, brightnessY + 2, std::max(1, brightnessFill - 4), 8);

  if (Frontlight.hasColorTemperature()) {
    renderer.drawText(UI_10_FONT_ID, MARGIN, warmthY - 30, I18N.get(StrId::STR_WARMTH), true);
    renderer.drawRect(MARGIN, warmthY, trackWidth, 12);
    const int warmthFill = trackWidth * SETTINGS.frontlightWarmth / 100;
    if (warmthFill > 0) renderer.fillRect(MARGIN + 2, warmthY + 2, std::max(1, warmthFill - 4), 8);
  }

  const auto labels = mappedInput.mapLabels(tr(STR_BACK), tr(STR_SELECT), "−", "+");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer(HalDisplay::FAST_REFRESH);
}

#endif
