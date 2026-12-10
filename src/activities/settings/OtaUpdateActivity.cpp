#include "OtaUpdateActivity.h"

#include <GfxRenderer.h>
#include <I18n.h>
#include <WiFi.h>

#include <cstdio>
#include <string>

#include "MappedInputManager.h"
#include "SilentRestart.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/OtaUpdater.h"

namespace {
struct OtaActionRects {
  Rect cancel;
  Rect update;
};

OtaActionRects getOtaActionRects(const GfxRenderer& renderer) {
  const int top = renderer.getScreenHeight() - 80;
  const int width = renderer.getScreenWidth() / 2;
  return {Rect{0, top, width, 80}, Rect{width, top, renderer.getScreenWidth() - width, 80}};
}

bool contains(const Rect& rect, const int x, const int y) {
  return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
}

StrId getFailureMessage(const OtaUpdater::OtaUpdaterError error, const bool wifiConnectionFailed) {
  if (wifiConnectionFailed) return StrId::STR_OTA_ERROR_WIFI;
  switch (error) {
    case OtaUpdater::HTTP_ERROR:
      return StrId::STR_OTA_ERROR_NETWORK;
    case OtaUpdater::JSON_PARSE_ERROR:
      return StrId::STR_OTA_ERROR_RELEASE_DATA;
    case OtaUpdater::UPDATE_OLDER_ERROR:
      return StrId::STR_OTA_ERROR_OLDER;
    case OtaUpdater::INTEGRITY_ERROR:
      return StrId::STR_OTA_ERROR_INTEGRITY;
    case OtaUpdater::OOM_ERROR:
      return StrId::STR_OTA_ERROR_MEMORY;
    case OtaUpdater::INTERNAL_UPDATE_ERROR:
      return StrId::STR_OTA_ERROR_WRITE;
    case OtaUpdater::OK:
    case OtaUpdater::NO_UPDATE:
    case OtaUpdater::UNSUPPORTED_DEVICE:
      break;
  }
  return StrId::STR_UPDATE_FAILED;
}

std::string formatOtaSize(const size_t bytes) {
  char formatted[32];
  if (bytes >= 1024 * 1024) {
    const size_t tenths = (bytes / 1048576) * 10 + ((bytes % 1048576) * 10 + 524288) / 1048576;
    snprintf(formatted, sizeof(formatted), "%llu.%llu MB", static_cast<unsigned long long>(tenths / 10),
             static_cast<unsigned long long>(tenths % 10));
  } else {
    const size_t kilobytes = bytes / 1024 + (bytes % 1024 >= 512 ? 1 : 0);
    snprintf(formatted, sizeof(formatted), "%zu KB", kilobytes);
  }
  return formatted;
}
}  // namespace

void OtaUpdateActivity::onWifiSelectionComplete(const bool success) {
  if (!success) {
    LOG_ERR("OTA", "WiFi connection failed");
    wifiConnectionFailed = true;
    {
      RenderLock lock(*this);
      state = FAILED;
    }
    requestUpdate();
    return;
  }
  wifiConnectionFailed = false;

  LOG_DBG("OTA", "WiFi connected, checking for update");

  {
    RenderLock lock(*this);
    state = CHECKING_FOR_UPDATE;
  }
  requestUpdateAndWait();

  const auto res = updater.checkForUpdate();
  if (res != OtaUpdater::OK) {
    LOG_DBG("OTA", "Update check failed: %d", res);
    failureError = res;
    {
      RenderLock lock(*this);
      state = FAILED;
    }
    return;
  }

  if (!updater.isUpdateNewer()) {
    LOG_DBG("OTA", "No new update available");
    {
      RenderLock lock(*this);
      state = NO_UPDATE;
    }
    return;
  }

  {
    RenderLock lock(*this);
    state = WAITING_CONFIRMATION;
  }
}

void OtaUpdateActivity::onEnter() {
  Activity::onEnter();

  // Turn on WiFi immediately
  LOG_DBG("OTA", "Turning on WiFi...");
  WiFi.mode(WIFI_STA);

  // Launch WiFi selection subactivity
  LOG_DBG("OTA", "Launching WifiSelectionActivity...");
  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput),
                         [this](const ActivityResult& result) { onWifiSelectionComplete(!result.isCancelled); });
}

void OtaUpdateActivity::onExit() {
  Activity::onExit();

  // Success path reboots via the SHUTTING_DOWN state's plain ESP.restart()
  // (loop() above) so the new firmware boots normally. Back-out paths land
  // here with wifi still active; silent-restart to free the LWIP/mbedTLS
  // fragmentation, same as the other wifi activities.
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    WiFi.disconnect(false);
    delay(30);
    silentRestart();
  }
}

void OtaUpdateActivity::render(RenderLock&&) {
  const auto& metrics = UITheme::getInstance().getMetrics();
  const auto pageWidth = renderer.getScreenWidth();
  const auto pageHeight = renderer.getScreenHeight();

  renderer.clearScreen();

  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, pageWidth, metrics.headerHeight}, tr(STR_UPDATE));
  const auto height = renderer.getLineHeight(UI_10_FONT_ID);
  const auto top = (pageHeight - height) / 2;

  float updaterProgress = 0;
  if (state == UPDATE_IN_PROGRESS) {
    LOG_DBG("OTA", "Update progress: %d / %d", updater.getProcessedSize(), updater.getTotalSize());
    updaterProgress = static_cast<float>(updater.getProcessedSize()) / static_cast<float>(updater.getTotalSize());
    // Only update every 2% at the most
    if (static_cast<int>(updaterProgress * 50) == lastUpdaterPercentage / 2) {
      return;
    }
    lastUpdaterPercentage = static_cast<int>(updaterProgress * 100);
  }

  if (state == CHECKING_FOR_UPDATE) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_CHECKING_UPDATE));
  } else if (state == WAITING_CONFIRMATION) {
    int y = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
    renderer.drawCenteredText(UI_10_FONT_ID, y, tr(STR_NEW_UPDATE), true, EpdFontFamily::BOLD);
    y += height + metrics.verticalSpacing;
    renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, y,
                      (std::string(tr(STR_CURRENT_VERSION)) + CROSSPOINT_VERSION).c_str());
    y += height + metrics.verticalSpacing;
    renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, y,
                      (std::string(tr(STR_NEW_VERSION)) + updater.getLatestVersion()).c_str());
    y += height + metrics.verticalSpacing;
    renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, y,
                      (std::string(tr(STR_DEVICE_MODEL)) + ": " + updater.getDeviceModelName()).c_str());
    y += height + metrics.verticalSpacing;
    renderer.drawText(UI_10_FONT_ID, metrics.contentSidePadding, y,
                      (std::string(tr(STR_SIZE)) + ": " + formatOtaSize(updater.getOtaSize())).c_str());

    const auto actionRects = getOtaActionRects(renderer);
    const int cancelTextWidth = renderer.getTextWidth(UI_10_FONT_ID, tr(STR_CANCEL));
    renderer.drawText(UI_10_FONT_ID, actionRects.cancel.x + (actionRects.cancel.width - cancelTextWidth) / 2,
                      actionRects.cancel.y + 28, tr(STR_CANCEL));
    const int updateTextWidth = renderer.getTextWidth(UI_10_FONT_ID, tr(STR_UPDATE));
    renderer.drawText(UI_10_FONT_ID, actionRects.update.x + (actionRects.update.width - updateTextWidth) / 2,
                      actionRects.update.y + 28, tr(STR_UPDATE));

    const auto labels = mappedInput.mapLabels(tr(STR_CANCEL), tr(STR_UPDATE), "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == UPDATE_IN_PROGRESS) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_DOWNLOADING));

    int y = top + height + metrics.verticalSpacing;
    GUI.drawProgressBar(
        renderer,
        Rect{metrics.contentSidePadding, y, pageWidth - metrics.contentSidePadding * 2, metrics.progressBarHeight},
        static_cast<int>(updaterProgress * 100), 100);

    y += metrics.progressBarHeight + metrics.verticalSpacing;
    // Percent label is drawn by BaseTheme::drawProgressBar; this slot is left intentionally empty
    // so the bytes line below stays at the same Y it was at when the activity drew its own percent.
    y += height + metrics.verticalSpacing;
    renderer.drawCenteredText(
        UI_10_FONT_ID, y,
        (std::to_string(updater.getProcessedSize()) + " / " + std::to_string(updater.getTotalSize())).c_str());
  } else if (state == VERIFYING_UPDATE) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_OTA_VERIFYING), true, EpdFontFamily::BOLD);
    renderer.drawCenteredText(UI_10_FONT_ID, top + height + metrics.verticalSpacing,
                              tr(STR_OTA_VERIFYING_DETAIL));
  } else if (state == INSTALLING_UPDATE) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_OTA_INSTALLING), true, EpdFontFamily::BOLD);
    renderer.drawCenteredText(UI_10_FONT_ID, top + height + metrics.verticalSpacing,
                              tr(STR_OTA_INSTALLING_DETAIL));
  } else if (state == NO_UPDATE) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_NO_UPDATE), true, EpdFontFamily::BOLD);
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == FAILED) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_UPDATE_FAILED), true, EpdFontFamily::BOLD);
    int y = top + height + metrics.verticalSpacing;
    const int messageWidth = pageWidth - metrics.contentSidePadding * 2;
    const auto messageLines =
        renderer.wrappedText(UI_10_FONT_ID, I18N.get(getFailureMessage(failureError, wifiConnectionFailed)),
                             messageWidth, 3);
    for (const auto& line : messageLines) {
      renderer.drawCenteredText(UI_10_FONT_ID, y, line.c_str());
      y += height;
    }
    y += metrics.verticalSpacing;
    const auto recoveryLines = renderer.wrappedText(UI_10_FONT_ID, tr(STR_OTA_RECOVERY_GUIDANCE), messageWidth, 3);
    for (const auto& line : recoveryLines) {
      renderer.drawCenteredText(UI_10_FONT_ID, y, line.c_str());
      y += height;
    }
    const auto labels = mappedInput.mapLabels(tr(STR_BACK), "", "", "");
    GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  } else if (state == FINISHED) {
    renderer.drawCenteredText(UI_10_FONT_ID, top, tr(STR_UPDATE_COMPLETE), true, EpdFontFamily::BOLD);
    renderer.drawCenteredText(UI_10_FONT_ID, top + height + metrics.verticalSpacing, tr(STR_POWER_ON_HINT));
  }

  renderer.displayBuffer();
}

void OtaUpdateActivity::runUpdateInstall() {
  LOG_DBG("OTA", "New update available, starting download...");
  {
    RenderLock lock(*this);
    state = UPDATE_IN_PROGRESS;
  }
  requestUpdateAndWait();
  const auto res = updater.installUpdate(
      [](void* ctx) {
        // immediate=true notifies the render task directly. The default deferred path only
        // sets a flag consumed at the end of ActivityManager::loop(), which never runs while
        // installUpdate() blocks this task.
        static_cast<OtaUpdateActivity*>(ctx)->requestUpdate(true);
      },
      this,
      [](void* ctx, const OtaUpdater::InstallPhase phase) {
        auto* activity = static_cast<OtaUpdateActivity*>(ctx);
        State nextState = State::UPDATE_IN_PROGRESS;
        if (phase == OtaUpdater::InstallPhase::VERIFYING) nextState = State::VERIFYING_UPDATE;
        if (phase == OtaUpdater::InstallPhase::INSTALLING) nextState = State::INSTALLING_UPDATE;
        {
          RenderLock lock(*activity);
          activity->state = nextState;
        }
        activity->requestUpdate(true);
      });

  if (res != OtaUpdater::OK) {
    LOG_DBG("OTA", "Update failed: %d", res);
    failureError = res;
    wifiConnectionFailed = false;
    {
      RenderLock lock(*this);
      state = FAILED;
    }
    requestUpdate();
    return;
  }

  {
    RenderLock lock(*this);
    state = FINISHED;
  }
  requestUpdateAndWait();
  // Hold the completion screen briefly so the user sees it, then restart.
  delay(3000);
  {
    RenderLock lock(*this);
    state = SHUTTING_DOWN;
  }
}

void OtaUpdateActivity::loop() {
  if (state == WAITING_CONFIRMATION) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasScreenTapped(x, y)) {
      const auto actionRects = getOtaActionRects(renderer);
      if (contains(actionRects.cancel, x, y)) {
        finish();
        return;
      }
      if (contains(actionRects.update, x, y)) {
        runUpdateInstall();
        return;
      }
    }

    if (mappedInput.wasPressed(MappedInputManager::Button::Confirm)) {
      runUpdateInstall();
      return;
    }

    if (mappedInput.wasPressed(MappedInputManager::Button::Back)) {
      finish();
    }

    return;
  }

  if (state == FAILED) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasPressed(MappedInputManager::Button::Back) || mappedInput.wasScreenTapped(x, y)) {
      finish();
    }
    return;
  }

  if (state == NO_UPDATE) {
    int x = 0;
    int y = 0;
    if (mappedInput.wasPressed(MappedInputManager::Button::Back) || mappedInput.wasScreenTapped(x, y)) {
      finish();
    }
    return;
  }

  if (state == SHUTTING_DOWN) {
    ESP.restart();
  }
}

