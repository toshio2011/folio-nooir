#pragma once

#include <NearbyTransfer.h>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "activities/Activity.h"
#include "network/NearbyStatsSyncPolicy.h"
#include "util/ButtonNavigator.h"

class NearbyStatsSyncActivity final : public Activity {
 public:
  explicit NearbyStatsSyncActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("NearbyStatsSync", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool skipLoopDelay() override;
  bool preventAutoSleep() override { return radioStarted; }
  bool bluetoothResourceSensitive() const override { return radioStarted; }

 private:
  enum class State : uint8_t { READY, DISCOVERING, CONSENT, SENDING, REVIEW, SAVED_LIST, SAVED_DETAIL, DELETE_CONFIRM, COMPLETE, ERROR };
  enum class WireType : uint8_t { HELLO = 1, SNAPSHOT = 2, ACK = 3 };

  static constexpr uint8_t ESPNOW_CHANNEL = 1;
  static constexpr size_t FRAME_HEADER_BYTES = 16;
  static constexpr size_t MAX_FRAME_BYTES = 250;
  static constexpr uint32_t DISCOVERY_INTERVAL_MS = 900;
  static constexpr uint32_t DISCOVERY_TIMEOUT_MS = 12000;
  static constexpr uint32_t RETRY_INTERVAL_MS = 900;
  static constexpr uint32_t ACK_LISTEN_WINDOW_MS = RETRY_INTERVAL_MS + 150;
  static constexpr uint8_t MAX_RETRIES = 12;

  State state = State::READY;
  NearbyStatsSyncPolicy::Snapshot localSnapshot;
  NearbyStatsSyncPolicy::Snapshot remoteSnapshot;
  std::vector<NearbyStatsSyncPolicy::Snapshot> savedSnapshots;
  freeink::nearby::EspNowTransport transport;
  freeink::nearby::EspNowTransport::Event eventBuffer;
  std::array<uint8_t, MAX_FRAME_BYTES> frameBuffer{};
  std::array<uint8_t, freeink::nearby::MAC_BYTES> localMac{};
  std::array<uint8_t, freeink::nearby::MAC_BYTES> peerMac{};
  std::string statusMessage;
  bool radioStarted = false;
  bool peerSelected = false;
  bool ackPending = false;
  bool radioStopPending = false;
  uint8_t pendingAckStatus = 0;
  uint32_t sessionId = 0;
  uint32_t startedAtMs = 0;
  uint32_t lastActionMs = 0;
  uint32_t radioStopAtMs = 0;
  uint8_t retryCount = 0;
  int selectedIndex = 0;
  size_t selectedSnapshotIndex = 0;
  bool replacingSavedSnapshot = false;
  ButtonNavigator buttonNavigator;

  bool startRadio();
  void stopRadio();
  bool prepareLocalSnapshot();
  void startDiscovery();
  void processPackets();
  void handlePacket(const freeink::nearby::EspNowTransport::Event& event, WireType type, uint32_t packetSession,
                    const uint8_t* payload, size_t payloadLength);
  bool sendPacket(WireType type, const uint8_t* destination, uint32_t packetSession,
                  const uint8_t* payload = nullptr, size_t payloadLength = 0);
  bool sendHello();
  bool sendSnapshot();
  bool sendAck(uint8_t status);
  void sendFinalAck(uint8_t status);
  void showSnapshotReview();
  bool loadSavedSnapshots();
  void completeReview(bool save);
  void updateTimers();
  void setError(const char* message);
  void finish();
  int menuItemCount() const;
  std::string menuItemLabel(int index) const;
  std::string snapshotSummary() const;
  void activateSelected();
};
