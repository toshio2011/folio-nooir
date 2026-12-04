#include "NearbyStatsSyncActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <ReadingStatsStore.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <utility>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <esp_system.h>
#endif

#include "BleInput.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "KOReaderSyncClient.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/NearbyStatsSyncPolicy.h"
#include "sync/NearbyStatsSnapshotStore.h"

namespace nearby = freeink::nearby;
namespace policy = NearbyStatsSyncPolicy;
namespace store = NearbyStatsSnapshotStore;

namespace {
constexpr const char* LOG_TAG = "NSTAT";
constexpr uint8_t BROADCAST_MAC[nearby::MAC_BYTES] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
constexpr uint8_t MAGIC[] = {'N', 'S', 'S', 'P'};
constexpr uint8_t VERSION = 1;

bool sameMac(const std::array<uint8_t, nearby::MAC_BYTES>& lhs, const uint8_t* rhs) {
  return rhs && memcmp(lhs.data(), rhs, nearby::MAC_BYTES) == 0;
}

bool macLess(const std::array<uint8_t, nearby::MAC_BYTES>& lhs, const uint8_t* rhs) {
  return rhs && memcmp(lhs.data(), rhs, nearby::MAC_BYTES) < 0;
}

uint16_t readU16(const uint8_t* data) { return nearby::readU16(data); }
uint32_t readU32(const uint8_t* data) { return nearby::readU32(data); }
void writeU16(uint8_t* data, const uint16_t value) { nearby::writeU16(data, value); }
void writeU32(uint8_t* data, const uint32_t value) { nearby::writeU32(data, value); }

bool validName(const std::string& value) {
  return !value.empty() && value.size() <= policy::MAX_DEVICE_NAME_BYTES &&
         std::all_of(value.begin(), value.end(), [](const unsigned char ch) { return ch >= 0x20 && ch <= 0x7e; });
}
}  // namespace

void NearbyStatsSyncActivity::onEnter() {
  Activity::onEnter();
#if defined(SIMULATOR)
  setError(tr(STR_NEARBY_STATS_SIMULATOR));
  requestUpdate(true);
  return;
#endif
  if (!startRadio() || !prepareLocalSnapshot()) {
    if (state != State::ERROR) setError(tr(STR_NEARBY_STATS_FAILED));
    requestUpdate(true);
    return;
  }
  statusMessage = tr(STR_NEARBY_STATS_READY);
  requestUpdate(true);
}

void NearbyStatsSyncActivity::onExit() {
  stopRadio();
  Activity::onExit();
}

bool NearbyStatsSyncActivity::skipLoopDelay() { return state == State::DISCOVERING || state == State::SENDING; }

bool NearbyStatsSyncActivity::startRadio() {
#if defined(SIMULATOR)
  setError(tr(STR_NEARBY_STATS_SIMULATOR));
  return false;
#else
  radioStopPending = false;
  if (WiFi.getMode() != WIFI_MODE_NULL || ESP.getFreeHeap() < 32000 || ESP.getMaxAllocHeap() < 16000 ||
      !transport.begin(ESPNOW_CHANNEL)) {
    setError(tr(STR_NEARBY_STATS_RADIO_BUSY));
    return false;
  }
  if (!transport.localMac(localMac.data())) {
    transport.end();
    setError(tr(STR_NEARBY_RADIO_FAILED));
    return false;
  }
#if defined(ARDUINO_ARCH_ESP32)
  sessionId = esp_random();
#else
  sessionId = millis() ^ 0x4e535331u;
#endif
  if (sessionId == 0) sessionId = 1;
  radioStarted = true;
  bleinput::requestLifecycleReevaluation();
  LOG_INF(LOG_TAG, "radio_ready free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  return true;
#endif
}

void NearbyStatsSyncActivity::stopRadio() {
  radioStopPending = false;
  if (!radioStarted && !transport.started()) {
    bleinput::requestLifecycleReevaluation();
    return;
  }
  radioStarted = false;
  transport.end();
  bleinput::requestLifecycleReevaluation();
  LOG_INF(LOG_TAG, "radio_stopped free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
}

bool NearbyStatsSyncActivity::prepareLocalSnapshot() {
  char sourceId[policy::MAX_SOURCE_ID_BYTES + 1]{};
  snprintf(sourceId, sizeof(sourceId), "nooir-%02x%02x%02x%02x%02x%02x", static_cast<unsigned>(localMac[0]),
           static_cast<unsigned>(localMac[1]), static_cast<unsigned>(localMac[2]),
           static_cast<unsigned>(localMac[3]), static_cast<unsigned>(localMac[4]),
           static_cast<unsigned>(localMac[5]));
  localSnapshot.sourceId = sourceId;
  localSnapshot.device = KOREADER_STORE.getDeviceName();
  if (!validName(localSnapshot.device)) localSnapshot.device = "Nooir Reader";
  localSnapshot.counterId = READING_STATS.getCounterId();
  localSnapshot.sessions = READING_STATS.totalSessions();
  localSnapshot.seconds = READING_STATS.totalSeconds();
  localSnapshot.pages = READING_STATS.totalPagesTurned();
  localSnapshot.currentStreak = static_cast<uint16_t>(std::min<uint32_t>(READING_STATS.currentStreakDays(), 730));
  localSnapshot.longestStreak = static_cast<uint16_t>(std::min<uint32_t>(READING_STATS.longestStreakDays(), 730));
  if (!policy::valid(localSnapshot)) {
    setError(tr(STR_NEARBY_STATS_FAILED));
    return false;
  }
  return true;
}

bool NearbyStatsSyncActivity::sendPacket(const WireType type, const uint8_t* destination, const uint32_t packetSession,
                                         const uint8_t* payload, const size_t payloadLength) {
  if (!destination || payloadLength > MAX_FRAME_BYTES - FRAME_HEADER_BYTES || (payloadLength && !payload)) return false;
  const size_t length = FRAME_HEADER_BYTES + payloadLength;
  memcpy(frameBuffer.data(), MAGIC, sizeof(MAGIC));
  frameBuffer[4] = VERSION;
  frameBuffer[5] = static_cast<uint8_t>(type);
  writeU16(frameBuffer.data() + 6, static_cast<uint16_t>(payloadLength));
  writeU32(frameBuffer.data() + 8, packetSession);
  uint32_t crc = nearby::crc32Update(0xffffffffu, frameBuffer.data(), 12);
  if (payloadLength) crc = nearby::crc32Update(crc, payload, payloadLength);
  writeU32(frameBuffer.data() + 12, crc ^ 0xffffffffu);
  if (payloadLength) memcpy(frameBuffer.data() + FRAME_HEADER_BYTES, payload, payloadLength);
  return transport.send(destination, frameBuffer.data(), length);
}

bool NearbyStatsSyncActivity::sendHello() {
  lastActionMs = millis();
  return sendPacket(WireType::HELLO, BROADCAST_MAC, sessionId,
                    reinterpret_cast<const uint8_t*>(localSnapshot.device.data()), localSnapshot.device.size());
}

bool NearbyStatsSyncActivity::sendSnapshot() {
  const bool firstSend = state != State::SENDING;
  std::array<uint8_t, policy::MAX_PAYLOAD_BYTES> payload{};
  size_t length = 0;
  if (!policy::encode(localSnapshot, payload.data(), payload.size(), length)) return false;
  lastActionMs = millis();
  if (!sendPacket(WireType::SNAPSHOT, peerMac.data(), sessionId, payload.data(), length)) return false;
  state = State::SENDING;
  if (firstSend) retryCount = 0;
  LOG_INF(LOG_TAG, "snapshot_sent bytes=%u sessions=%u seconds=%u pages=%u free=%u largest=%u",
          static_cast<unsigned>(length), static_cast<unsigned>(localSnapshot.sessions),
          static_cast<unsigned>(localSnapshot.seconds), static_cast<unsigned>(localSnapshot.pages),
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  requestUpdate(true);
  return true;
}

bool NearbyStatsSyncActivity::sendAck(const uint8_t status) {
  lastActionMs = millis();
  return sendPacket(WireType::ACK, peerMac.data(), sessionId, &status, sizeof(status));
}

void NearbyStatsSyncActivity::sendFinalAck(const uint8_t status) {
  pendingAckStatus = status;
  radioStopPending = false;
  ackPending = !sendAck(status);
  if (!ackPending) {
    retryCount = 0;
    // ESP-NOW send() only queues the packet. Keep listening through one peer
    // retry interval so a lost ACK can be retransmitted after a duplicate
    // snapshot. The deadline stays fixed even if the peer keeps retrying.
    radioStopPending = true;
    lastDrainAckAtMs = millis();
    radioStopAtMs = lastDrainAckAtMs + policy::ACK_LISTEN_WINDOW_MS;
  }
}

void NearbyStatsSyncActivity::startDiscovery() {
  state = State::DISCOVERING;
  startedAtMs = millis();
  lastActionMs = 0;
  retryCount = 0;
  peerSelected = false;
  statusMessage = tr(STR_NEARBY_STATS_SEARCHING);
  if (!sendHello()) setError(tr(STR_NEARBY_RADIO_FAILED));
  requestUpdate(true);
}

void NearbyStatsSyncActivity::processPackets() {
  while (transport.poll(eventBuffer)) {
    const uint8_t* bytes = eventBuffer.data.data();
    const size_t length = eventBuffer.length;
    if (length < FRAME_HEADER_BYTES || length > MAX_FRAME_BYTES || memcmp(bytes, MAGIC, sizeof(MAGIC)) != 0 ||
        bytes[4] != VERSION)
      continue;
    const size_t payloadLength = readU16(bytes + 6);
    if (length != FRAME_HEADER_BYTES + payloadLength || payloadLength > MAX_FRAME_BYTES - FRAME_HEADER_BYTES) continue;
    const uint8_t rawType = bytes[5];
    if (rawType < static_cast<uint8_t>(WireType::HELLO) || rawType > static_cast<uint8_t>(WireType::ACK)) continue;
    const uint32_t packetSession = readU32(bytes + 8);
    uint32_t expectedCrc = nearby::crc32Update(0xffffffffu, bytes, 12);
    expectedCrc = nearby::crc32Update(expectedCrc, bytes + FRAME_HEADER_BYTES, payloadLength) ^ 0xffffffffu;
    if (expectedCrc != readU32(bytes + 12)) continue;
    handlePacket(eventBuffer, static_cast<WireType>(rawType), packetSession, bytes + FRAME_HEADER_BYTES, payloadLength);
  }
  if (transport.overflowed() && (state == State::DISCOVERING || state == State::SENDING))
    setError(tr(STR_NEARBY_STATS_FAILED));
}

void NearbyStatsSyncActivity::handlePacket(const nearby::EspNowTransport::Event& event, const WireType type,
                                           const uint32_t packetSession, const uint8_t* payload,
                                           const size_t payloadLength) {
  if (packetSession == 0) return;
  if (type == WireType::HELLO) {
    if (payloadLength == 0 || payloadLength > policy::MAX_DEVICE_NAME_BYTES ||
        !std::all_of(payload, payload + payloadLength,
                     [](const uint8_t ch) { return ch >= 0x20 && ch <= 0x7e; }))
      return;
    if (state == State::SENDING && peerSelected && packetSession == sessionId && sameMac(peerMac, event.sourceMac.data())) {
      if (!sendSnapshot()) setError(tr(STR_NEARBY_RADIO_FAILED));
      return;
    }
    if (state != State::READY && state != State::DISCOVERING) return;
    if (state == State::DISCOVERING && !macLess(localMac, event.sourceMac.data())) return;
    sessionId = packetSession;
    peerMac = event.sourceMac;
    peerSelected = true;
    startedAtMs = millis();
    state = State::CONSENT;
    const std::string device(reinterpret_cast<const char*>(payload), payloadLength);
    statusMessage = std::string(tr(STR_NEARBY_STATS_REQUEST)) + "\n" + device;
    requestUpdate(true);
    return;
  }

  if (type == WireType::SNAPSHOT) {
    if ((state == State::COMPLETE || state == State::ERROR) && (ackPending || radioStopPending) &&
        packetSession == sessionId &&
        sameMac(peerMac, event.sourceMac.data())) {
      if (radioStopPending) {
        const uint32_t now = millis();
        if (policy::ackRetryDue(now, lastDrainAckAtMs)) {
          (void)sendAck(pendingAckStatus);
          lastDrainAckAtMs = now;
        }
      } else {
        sendFinalAck(pendingAckStatus);
      }
      return;
    }
    if (state != State::DISCOVERING || packetSession != sessionId || (peerSelected && !sameMac(peerMac, event.sourceMac.data())))
      return;
    NearbyStatsSyncPolicy::Snapshot parsed;
    if (!policy::decode(payload, payloadLength, parsed) || parsed.sourceId == localSnapshot.sourceId) return;
    peerMac = event.sourceMac;
    peerSelected = true;
    remoteSnapshot = std::move(parsed);
    showSnapshotReview();
    return;
  }

  if (type == WireType::ACK && payloadLength == 1 && packetSession == sessionId &&
      (state == State::SENDING || state == State::DISCOVERING) &&
      (!peerSelected || sameMac(peerMac, event.sourceMac.data()))) {
    peerMac = event.sourceMac;
    peerSelected = true;
    const char* message = tr(STR_NEARBY_STATS_FAILED);
    if (payload[0] == 0) message = tr(STR_NEARBY_STATS_SAVED);
    else if (payload[0] == 1) message = tr(STR_NEARBY_STATS_KEPT);
    else if (payload[0] == 2) message = tr(STR_NEARBY_STATS_IDENTICAL);
    else if (payload[0] == 3) message = tr(STR_NEARBY_STATS_DECLINED);
    statusMessage = message;
    state = payload[0] == 4 ? State::ERROR : State::COMPLETE;
    stopRadio();
    LOG_INF(LOG_TAG, "peer_result=%u elapsed_ms=%u free=%u largest=%u", static_cast<unsigned>(payload[0]),
            static_cast<unsigned>(millis() - startedAtMs), static_cast<unsigned>(ESP.getFreeHeap()),
            static_cast<unsigned>(ESP.getMaxAllocHeap()));
    requestUpdate(true);
  }
}

void NearbyStatsSyncActivity::showSnapshotReview() {
  std::vector<NearbyStatsSyncPolicy::Snapshot> saved;
  if (!store::list(saved)) {
    state = State::ERROR;
    statusMessage = tr(STR_NEARBY_STATS_STORE);
    sendFinalAck(4);
    requestUpdate(true);
    return;
  }
  const auto existing = std::find_if(saved.begin(), saved.end(), [&](const auto& snapshot) {
    return snapshot.sourceId == remoteSnapshot.sourceId;
  });
  replacingSavedSnapshot = existing != saved.end();
  if (replacingSavedSnapshot) {
    const auto comparison = policy::compare(*existing, remoteSnapshot);
    if (comparison == policy::Comparison::IDENTICAL) {
      statusMessage = tr(STR_NEARBY_STATS_IDENTICAL);
      state = State::COMPLETE;
      sendFinalAck(2);
      requestUpdate(true);
      return;
    }
    if (comparison == policy::Comparison::COUNTER_RESET_REVIEW)
      statusMessage = tr(STR_NEARBY_STATS_RESET);
    else if (comparison == policy::Comparison::UPDATE_REVIEW)
      statusMessage = tr(STR_NEARBY_STATS_REVIEW_UPDATE);
    else {
      state = State::ERROR;
      statusMessage = tr(STR_NEARBY_STATS_FAILED);
      sendFinalAck(4);
      requestUpdate(true);
      return;
    }
  } else {
    statusMessage = tr(STR_NEARBY_STATS_REVIEW_NEW);
  }
  state = State::REVIEW;
  selectedIndex = 1;  // Preserve the current saved snapshot unless the user chooses otherwise.
  LOG_INF(LOG_TAG, "snapshot_received sessions=%u seconds=%u pages=%u free=%u largest=%u",
          static_cast<unsigned>(remoteSnapshot.sessions), static_cast<unsigned>(remoteSnapshot.seconds),
          static_cast<unsigned>(remoteSnapshot.pages), static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  requestUpdate(true);
}

bool NearbyStatsSyncActivity::loadSavedSnapshots() {
  if (store::list(savedSnapshots)) return true;
  setError(tr(STR_NEARBY_STATS_STORE));
  return false;
}

std::string NearbyStatsSyncActivity::snapshotSummary() const {
  const uint32_t hours = remoteSnapshot.seconds / 3600;
  const uint32_t minutes = (remoteSnapshot.seconds % 3600) / 60;
  return remoteSnapshot.device + "\n" + std::to_string(remoteSnapshot.sessions) + " sessions, " +
         std::to_string(hours) + " hr " + std::to_string(minutes) + " min, " +
         std::to_string(remoteSnapshot.pages) + " pages\n" + tr(STR_NEARBY_STATS_STREAK) + " " +
         std::to_string(remoteSnapshot.currentStreak) + " / " + std::to_string(remoteSnapshot.longestStreak);
}

void NearbyStatsSyncActivity::completeReview(const bool save) {
  if (!save) {
    statusMessage = tr(STR_NEARBY_STATS_KEPT);
    state = State::COMPLETE;
    sendFinalAck(1);
    requestUpdate(true);
    return;
  }
  const auto result = store::save(remoteSnapshot, replacingSavedSnapshot);
  if (result == store::Result::IDENTICAL) {
    statusMessage = tr(STR_NEARBY_STATS_IDENTICAL);
    state = State::COMPLETE;
    sendFinalAck(2);
    requestUpdate(true);
    return;
  }
  if (result != store::Result::SAVED) {
    state = State::ERROR;
    statusMessage = result == store::Result::FULL ? tr(STR_NEARBY_STATS_FULL) : tr(STR_NEARBY_STATS_STORE);
    sendFinalAck(4);
    requestUpdate(true);
    return;
  }
  statusMessage = tr(STR_NEARBY_STATS_SAVED);
  state = State::COMPLETE;
  sendFinalAck(0);
  LOG_INF(LOG_TAG, "snapshot_saved sessions=%u seconds=%u pages=%u elapsed_ms=%u free=%u largest=%u",
          static_cast<unsigned>(remoteSnapshot.sessions),
          static_cast<unsigned>(remoteSnapshot.seconds), static_cast<unsigned>(remoteSnapshot.pages),
          static_cast<unsigned>(millis() - startedAtMs), static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  requestUpdate(true);
}

void NearbyStatsSyncActivity::updateTimers() {
  const uint32_t now = millis();
  if (radioStopPending) {
    if (policy::ackListenWindowExpired(now, radioStopAtMs)) stopRadio();
  } else if (ackPending && now - lastActionMs >= RETRY_INTERVAL_MS) {
    if (++retryCount > MAX_RETRIES) {
      ackPending = false;
      stopRadio();
    } else {
      sendFinalAck(pendingAckStatus);
    }
  } else if (state == State::DISCOVERING) {
    if (now - startedAtMs >= DISCOVERY_TIMEOUT_MS) {
      setError(tr(STR_NEARBY_NO_READER));
      return;
    }
    if (now - lastActionMs >= DISCOVERY_INTERVAL_MS && !sendHello()) setError(tr(STR_NEARBY_RADIO_FAILED));
  } else if (state == State::SENDING && now - lastActionMs >= RETRY_INTERVAL_MS) {
    if (++retryCount > MAX_RETRIES) setError(tr(STR_NEARBY_TIMEOUT));
    else if (!sendSnapshot()) setError(tr(STR_NEARBY_RADIO_FAILED));
  } else if (state == State::CONSENT && now - startedAtMs >= 15000) {
    statusMessage = tr(STR_NEARBY_STATS_DECLINED);
    state = State::COMPLETE;
    sendFinalAck(3);
    requestUpdate(true);
  }
}

void NearbyStatsSyncActivity::setError(const char* message) {
  state = State::ERROR;
  statusMessage = message ? message : tr(STR_NEARBY_STATS_FAILED);
  stopRadio();
  requestUpdate(true);
}

void NearbyStatsSyncActivity::finish() {
  Activity::finish();
}

int NearbyStatsSyncActivity::menuItemCount() const {
  switch (state) {
    case State::READY:
    case State::REVIEW:
    case State::SAVED_DETAIL:
    case State::DELETE_CONFIRM:
      return 2;
    case State::SAVED_LIST:
      return static_cast<int>(savedSnapshots.size()) + 1;
    default:
      return 0;
  }
}

std::string NearbyStatsSyncActivity::menuItemLabel(const int index) const {
  if (state == State::READY) return index == 0 ? tr(STR_NEARBY_STATS_SEARCH) : tr(STR_NEARBY_STATS_VIEW_SAVED);
  if (state == State::SAVED_LIST) {
    if (index == static_cast<int>(savedSnapshots.size())) return tr(STR_BACK);
    if (index < 0 || static_cast<size_t>(index) >= savedSnapshots.size()) return {};
    const auto& snapshot = savedSnapshots[static_cast<size_t>(index)];
    return snapshot.device + " (" + std::to_string(snapshot.sessions) + ")";
  }
  if (state == State::SAVED_DETAIL) return index == 0 ? tr(STR_NEARBY_STATS_REMOVE) : tr(STR_BACK);
  if (state == State::DELETE_CONFIRM) return index == 0 ? tr(STR_NEARBY_STATS_REMOVE) : tr(STR_NEARBY_STATS_KEEP);
  if (index == 1) return tr(STR_NEARBY_STATS_KEEP);
  return replacingSavedSnapshot ? tr(STR_NEARBY_STATS_REPLACE) : tr(STR_NEARBY_STATS_SAVE);
}

void NearbyStatsSyncActivity::activateSelected() {
  if (state == State::READY) {
    if (selectedIndex == 0) {
      startDiscovery();
      return;
    }
    if (!loadSavedSnapshots()) return;
    if (savedSnapshots.empty()) {
      statusMessage = tr(STR_NEARBY_STATS_NONE);
      requestUpdate(true);
      return;
    }
    state = State::SAVED_LIST;
    selectedIndex = 0;
    statusMessage = tr(STR_NEARBY_STATS_SAVED_LIST);
    requestUpdate(true);
    return;
  }
  if (state == State::SAVED_LIST) {
    if (selectedIndex == static_cast<int>(savedSnapshots.size())) {
      state = State::READY;
      selectedIndex = 0;
      statusMessage = tr(STR_NEARBY_STATS_READY);
      requestUpdate(true);
      return;
    }
    if (selectedIndex < 0 || static_cast<size_t>(selectedIndex) >= savedSnapshots.size()) return;
    remoteSnapshot = savedSnapshots[static_cast<size_t>(selectedIndex)];
    selectedSnapshotIndex = static_cast<size_t>(selectedIndex);
    state = State::SAVED_DETAIL;
    selectedIndex = 1;
    statusMessage = tr(STR_NEARBY_STATS_SAVED_LIST);
    requestUpdate(true);
    return;
  }
  if (state == State::SAVED_DETAIL) {
    if (selectedIndex == 0) {
      state = State::DELETE_CONFIRM;
      selectedIndex = 1;
      statusMessage = tr(STR_NEARBY_STATS_REMOVE_CONFIRM);
    } else {
      state = State::SAVED_LIST;
      selectedIndex = 0;
      statusMessage = tr(STR_NEARBY_STATS_SAVED_LIST);
    }
    requestUpdate(true);
    return;
  }
  if (state == State::DELETE_CONFIRM) {
    if (selectedIndex == 0) {
      const std::string sourceId = remoteSnapshot.sourceId;
      if (!store::remove(sourceId)) {
        setError(tr(STR_NEARBY_STATS_STORE));
        return;
      }
      if (!loadSavedSnapshots()) return;
      state = State::SAVED_LIST;
      selectedSnapshotIndex = std::min(selectedSnapshotIndex, savedSnapshots.empty() ? 0u : savedSnapshots.size() - 1);
      selectedIndex = static_cast<int>(selectedSnapshotIndex);
      statusMessage = tr(STR_NEARBY_STATS_REMOVED);
    } else {
      state = State::SAVED_DETAIL;
      selectedIndex = 1;
      statusMessage = tr(STR_NEARBY_STATS_SAVED_LIST);
    }
    requestUpdate(true);
    return;
  }
  if (state == State::REVIEW) completeReview(selectedIndex == 0);
}

void NearbyStatsSyncActivity::loop() {
  processPackets();
  updateTimers();
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (state == State::CONSENT) {
      statusMessage = tr(STR_NEARBY_STATS_DECLINED);
      state = State::COMPLETE;
      sendFinalAck(3);
      requestUpdate(true);
    } else if (state == State::REVIEW) {
      completeReview(false);
    } else if (state == State::SAVED_LIST) {
      state = State::READY;
      selectedIndex = 1;
      statusMessage = tr(STR_NEARBY_STATS_READY);
      requestUpdate(true);
    } else if (state == State::SAVED_DETAIL) {
      state = State::SAVED_LIST;
      selectedIndex = static_cast<int>(selectedSnapshotIndex);
      statusMessage = tr(STR_NEARBY_STATS_SAVED_LIST);
      requestUpdate(true);
    } else if (state == State::DELETE_CONFIRM) {
      state = State::SAVED_DETAIL;
      selectedIndex = 1;
      statusMessage = tr(STR_NEARBY_STATS_SAVED_LIST);
      requestUpdate(true);
    } else if (state == State::DISCOVERING || state == State::SENDING) {
      stopRadio();
      finish();
    } else if ((state == State::COMPLETE || state == State::ERROR) && radioStopPending) {
      // Let a queued final ACK leave the radio before returning to the caller.
      return;
    } else if (state == State::COMPLETE || state == State::ERROR || state == State::READY) {
      finish();
    }
    return;
  }
  if ((state == State::COMPLETE || state == State::ERROR) && !radioStopPending &&
      mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    finish();
    return;
  }
  if (state == State::CONSENT && mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (!sendSnapshot()) setError(tr(STR_NEARBY_RADIO_FAILED));
    return;
  }
  const bool hasList = state == State::READY || state == State::REVIEW || state == State::SAVED_LIST ||
                       state == State::SAVED_DETAIL || state == State::DELETE_CONFIRM;
  if (!hasList) return;
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int top = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = renderer.getScreenHeight() - top - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  const bool details = state == State::REVIEW || state == State::SAVED_DETAIL || state == State::DELETE_CONFIRM;
  const int listTop = details ? top + contentHeight / 2 : top + contentHeight / 3;
  const int listHeight = std::max(1, contentHeight - (listTop - top));
  const auto touch = handleListTouch(selectedIndex, menuItemCount(), listTop, listHeight, false);
  if (touch == ListTouchResult::Activated) {
    activateSelected();
    return;
  }
  if (touch == ListTouchResult::Consumed) return;
  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateSelected();
    return;
  }
  buttonNavigator.onNextRelease([this] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, menuItemCount());
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, menuItemCount());
    requestUpdate();
  });
}

void NearbyStatsSyncActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_NEARBY_STATS_SYNC));
  const int top = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = height - top - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  if (state == State::REVIEW || state == State::SAVED_DETAIL || state == State::DELETE_CONFIRM) {
    std::string summary = snapshotSummary();
    if (state == State::DELETE_CONFIRM) summary = std::string(tr(STR_NEARBY_STATS_REMOVE_CONFIRM)) + "\n" + summary;
    UITheme::drawCenteredWrappedText(renderer,
                                    Rect{metrics.contentSidePadding, top, width - metrics.contentSidePadding * 2,
                                         std::max(1, contentHeight / 2)},
                                    UI_10_FONT_ID, summary.c_str(), 4, true, EpdFontFamily::REGULAR);
    const int listTop = top + contentHeight / 2;
    GUI.drawList(renderer, Rect{0, listTop, width, std::max(1, contentHeight - contentHeight / 2)}, menuItemCount(),
                 selectedIndex, [this](const int index) { return menuItemLabel(index); });
  } else if (state == State::READY || state == State::SAVED_LIST) {
    const char* message = statusMessage.empty() ? tr(STR_NEARBY_STATS_READY) : statusMessage.c_str();
    UITheme::drawCenteredWrappedText(renderer,
                                    Rect{metrics.contentSidePadding, top, width - metrics.contentSidePadding * 2,
                                         std::max(1, contentHeight / 3)},
                                    UI_10_FONT_ID, message, 3, true, EpdFontFamily::REGULAR);
    const int listTop = top + contentHeight / 3;
    GUI.drawList(renderer, Rect{0, listTop, width, std::max(1, contentHeight - contentHeight / 3)}, menuItemCount(),
                 selectedIndex, [this](const int index) { return menuItemLabel(index); });
  } else {
    const char* message = statusMessage.empty() ? tr(STR_NEARBY_STATS_READY) : statusMessage.c_str();
    UITheme::drawCenteredWrappedText(renderer,
                                    Rect{metrics.contentSidePadding, top, width - metrics.contentSidePadding * 2,
                                         contentHeight},
                                    UI_10_FONT_ID, message, 5, true, EpdFontFamily::REGULAR);
  }
  const bool canSelect = state == State::READY || state == State::CONSENT || state == State::REVIEW ||
                         state == State::SAVED_LIST || state == State::SAVED_DETAIL || state == State::DELETE_CONFIRM;
  const bool menu = canSelect && state != State::CONSENT;
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), canSelect ? tr(STR_SELECT) : "",
                                            menu ? tr(STR_DIR_UP) : "", menu ? tr(STR_DIR_DOWN) : "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
