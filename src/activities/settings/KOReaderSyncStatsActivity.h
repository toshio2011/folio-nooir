#pragma once

#include <cstdint>
#include <string>

#include "activities/Activity.h"

class KOReaderSyncStatsActivity final : public Activity {
 public:
  explicit KOReaderSyncStatsActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("KOReaderSyncStats", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool preventAutoSleep() override { return state == State::CONNECTING || state == State::UPLOADING; }
  bool bluetoothResourceSensitive() const override { return state == State::CONNECTING || state == State::UPLOADING; }

 private:
  enum class State : uint8_t { CONNECTING, UPLOADING, COMPLETE, FAILED };

  State state = State::CONNECTING;
  std::string statusMessage;
  bool ownsWifi = false;

  void onWifiSelectionComplete(bool connected);
  void uploadStats();
  void stopWifi();
};
