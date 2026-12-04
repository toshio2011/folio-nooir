#pragma once

#include <Epub.h>
#include <NearbyTransfer.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>

#include "ProgressMapper.h"
#include "activities/Activity.h"
#include "network/NearbyPositionSyncPolicy.h"
#include "util/ButtonNavigator.h"

class NearbyPositionSyncActivity final : public Activity {
 public:
  NearbyPositionSyncActivity(GfxRenderer& renderer, MappedInputManager& mappedInput, std::shared_ptr<Epub> epub,
                             std::string bookPath, int spine, int page, int pages,
                             SavedProgressPosition savedPosition, uint16_t paragraph = 0,
                             bool hasParagraph = false);

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool skipLoopDelay() override;
  bool preventAutoSleep() override { return radioStarted; }
  bool bluetoothResourceSensitive() const override { return state != State::COMPARISON && state != State::ERROR; }

 private:
  enum class State : uint8_t { READY, DISCOVERING, WAITING, COMPARISON, ERROR };
  enum class WireType : uint8_t { HELLO = 1, POSITION = 2, ACK = 3 };

  static constexpr uint8_t ESPNOW_CHANNEL = 1;
  static constexpr size_t FRAME_HEADER_BYTES = 16;
  static constexpr size_t MAX_FRAME_BYTES = 250;
  static constexpr uint32_t DISCOVERY_INTERVAL_MS = 900;
  static constexpr uint32_t DISCOVERY_TIMEOUT_MS = 12000;
  static constexpr uint32_t RETRY_INTERVAL_MS = 900;

  std::shared_ptr<Epub> epub;
  std::string bookPath;
  SavedProgressPosition localSavedPosition;
  NearbyPositionSyncPolicy::Position localPosition;
  NearbyPositionSyncPolicy::Position remotePosition;
  freeink::nearby::EspNowTransport transport;
  freeink::nearby::EspNowTransport::Event eventBuffer;
  std::array<uint8_t, MAX_FRAME_BYTES> frameBuffer{};
  std::array<uint8_t, freeink::nearby::MAC_BYTES> localMac{};
  std::array<uint8_t, freeink::nearby::MAC_BYTES> peerMac{};
  State state = State::READY;
  std::string statusMessage;
  bool radioStarted = false;
  bool peerSelected = false;
  uint32_t sessionId = 0;
  uint32_t startedAtMs = 0;
  uint32_t lastActionMs = 0;
  uint8_t retryCount = 0;
  int selectedIndex = 0;
  ButtonNavigator buttonNavigator;

  bool prepareLocalPosition();
  bool startRadio();
  void stopRadio();
  void startDiscovery();
  void processPackets();
  void handlePacket(const freeink::nearby::EspNowTransport::Event& event, WireType type, uint32_t packetSession,
                    const uint8_t* payload, size_t payloadLength);
  bool sendPacket(WireType type, const uint8_t* destination, uint32_t packetSession,
                  const uint8_t* payload = nullptr, size_t payloadLength = 0);
  bool sendHello();
  bool sendPosition();
  bool sendAck();
  void updateTimers();
  void showRemotePosition();
  void setError(const char* message);
  void finishWithLocalPosition();
  void finishWithRemotePosition();
  int menuItemCount() const;
  std::string menuItemLabel(int index) const;
  void activateSelected();
};
