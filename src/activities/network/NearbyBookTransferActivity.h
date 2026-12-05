#pragma once

#include <HalStorage.h>
#include <NearbyTransfer.h>

#include <array>
#include <cstdint>
#include <string>

#include "activities/Activity.h"
#include "util/ButtonNavigator.h"

class NearbyBookTransferActivity final : public Activity {
 public:
  explicit NearbyBookTransferActivity(GfxRenderer& renderer, MappedInputManager& mappedInput)
      : Activity("NearbyBookTransfer", renderer, mappedInput) {}

  void onEnter() override;
  void onExit() override;
  void loop() override;
  void render(RenderLock&&) override;
  bool skipLoopDelay() override;
  bool preventAutoSleep() override { return true; }
  bool bluetoothResourceSensitive() const override { return true; }

 private:
  enum class State : uint8_t {
    ChooseAction,
    Discovering,
    DeviceList,
    WaitingForApproval,
    Listening,
    OfferPrompt,
    CollisionPrompt,
    Sending,
    Receiving,
    Success,
    Error,
  };

  struct Peer {
    std::array<uint8_t, freeink::nearby::MAC_BYTES> mac{};
    std::array<char, 65> name{};
  };

  static constexpr uint8_t MAX_PEERS = 4;
  static constexpr uint8_t ESPNOW_CHANNEL = 1;
  static constexpr uint32_t DISCOVERY_INTERVAL_MS = 900;
  static constexpr uint32_t DISCOVERY_TIMEOUT_MS = 12000;
  static constexpr uint32_t RETRY_INTERVAL_MS = 900;
  static constexpr uint8_t MAX_RETRIES = 12;
  static constexpr uint32_t RECEIVE_TIMEOUT_MS = 15000;
  static constexpr uint32_t UI_REFRESH_MS = 1800;

  State state = State::ChooseAction;
  freeink::nearby::EspNowTransport transport;
  freeink::nearby::EspNowTransport::Event eventBuffer;
  freeink::nearby::ReliableTransferSession session;
  std::array<Peer, MAX_PEERS> peers{};
  uint8_t peerCount = 0;
  int selectedIndex = 0;
  std::array<uint8_t, freeink::nearby::MAC_BYTES> peerMac{};
  HalFile sourceFile;
  HalFile receiveFile;
  std::array<uint8_t, freeink::nearby::V2_CHUNK_BYTES> chunkBuffer{};
  std::array<uint8_t, freeink::nearby::MAX_PACKET_BYTES> packetBuffer{};
  size_t pendingChunkLength = 0;
  uint64_t offeredFileSize = 0;
  uint16_t negotiatedChunkBytes = freeink::nearby::COMPAT_CHUNK_BYTES;
  uint32_t offeredFileCrc = 0;
  uint64_t resumeOffset = 0;
  uint32_t resumePrefixCrc = 0;
  uint8_t chunksSinceCheckpoint = 0;
  uint32_t sessionId = 0;
  uint32_t lastActionMs = 0;
  uint32_t discoveryStartedMs = 0;
  uint32_t lastUiMs = 0;
  uint32_t transferStartedMs = 0;
  uint8_t retryCount = 0;
  std::string sourcePath;
  std::string offeredFileName;
  std::string senderName;
  std::string finalPath;
  std::string tempPath;
  std::string resumePath;
  std::string errorMessage;
  bool resumeCapable = false;
  bool resumeCheckpointSaved = false;
  bool acceptPending = false;

  ButtonNavigator buttonNavigator;

  bool startRadio();
  void stopRadio();
  void startListening();
  void startDiscovery();
  void chooseSourceBook();
  bool prepareSource(const std::string& path);
  void selectPeer();
  void processPackets();
  void handlePacket(const freeink::nearby::EspNowTransport::Event& event,
                    const freeink::nearby::PacketView& packet);
  bool sendPacket(freeink::nearby::PacketType type, const uint8_t* destination, uint32_t sequence = 0,
                  const void* payload = nullptr, uint16_t payloadLength = 0);
  bool sendDiscovery();
  bool sendAdvertisement(const uint8_t* destination);
  bool sendOffer();
  bool acceptOffer();
  void rejectOffer();
  void sendPendingAccept();
  bool sendNextChunk();
  bool resendPending();
  bool sendAck();
  bool sendComplete();
  bool inspectResumeCandidate();
  bool seedSessionFromPrefix(HalFile& file, uint64_t offset, uint32_t expectedCrc);
  bool writeResumeCheckpoint();
  void discardResumeFiles();
  bool finishReceivedFile(uint64_t expectedBytes, uint32_t expectedCrc);
  bool publishReceivedFile();
  void cancelTransfer(bool preserveResume = true);
  void setState(State next);
  void setError(const char* message, bool preserveResume = true);
  void updateTimers();
  void maybeRefreshProgress();
  int menuItemCount() const;
  std::string menuItemLabel(int index) const;
  void activateSelected();
  void updateNavigation();
  bool isMenuState() const;
  void finishAndReturn();
};
