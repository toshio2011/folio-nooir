#include "KOReaderSyncStatsActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>

#include "BleInput.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "activities/network/WifiSelectionActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "sync/SyncSessions.h"
#include "sync/SyncStatistics.h"

void KOReaderSyncStatsActivity::onEnter() {
  Activity::onEnter();
  state = State::CONNECTING;
  statusMessage = tr(STR_SYNC_STATS_CONNECTING);

  if (!KOREADER_STORE.hasCredentials()) {
    state = State::FAILED;
    statusMessage = tr(STR_NO_CREDENTIALS_MSG);
    requestUpdate();
    return;
  }
  if (!KOREADER_STORE.usesCrossPointSyncServer()) {
    state = State::FAILED;
    statusMessage = tr(STR_SYNC_STATS_CROSSPOINT);
    requestUpdate();
    return;
  }
  if (!KOREADER_STORE.getSyncStats()) {
    state = State::FAILED;
    statusMessage = tr(STR_SYNC_STATS_ENABLE);
    requestUpdate();
    return;
  }

  ownsWifi = true;
  if (WiFi.status() == WL_CONNECTED) {
    uploadStats();
    return;
  }

  startActivityForResult(std::make_unique<WifiSelectionActivity>(renderer, mappedInput, true, false, true),
                         [this](const ActivityResult& result) {
                           onWifiSelectionComplete(!result.isCancelled);
                         });
}

void KOReaderSyncStatsActivity::onExit() {
  stopWifi();
  Activity::onExit();
}

void KOReaderSyncStatsActivity::onWifiSelectionComplete(const bool connected) {
  if (!connected) {
    ownsWifi = false;
    state = State::FAILED;
    statusMessage = tr(STR_WIFI_CONN_FAILED);
    bleinput::requestLifecycleReevaluation();
    requestUpdate(true);
    return;
  }
  uploadStats();
}

void KOReaderSyncStatsActivity::uploadStats() {
  state = State::UPLOADING;
  statusMessage = tr(STR_SYNC_STATS_IN_PROGRESS);
  requestUpdateAndWait();

  const uint32_t freeBefore = ESP.getFreeHeap();
  const uint32_t minimumBefore = ESP.getMinFreeHeap();
  const uint32_t largestBefore = ESP.getMaxAllocHeap();
  const uint32_t startedAt = millis();
  auto result = SyncStatistics::uploadGlobalSnapshot();
  if (result == KOReaderSyncClient::OK) result = SyncSessions::uploadPending();

  LOG_INF("KOSync",
          "stats_sync result=%u elapsed_ms=%u free_before=%u min_before=%u largest_before=%u free_after=%u min_after=%u largest_after=%u",
          static_cast<unsigned>(result), static_cast<unsigned>(millis() - startedAt), static_cast<unsigned>(freeBefore),
          static_cast<unsigned>(minimumBefore), static_cast<unsigned>(largestBefore),
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMinFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));

  if (result == KOReaderSyncClient::OK) {
    state = State::COMPLETE;
    statusMessage = tr(STR_SYNC_STATS_COMPLETE);
  } else {
    state = State::FAILED;
    statusMessage = std::string(tr(STR_SYNC_STATS_FAILED)) + ": " + KOReaderSyncClient::errorString(result);
  }
  stopWifi();
  requestUpdate(true);
}

void KOReaderSyncStatsActivity::stopWifi() {
  if (!ownsWifi) return;
  ownsWifi = false;
  WiFi.disconnect(false, false);
  delay(30);
  WiFi.mode(WIFI_OFF);
  bleinput::requestLifecycleReevaluation();
}

void KOReaderSyncStatsActivity::loop() {
  if (state != State::COMPLETE && state != State::FAILED) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Back) ||
      mappedInput.wasReleased(MappedInputManager::Button::Confirm))
    finish();
}

void KOReaderSyncStatsActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_SYNC_READING_STATS));

  const int top = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = height - top - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  UITheme::drawCenteredWrappedText(renderer,
                                   Rect{metrics.contentSidePadding, top, width - metrics.contentSidePadding * 2,
                                        contentHeight},
                                   UI_10_FONT_ID, statusMessage.c_str(), 4, true, EpdFontFamily::REGULAR);

  const bool done = state == State::COMPLETE || state == State::FAILED;
  const auto labels = mappedInput.mapLabels(done ? tr(STR_BACK) : "", done ? tr(STR_SELECT) : "", "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
