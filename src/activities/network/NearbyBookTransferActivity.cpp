#include "NearbyBookTransferActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string_view>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <esp_system.h>
#endif

#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "activities/home/FileBrowserActivity.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/NearbyResumePolicy.h"
#include "network/NearbyTransferPolicy.h"
#include "util/BookCacheUtils.h"

namespace nearby = freeink::nearby;
namespace policy = NearbyTransferPolicy;
namespace resumePolicy = NearbyResumePolicy;

namespace {
constexpr const char* LOG_TAG = "NEARBY";
constexpr uint8_t BROADCAST_MAC[nearby::MAC_BYTES] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
constexpr uint8_t RESULT_OK = 0;
constexpr uint8_t RESULT_FAILED = 1;

bool sameMac(const std::array<uint8_t, nearby::MAC_BYTES>& lhs, const uint8_t* rhs) {
  return rhs && memcmp(lhs.data(), rhs, nearby::MAC_BYTES) == 0;
}

bool safeDeviceName(const std::string& name) {
  if (name.empty() || name.size() > policy::MAX_DEVICE_NAME_BYTES) return false;
  for (const unsigned char ch : name)
    if (ch < 0x20 || ch == 0x7f) return false;
  return true;
}

std::string_view fileNameOf(const std::string& path) {
  const size_t slash = path.find_last_of('/');
  return std::string_view(path).substr(slash == std::string::npos ? 0 : slash + 1);
}
}  // namespace

void NearbyBookTransferActivity::onEnter() {
  Activity::onEnter();
  peerCount = 0;
  selectedIndex = 0;
  errorMessage.clear();
  setState(State::ChooseAction);
}

void NearbyBookTransferActivity::onExit() {
  cancelTransfer();
  if (sourceFile.isOpen()) sourceFile.close();
  if (receiveFile.isOpen()) receiveFile.close();
  stopRadio();
  Activity::onExit();
}

bool NearbyBookTransferActivity::skipLoopDelay() {
  return state == State::Discovering || state == State::DeviceList || state == State::WaitingForApproval ||
         state == State::Sending || state == State::Receiving || state == State::Listening;
}

bool NearbyBookTransferActivity::startRadio() {
#if defined(SIMULATOR)
  setError(tr(STR_NEARBY_SIMULATOR));
  return false;
#else
  if (transport.started()) return true;
  if (WiFi.getMode() != WIFI_MODE_NULL) {
    setError(tr(STR_NEARBY_RADIO_FAILED));
    LOG_ERR(LOG_TAG, "Nearby requires an idle Wi-Fi radio");
    return false;
  }
  const uint32_t freeBefore = ESP.getFreeHeap();
  const uint32_t largestBefore = ESP.getMaxAllocHeap();
  LOG_INF(LOG_TAG, "radio_begin free=%u largest=%u", static_cast<unsigned>(freeBefore),
          static_cast<unsigned>(largestBefore));
  // Leave headroom for the SDK's Wi-Fi/ESP-NOW allocations and the currently
  // open activity; reject early instead of fragmenting a low-memory heap.
  if (freeBefore < 32000 || largestBefore < 16000 || !transport.begin(ESPNOW_CHANNEL)) {
    setError(tr(STR_NEARBY_RADIO_FAILED));
    LOG_ERR(LOG_TAG, "Nearby radio did not start free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
            static_cast<unsigned>(ESP.getMaxAllocHeap()));
    return false;
  }
  LOG_INF(LOG_TAG, "radio_ready free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  return true;
#endif
}

void NearbyBookTransferActivity::stopRadio() {
  transport.end();
  LOG_INF(LOG_TAG, "radio_stopped free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
}

void NearbyBookTransferActivity::startListening() {
  if (!startRadio()) return;
  session.reset();
  peerMac = {};
  offeredFileName.clear();
  senderName.clear();
  finalPath.clear();
  tempPath.clear();
  resumePath.clear();
  offeredFileCrc = 0;
  resumeOffset = 0;
  resumePrefixCrc = 0;
  resumeCapable = false;
  resumeCheckpointSaved = false;
  acceptPending = false;
  retryCount = 0;
  setState(State::Listening);
}

void NearbyBookTransferActivity::startDiscovery() {
  if (!startRadio()) return;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  sessionId = esp_random();
#else
  sessionId = static_cast<uint32_t>(millis()) ^ 0x43494654u;
#endif
  if (sessionId == 0) sessionId = 1;
  peerCount = 0;
  selectedIndex = 0;
  discoveryStartedMs = millis();
  lastActionMs = 0;
  setState(State::Discovering);
  if (!sendDiscovery()) setError(tr(STR_NEARBY_RADIO_FAILED));
}

void NearbyBookTransferActivity::chooseSourceBook() {
  auto picker = makeUniqueNoThrow<FileBrowserActivity>(renderer, mappedInput, "/",
                                                       FileBrowserActivity::Mode::PickNearbyBook);
  if (!picker) {
    setError(tr(STR_NEARBY_FAILED));
    return;
  }
  startActivityForResult(std::move(picker), [this](const ActivityResult& result) {
    const auto* path = std::get_if<FilePathResult>(&result.data);
    if (result.isCancelled || !path) {
      setState(State::ChooseAction);
      return;
    }
    if (prepareSource(path->path)) startDiscovery();
  });
}

bool NearbyBookTransferActivity::prepareSource(const std::string& path) {
  if (!policy::safeFileName(fileNameOf(path))) {
    setError(tr(STR_NEARBY_UNSUPPORTED));
    return false;
  }
  const uint32_t fingerprintStarted = millis();
  HalFile probe;
  if (!Storage.openFileForRead(LOG_TAG, path, probe)) {
    setError(tr(STR_NEARBY_SOURCE_FAILED));
    return false;
  }
  offeredFileSize = probe.fileSize64();
  if (!offeredFileSize || offeredFileSize > policy::MAX_TRANSFER_BYTES) {
    probe.close();
    setError(tr(STR_NEARBY_SOURCE_FAILED));
    return false;
  }
  uint32_t crc = 0xFFFFFFFFu;
  uint64_t bytesRead = 0;
  while (bytesRead < offeredFileSize) {
    const size_t requested = static_cast<size_t>(std::min<uint64_t>(chunkBuffer.size(), offeredFileSize - bytesRead));
    const int count = probe.read(chunkBuffer.data(), requested);
    if (count <= 0 || static_cast<size_t>(count) != requested) {
      probe.close();
      setError(tr(STR_NEARBY_SOURCE_FAILED));
      return false;
    }
    crc = nearby::crc32Update(crc, chunkBuffer.data(), static_cast<size_t>(count));
    bytesRead += static_cast<size_t>(count);
  }
  if (!probe.close()) {
    setError(tr(STR_NEARBY_SOURCE_FAILED));
    return false;
  }
  offeredFileCrc = crc ^ 0xFFFFFFFFu;
  LOG_INF(LOG_TAG, "source_fingerprint bytes=%llu elapsed_ms=%u free=%u largest=%u crc=%08x",
          static_cast<unsigned long long>(offeredFileSize), static_cast<unsigned>(millis() - fingerprintStarted),
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()),
          static_cast<unsigned>(offeredFileCrc));
  sourcePath = path;
  offeredFileName.assign(fileNameOf(path));
  return true;
}

void NearbyBookTransferActivity::selectPeer() {
  if (peerCount == 0 || selectedIndex < 0 || selectedIndex >= peerCount) return;
  peerMac = peers[selectedIndex].mac;
  retryCount = 0;
  setState(State::WaitingForApproval);
  if (!sendOffer()) setError(tr(STR_NEARBY_RADIO_FAILED));
}

bool NearbyBookTransferActivity::sendPacket(const nearby::PacketType type, const uint8_t* destination,
                                            const uint32_t sequence, const void* payload,
                                            const uint16_t payloadLength) {
  size_t packetLength = 0;
  if (!nearby::encodePacket(packetBuffer.data(), packetBuffer.size(), type, sessionId, sequence, payload,
                            payloadLength, packetLength))
    return false;
  return transport.send(destination, packetBuffer.data(), packetLength);
}

bool NearbyBookTransferActivity::sendDiscovery() {
  lastActionMs = millis();
  return sendPacket(nearby::PacketType::Discover, BROADCAST_MAC);
}

bool NearbyBookTransferActivity::sendAdvertisement(const uint8_t* destination) {
  const std::string& name = KOREADER_STORE.getDeviceName();
  const size_t length = std::min(name.size(), policy::MAX_DEVICE_NAME_BYTES);
  if (!length || !safeDeviceName(name)) return false;
  return sendPacket(nearby::PacketType::Advertise, destination, 0, name.data(), static_cast<uint16_t>(length));
}

bool NearbyBookTransferActivity::sendOffer() {
  const std::string& deviceName = KOREADER_STORE.getDeviceName();
  const size_t senderLength = std::min(deviceName.size(), policy::MAX_DEVICE_NAME_BYTES);
  if (!safeDeviceName(deviceName) || !senderLength || offeredFileName.size() > policy::MAX_FILE_NAME_BYTES) return false;
  std::array<uint8_t, 12 + policy::MAX_DEVICE_NAME_BYTES + policy::MAX_FILE_NAME_BYTES> payload{};
  nearby::writeU64(payload.data(), offeredFileSize);
  nearby::writeU16(payload.data() + 8, static_cast<uint16_t>(nearby::V2_CHUNK_BYTES | 0x8000u));
  payload[10] = static_cast<uint8_t>(senderLength);
  payload[11] = static_cast<uint8_t>(offeredFileName.size());
  memcpy(payload.data() + 12, deviceName.data(), senderLength);
  memcpy(payload.data() + 12 + senderLength, offeredFileName.data(), offeredFileName.size());
  lastActionMs = millis();
  // Older peers ignore the sequence field. New receivers use it as the whole
  // file fingerprint before offering a resumable offset.
  return sendPacket(nearby::PacketType::Offer, peerMac.data(), offeredFileCrc, payload.data(),
                    static_cast<uint16_t>(12 + senderLength + offeredFileName.size()));
}

void NearbyBookTransferActivity::processPackets() {
  while (transport.poll(eventBuffer)) {
    nearby::PacketView packet;
    if (nearby::decodePacket(eventBuffer.data.data(), eventBuffer.length, packet)) handlePacket(eventBuffer, packet);
  }
  if (transport.overflowed() && (state == State::Sending || state == State::Receiving)) {
    LOG_ERR(LOG_TAG, "Packet queue overflow; aborting transfer");
    setError(tr(STR_NEARBY_FAILED));
  }
}

void NearbyBookTransferActivity::handlePacket(const nearby::EspNowTransport::Event& event,
                                              const nearby::PacketView& packet) {
  if (packet.type == nearby::PacketType::Discover && state == State::Listening && packet.sessionId != 0) {
    sessionId = packet.sessionId;
    if (!sendAdvertisement(event.sourceMac.data())) setError(tr(STR_NEARBY_RADIO_FAILED));
    return;
  }

  if (state == State::Discovering || state == State::DeviceList) {
    if (packet.type != nearby::PacketType::Advertise || packet.sessionId != sessionId || packet.payloadLength == 0 ||
        packet.payloadLength > policy::MAX_DEVICE_NAME_BYTES)
      return;
    for (uint8_t i = 0; i < peerCount; ++i)
      if (sameMac(peers[i].mac, event.sourceMac.data())) return;
    if (peerCount >= MAX_PEERS) return;
    for (uint16_t i = 0; i < packet.payloadLength; ++i)
      if (packet.payload[i] < 0x20 || packet.payload[i] == 0x7f) return;
    Peer& peer = peers[peerCount++];
    peer.mac = event.sourceMac;
    memcpy(peer.name.data(), packet.payload, packet.payloadLength);
    peer.name[packet.payloadLength] = '\0';
    setState(State::DeviceList);
    return;
  }

  if (state == State::WaitingForApproval) {
    if (!sameMac(peerMac, event.sourceMac.data()) || packet.sessionId != sessionId) return;
    if (packet.type == nearby::PacketType::Accept && (packet.payloadLength == 2 ||
                                                       packet.payloadLength == resumePolicy::ACCEPT_BYTES)) {
      uint64_t acceptedOffset = 0;
      uint32_t acceptedPrefixCrc = 0;
      if (packet.payloadLength == resumePolicy::ACCEPT_BYTES) {
        if (!resumePolicy::decodeAccept(packet.payload, packet.payloadLength, negotiatedChunkBytes, acceptedOffset,
                                        acceptedPrefixCrc) ||
            !resumePolicy::validOffset(offeredFileSize, acceptedOffset, negotiatedChunkBytes)) {
          setError(tr(STR_NEARBY_FAILED));
          return;
        }
      } else {
        negotiatedChunkBytes = std::clamp<uint16_t>(nearby::readU16(packet.payload), nearby::COMPAT_CHUNK_BYTES,
                                                    nearby::V2_CHUNK_BYTES);
      }
      if (!Storage.openFileForRead(LOG_TAG, sourcePath, sourceFile)) {
        setError(tr(STR_NEARBY_SOURCE_FAILED));
        return;
      }
      session.begin(nearby::ReliableTransferSession::Role::Sender, sessionId, offeredFileSize, negotiatedChunkBytes);
      if (!seedSessionFromPrefix(sourceFile, acceptedOffset, acceptedPrefixCrc) ||
          !sourceFile.seek64(acceptedOffset)) {
        sourceFile.close();
        setError(tr(STR_NEARBY_SOURCE_FAILED));
        return;
      }
      transferStartedMs = millis();
      retryCount = 0;
      setState(State::Sending);
      if (acceptedOffset == offeredFileSize) {
        if (!sendComplete()) setError(tr(STR_NEARBY_RADIO_FAILED));
      } else if (!sendNextChunk()) {
        setError(tr(STR_NEARBY_SOURCE_FAILED));
      }
    } else if (packet.type == nearby::PacketType::Reject) {
      setError(tr(STR_NEARBY_DECLINED));
    } else if (packet.type == nearby::PacketType::Cancel) {
      setError(tr(STR_NEARBY_CANCELLED));
    }
    return;
  }

  if (state == State::Sending) {
    if (!sameMac(peerMac, event.sourceMac.data()) || packet.sessionId != sessionId) return;
    if (packet.type == nearby::PacketType::Ack && packet.payloadLength == 4) {
      if (!session.acceptAcknowledgement(nearby::readU32(packet.payload))) return;
      session.advanceSentBytes(pendingChunkLength);
      pendingChunkLength = 0;
      retryCount = 0;
      maybeRefreshProgress();
      if (session.transferredBytes() == session.totalBytes()) {
        sourceFile.close();
        if (!sendComplete()) setError(tr(STR_NEARBY_RADIO_FAILED));
      } else if (!sendNextChunk()) {
        setError(tr(STR_NEARBY_SOURCE_FAILED));
      }
    } else if (packet.type == nearby::PacketType::Result && packet.payloadLength == 1) {
      sourceFile.close();
      if (packet.payload[0] == RESULT_OK) {
        LOG_INF(LOG_TAG, "send_complete bytes=%llu elapsed_ms=%u free=%u largest=%u",
                static_cast<unsigned long long>(session.totalBytes()),
                static_cast<unsigned>(millis() - transferStartedMs), static_cast<unsigned>(ESP.getFreeHeap()),
                static_cast<unsigned>(ESP.getMaxAllocHeap()));
        setState(State::Success);
      } else {
        setError(tr(STR_NEARBY_VERIFY_FAILED));
      }
    } else if (packet.type == nearby::PacketType::Cancel) {
      setError(tr(STR_NEARBY_CANCELLED));
    }
    return;
  }

  if (state == State::Listening && packet.type == nearby::PacketType::Offer && packet.sessionId != 0) {
    policy::Offer offer;
    const auto validation = policy::decodeOffer(packet.payload, packet.payloadLength, offer);
    if (validation != policy::Result::OK) {
      LOG_ERR(LOG_TAG, "Rejected malformed or unsupported nearby offer (%u)", static_cast<unsigned>(validation));
      return;
    }
    sessionId = packet.sessionId;
    peerMac = event.sourceMac;
    offeredFileSize = offer.totalBytes;
    negotiatedChunkBytes = offer.chunkBytes;
    offeredFileCrc = packet.sequence;
    resumeCapable = offer.resumeCapable && offeredFileCrc != 0;
    resumeOffset = 0;
    resumePrefixCrc = 0;
    offeredFileName = std::move(offer.fileName);
    senderName = offer.deviceName;
    if (!policy::buildDestinationPath("/", offeredFileName, finalPath)) {
      sendPacket(nearby::PacketType::Reject, peerMac.data());
      setError(tr(STR_NEARBY_UNSUPPORTED));
      return;
    }
    if (!Storage.exists(finalPath.c_str()) && resumeCapable && policy::buildTemporaryPath(finalPath, tempPath) &&
        policy::buildResumePath(finalPath, resumePath)) {
      if (!inspectResumeCandidate()) {
        resumeOffset = 0;
        resumePrefixCrc = 0;
      }
    }
    setState(Storage.exists(finalPath.c_str()) ? State::CollisionPrompt : State::OfferPrompt);
    return;
  }

  if (packet.sessionId != sessionId || !sameMac(peerMac, event.sourceMac.data())) return;
  if (packet.type == nearby::PacketType::Offer && state == State::Receiving) {
    resumeOffset = session.transferredBytes();
    resumePrefixCrc = session.crc32();
    acceptPending = true;
    sendPendingAccept();
    return;
  }
  if (packet.type == nearby::PacketType::Data && state == State::Receiving) {
    if (packet.sequence < session.nextSequence()) {
      sendAck();
      return;
    }
    if (packet.sequence != session.nextSequence() || packet.payloadLength == 0 ||
        packet.payloadLength > negotiatedChunkBytes) {
      sendAck();
      return;
    }
    if (receiveFile.write(packet.payload, packet.payloadLength) != packet.payloadLength ||
        !session.acceptReceivedChunk(packet.sequence, packet.payloadLength)) {
      sendPacket(nearby::PacketType::Result, peerMac.data(), 0, &RESULT_FAILED, 1);
      setError(tr(STR_NEARBY_WRITE_FAILED), false);
      return;
    }
    session.includeBytes(packet.payload, packet.payloadLength);
    lastActionMs = millis();
    if (resumeCapable && (++chunksSinceCheckpoint >= 32 || session.transferredBytes() == session.totalBytes())) {
      if (!writeResumeCheckpoint()) {
        setError(tr(STR_NEARBY_WRITE_FAILED), false);
        return;
      }
      chunksSinceCheckpoint = 0;
    }
    sendAck();
    maybeRefreshProgress();
    return;
  }
  if (packet.type == nearby::PacketType::Complete &&
      (state == State::Receiving || state == State::Success) && packet.payloadLength == 12) {
    const uint64_t expectedBytes = nearby::readU64(packet.payload);
    const uint32_t expectedCrc = nearby::readU32(packet.payload + 8);
    const bool success = state == State::Success || finishReceivedFile(expectedBytes, expectedCrc);
    const uint8_t result = success ? RESULT_OK : RESULT_FAILED;
    sendPacket(nearby::PacketType::Result, peerMac.data(), 0, &result, 1);
    if (success && state != State::Success) setState(State::Success);
    return;
  }
  if (packet.type == nearby::PacketType::Cancel) {
    setError(tr(STR_NEARBY_CANCELLED));
  }
}

bool NearbyBookTransferActivity::acceptOffer() {
  if (state == State::CollisionPrompt) {
    bool found = false;
    for (uint16_t copyNumber = 2; copyNumber < 1000; ++copyNumber) {
      std::string candidate;
      if (!policy::buildKeepBothPath(finalPath, copyNumber, candidate)) break;
      if (!Storage.exists(candidate.c_str())) {
        finalPath = std::move(candidate);
        found = true;
        break;
      }
    }
    if (!found) {
      setError(tr(STR_NEARBY_NAME_CONFLICT));
      return false;
    }
  }
  if (!policy::buildTemporaryPath(finalPath, tempPath)) {
    setError(tr(STR_NEARBY_NAME_CONFLICT));
    return false;
  }
  resumePath.clear();
  const bool resumePathValid = policy::buildResumePath(finalPath, resumePath);
  const bool resumeCandidate = resumePathValid && inspectResumeCandidate() && resumeOffset > 0;
  if (!resumeCandidate) {
    discardResumeFiles();
    if (!Storage.openFileForWrite(LOG_TAG, tempPath, receiveFile)) {
      setError(tr(STR_NEARBY_WRITE_FAILED), false);
      return false;
    }
    resumeOffset = 0;
    resumePrefixCrc = 0;
  } else {
    receiveFile = Storage.open(tempPath.c_str(), O_RDWR);
    if (!receiveFile.isOpen() || receiveFile.fileSize64() != resumeOffset ||
        !receiveFile.seek64(0)) {
      receiveFile.close();
      discardResumeFiles();
      if (!Storage.openFileForWrite(LOG_TAG, tempPath, receiveFile)) {
        setError(tr(STR_NEARBY_WRITE_FAILED), false);
        return false;
      }
      resumeOffset = 0;
      resumePrefixCrc = 0;
    }
  }
  if (!receiveFile.isOpen()) {
    setError(tr(STR_NEARBY_WRITE_FAILED), false);
    return false;
  }
  session.begin(nearby::ReliableTransferSession::Role::Receiver, sessionId, offeredFileSize, negotiatedChunkBytes);
  if (resumeOffset &&
      (!seedSessionFromPrefix(receiveFile, resumeOffset, resumePrefixCrc) || !receiveFile.seek64(resumeOffset))) {
    receiveFile.close();
    discardResumeFiles();
    if (!Storage.openFileForWrite(LOG_TAG, tempPath, receiveFile)) {
      setError(tr(STR_NEARBY_WRITE_FAILED), false);
      return false;
    }
    resumeOffset = 0;
    resumePrefixCrc = 0;
    session.begin(nearby::ReliableTransferSession::Role::Receiver, sessionId, offeredFileSize, negotiatedChunkBytes);
  }
  transferStartedMs = millis();
  retryCount = 0;
  lastActionMs = millis();
  chunksSinceCheckpoint = 0;
  resumeCapable = resumeCapable && resumePathValid;
  if (resumeCapable && resumeOffset == 0 && !writeResumeCheckpoint()) {
    receiveFile.close();
    discardResumeFiles();
    setError(tr(STR_NEARBY_WRITE_FAILED), false);
    return false;
  }
  acceptPending = true;
  setState(State::Receiving);
  sendPendingAccept();
  return true;
}

void NearbyBookTransferActivity::rejectOffer() {
  sendPacket(nearby::PacketType::Reject, peerMac.data());
  startListening();
}

void NearbyBookTransferActivity::sendPendingAccept() {
  if (!acceptPending) return;
  uint8_t payload[resumePolicy::ACCEPT_BYTES]{};
  uint16_t payloadLength = 2;
  nearby::writeU16(payload, negotiatedChunkBytes);
  if (resumeCapable) {
    resumePolicy::encodeAccept(payload, negotiatedChunkBytes, resumeOffset, resumePrefixCrc);
    payloadLength = static_cast<uint16_t>(resumePolicy::ACCEPT_BYTES);
  }
  if (!sendPacket(nearby::PacketType::Accept, peerMac.data(), 0, payload, payloadLength)) {
    setError(tr(STR_NEARBY_RADIO_FAILED));
    return;
  }
  acceptPending = false;
  lastActionMs = millis();
}

bool NearbyBookTransferActivity::sendNextChunk() {
  pendingChunkLength = 0;
  const uint64_t remaining = session.totalBytes() - session.transferredBytes();
  const size_t expected = static_cast<size_t>(std::min<uint64_t>(remaining, negotiatedChunkBytes));
  const int bytesRead = sourceFile.read(chunkBuffer.data(), expected);
  if (bytesRead <= 0 || static_cast<size_t>(bytesRead) != expected) return false;
  pendingChunkLength = static_cast<size_t>(bytesRead);
  session.includeBytes(chunkBuffer.data(), pendingChunkLength);
  retryCount = 0;
  return resendPending();
}

bool NearbyBookTransferActivity::resendPending() {
  lastActionMs = millis();
  return sendPacket(nearby::PacketType::Data, peerMac.data(), session.nextSequence(), chunkBuffer.data(),
                    static_cast<uint16_t>(pendingChunkLength));
}

bool NearbyBookTransferActivity::sendAck() {
  uint8_t payload[4];
  nearby::writeU32(payload, session.nextSequence());
  return sendPacket(nearby::PacketType::Ack, peerMac.data(), 0, payload, sizeof(payload));
}

bool NearbyBookTransferActivity::sendComplete() {
  uint8_t payload[12];
  nearby::writeU64(payload, session.totalBytes());
  nearby::writeU32(payload + 8, session.crc32());
  lastActionMs = millis();
  return sendPacket(nearby::PacketType::Complete, peerMac.data(), 0, payload, sizeof(payload));
}

bool NearbyBookTransferActivity::inspectResumeCandidate() {
  resumeOffset = 0;
  resumePrefixCrc = 0;
  resumeCheckpointSaved = false;
  if (!resumeCapable || resumePath.empty() || !Storage.exists(tempPath.c_str()) || !Storage.exists(resumePath.c_str()))
    return false;

  HalFile metadataFile;
  if (!Storage.openFileForRead(LOG_TAG, resumePath, metadataFile)) return false;
  const uint64_t metadataSize = metadataFile.fileSize64();
  if (metadataSize > resumePolicy::MAX_CHECKPOINT_BYTES || metadataSize == 0) {
    metadataFile.close();
    return false;
  }
  std::array<uint8_t, resumePolicy::MAX_CHECKPOINT_BYTES> bytes{};
  const int metadataBytes = metadataFile.read(bytes.data(), static_cast<size_t>(metadataSize));
  const bool metadataClosed = metadataFile.close();
  if (!metadataClosed || metadataBytes <= 0 || static_cast<uint64_t>(metadataBytes) != metadataSize) return false;

  resumePolicy::Checkpoint checkpoint;
  if (!resumePolicy::decodeCheckpoint(bytes.data(), metadataSize, checkpoint)) return false;
  HalFile partialInfo;
  if (!Storage.openFileForRead(LOG_TAG, tempPath, partialInfo)) return false;
  const uint64_t partialSize = partialInfo.fileSize64();
  const bool infoClosed = partialInfo.close();
  if (!infoClosed || !resumePolicy::canResume(checkpoint, offeredFileName, offeredFileSize, offeredFileCrc,
                                               negotiatedChunkBytes, partialSize))
    return false;

  HalFile partial;
  if (!Storage.openFileForRead(LOG_TAG, tempPath, partial)) return false;
  uint64_t scanned = 0;
  uint32_t crc = 0xFFFFFFFFu;
  while (scanned < checkpoint.committedBytes) {
    const size_t requested = static_cast<size_t>(std::min<uint64_t>(chunkBuffer.size(), checkpoint.committedBytes - scanned));
    const int count = partial.read(chunkBuffer.data(), requested);
    if (count <= 0 || static_cast<size_t>(count) != requested) {
      partial.close();
      return false;
    }
    crc = nearby::crc32Update(crc, chunkBuffer.data(), static_cast<size_t>(count));
    scanned += static_cast<size_t>(count);
  }
  const bool partialClosed = partial.close();
  if (!partialClosed || (crc ^ 0xFFFFFFFFu) != checkpoint.prefixCrc) return false;
  resumeOffset = checkpoint.committedBytes;
  resumePrefixCrc = checkpoint.prefixCrc;
  resumeCheckpointSaved = true;
  return true;
}

bool NearbyBookTransferActivity::seedSessionFromPrefix(HalFile& file, const uint64_t offset,
                                                        const uint32_t expectedCrc) {
  if (!resumePolicy::validOffset(offeredFileSize, offset, negotiatedChunkBytes) || !file.seek64(0)) return false;
  if (offset == 0) return expectedCrc == 0;
  uint64_t consumed = 0;
  uint32_t sequence = 0;
  uint32_t crc = 0xFFFFFFFFu;
  const auto role = session.role();
  while (consumed < offset) {
    const size_t requested = static_cast<size_t>(std::min<uint64_t>(negotiatedChunkBytes, offset - consumed));
    const int count = file.read(chunkBuffer.data(), requested);
    if (count <= 0 || static_cast<size_t>(count) != requested) return false;
    if (role == nearby::ReliableTransferSession::Role::Receiver) {
      if (!session.acceptReceivedChunk(sequence, requested)) return false;
    } else if (role == nearby::ReliableTransferSession::Role::Sender) {
      if (!session.acceptAcknowledgement(sequence + 1)) return false;
      session.advanceSentBytes(requested);
    } else {
      return false;
    }
    session.includeBytes(chunkBuffer.data(), requested);
    crc = nearby::crc32Update(crc, chunkBuffer.data(), requested);
    consumed += requested;
    ++sequence;
  }
  if ((crc ^ 0xFFFFFFFFu) != expectedCrc) return false;
  return file.seek64(offset);
}

bool NearbyBookTransferActivity::writeResumeCheckpoint() {
  if (!resumeCapable || resumePath.empty() || !receiveFile.isOpen() ||
      session.role() != nearby::ReliableTransferSession::Role::Receiver)
    return false;
  receiveFile.flush();
  if (!receiveFile.sync()) return false;

  resumePolicy::Checkpoint checkpoint;
  checkpoint.totalBytes = offeredFileSize;
  checkpoint.committedBytes = session.transferredBytes();
  checkpoint.fullCrc = offeredFileCrc;
  checkpoint.prefixCrc = session.crc32();
  checkpoint.chunkBytes = negotiatedChunkBytes;
  checkpoint.fileName = offeredFileName;
  std::array<uint8_t, resumePolicy::MAX_CHECKPOINT_BYTES> encoded{};
  size_t encodedLength = 0;
  if (!resumePolicy::encodeCheckpoint(checkpoint, encoded.data(), encoded.size(), encodedLength)) return false;

  HalFile metadata = Storage.open(resumePath.c_str(), O_RDWR | O_CREAT | O_TRUNC);
  if (!metadata.isOpen()) return false;
  const size_t written = metadata.write(encoded.data(), encodedLength);
  const bool synced = written == encodedLength && metadata.sync();
  const bool closed = metadata.close();
  resumeCheckpointSaved = synced && closed;
  return resumeCheckpointSaved;
}

void NearbyBookTransferActivity::discardResumeFiles() {
  if (!tempPath.empty() && Storage.exists(tempPath.c_str())) Storage.remove(tempPath.c_str());
  if (!resumePath.empty() && Storage.exists(resumePath.c_str())) Storage.remove(resumePath.c_str());
  resumeCheckpointSaved = false;
}

bool NearbyBookTransferActivity::finishReceivedFile(const uint64_t expectedBytes, const uint32_t expectedCrc) {
  if (expectedBytes != session.totalBytes() || expectedBytes != session.transferredBytes() ||
      expectedCrc != session.crc32() || (resumeCapable && expectedCrc != offeredFileCrc)) {
    setError(tr(STR_NEARBY_VERIFY_FAILED), false);
    return false;
  }
  receiveFile.flush();
  const bool synced = receiveFile.sync();
  const bool closed = receiveFile.close();
  if (!synced || !closed) {
    setError(tr(STR_NEARBY_WRITE_FAILED), false);
    return false;
  }
  HalFile verifyFile;
  if (!Storage.openFileForRead(LOG_TAG, tempPath, verifyFile)) {
    setError(tr(STR_NEARBY_VERIFY_FAILED), false);
    return false;
  }
  if (verifyFile.fileSize64() != expectedBytes) {
    verifyFile.close();
    setError(tr(STR_NEARBY_VERIFY_FAILED), false);
    return false;
  }
  uint64_t verifiedBytes = 0;
  uint32_t crc = 0xFFFFFFFFu;
  while (verifiedBytes < expectedBytes) {
    const size_t requested = static_cast<size_t>(std::min<uint64_t>(chunkBuffer.size(), expectedBytes - verifiedBytes));
    const int count = verifyFile.read(chunkBuffer.data(), requested);
    if (count <= 0 || static_cast<size_t>(count) != requested) {
      verifyFile.close();
      setError(tr(STR_NEARBY_VERIFY_FAILED), false);
      return false;
    }
    crc = nearby::crc32Update(crc, chunkBuffer.data(), static_cast<size_t>(count));
    verifiedBytes += static_cast<size_t>(count);
  }
  const bool verifyClosed = verifyFile.close();
  if (!verifyClosed || verifiedBytes != expectedBytes || (crc ^ 0xFFFFFFFFu) != expectedCrc) {
    setError(tr(STR_NEARBY_VERIFY_FAILED), false);
    return false;
  }
  if (!publishReceivedFile()) {
    setError(tr(STR_NEARBY_WRITE_FAILED), false);
    return false;
  }
  if (!resumePath.empty() && Storage.exists(resumePath.c_str())) Storage.remove(resumePath.c_str());
  resumePath.clear();
  clearBookCache(finalPath);
  LOG_INF(LOG_TAG, "receive_complete bytes=%llu elapsed_ms=%u free=%u largest=%u",
          static_cast<unsigned long long>(expectedBytes), static_cast<unsigned>(millis() - transferStartedMs),
          static_cast<unsigned>(ESP.getFreeHeap()), static_cast<unsigned>(ESP.getMaxAllocHeap()));
  return true;
}

bool NearbyBookTransferActivity::publishReceivedFile() {
  if (Storage.exists(finalPath.c_str())) {
    LOG_ERR(LOG_TAG, "Destination appeared during transfer; refusing overwrite: %s", finalPath.c_str());
    return false;
  }
  if (!Storage.rename(tempPath.c_str(), finalPath.c_str())) return false;
  tempPath.clear();
  return true;
}

void NearbyBookTransferActivity::cancelTransfer(const bool preserveResume) {
  acceptPending = false;
  const bool active = state == State::WaitingForApproval || state == State::Sending || state == State::Receiving;
  if (active && transport.started() && peerMac != std::array<uint8_t, nearby::MAC_BYTES>{})
    sendPacket(nearby::PacketType::Cancel, peerMac.data());

  bool keepPartial = preserveResume && resumeCapable && !tempPath.empty() && !resumePath.empty() &&
                     (resumeCheckpointSaved || state == State::Receiving);
  if (keepPartial && state == State::Receiving && receiveFile.isOpen() && !writeResumeCheckpoint()) keepPartial = false;
  if (sourceFile.isOpen()) sourceFile.close();
  if (receiveFile.isOpen()) receiveFile.close();
  if (!keepPartial) discardResumeFiles();
}

void NearbyBookTransferActivity::setState(const State next) {
  state = next;
  selectedIndex = 0;
  requestUpdate();
}

void NearbyBookTransferActivity::setError(const char* message, const bool preserveResume) {
  if (state == State::Error) return;
  errorMessage = message ? message : tr(STR_NEARBY_FAILED);
  LOG_ERR(LOG_TAG, "%s", errorMessage.c_str());
  cancelTransfer(preserveResume);
  setState(State::Error);
}

void NearbyBookTransferActivity::updateTimers() {
  const uint32_t now = millis();
  if ((state == State::Discovering || state == State::DeviceList) && now - lastActionMs >= DISCOVERY_INTERVAL_MS) {
    if (!sendDiscovery()) {
      setError(tr(STR_NEARBY_RADIO_FAILED));
      return;
    }
    if (peerCount == 0 && now - discoveryStartedMs >= DISCOVERY_TIMEOUT_MS) setError(tr(STR_NEARBY_NO_READER));
    return;
  }
  if (state == State::WaitingForApproval && now - lastActionMs >= RETRY_INTERVAL_MS) {
    if (++retryCount > MAX_RETRIES) setError(tr(STR_NEARBY_TIMEOUT));
    else if (!sendOffer()) setError(tr(STR_NEARBY_RADIO_FAILED));
    return;
  }
  if (state == State::Receiving && now - lastActionMs >= RECEIVE_TIMEOUT_MS) {
    setError(tr(STR_NEARBY_TIMEOUT));
    return;
  }
  if (state != State::Sending || now - lastActionMs < RETRY_INTERVAL_MS) return;
  if (++retryCount > MAX_RETRIES) {
    setError(tr(STR_NEARBY_TIMEOUT));
  } else if (pendingChunkLength) {
    if (!resendPending()) setError(tr(STR_NEARBY_RADIO_FAILED));
  } else if (!sendComplete()) {
    setError(tr(STR_NEARBY_RADIO_FAILED));
  }
}

void NearbyBookTransferActivity::maybeRefreshProgress() {
  if (millis() - lastUiMs < UI_REFRESH_MS) return;
  lastUiMs = millis();
  requestUpdate();
}

bool NearbyBookTransferActivity::isMenuState() const {
  return state == State::ChooseAction || state == State::DeviceList || state == State::OfferPrompt ||
         state == State::CollisionPrompt;
}

int NearbyBookTransferActivity::menuItemCount() const {
  switch (state) {
    case State::ChooseAction:
      return 2;
    case State::DeviceList:
      return peerCount;
    case State::OfferPrompt:
      return 2;
    case State::CollisionPrompt:
      return 2;
    default:
      return 0;
  }
}

std::string NearbyBookTransferActivity::menuItemLabel(const int index) const {
  switch (state) {
    case State::ChooseAction:
      return index == 0 ? tr(STR_NEARBY_SEND_BOOK) : tr(STR_NEARBY_RECEIVE_BOOK);
    case State::DeviceList:
      return index >= 0 && index < peerCount ? peers[index].name.data() : "";
    case State::OfferPrompt:
      return index == 0 ? tr(STR_NEARBY_ACCEPT) : tr(STR_NEARBY_DECLINE);
    case State::CollisionPrompt:
      return index == 0 ? tr(STR_NEARBY_KEEP_BOTH) : tr(STR_NEARBY_DECLINE);
    default:
      return "";
  }
}

void NearbyBookTransferActivity::activateSelected() {
  if (state == State::ChooseAction) {
    if (selectedIndex == 0) chooseSourceBook();
    else startListening();
  } else if (state == State::DeviceList) {
    selectPeer();
  } else if (state == State::OfferPrompt) {
    if (selectedIndex == 0) acceptOffer();
    else rejectOffer();
  } else if (state == State::CollisionPrompt) {
    if (selectedIndex == 0) acceptOffer();
    else rejectOffer();
  } else if (state == State::Success || state == State::Error) {
    finishAndReturn();
  }
}

void NearbyBookTransferActivity::updateNavigation() {
  const int count = menuItemCount();
  if (count <= 0) return;
  buttonNavigator.onNextRelease([this, count] {
    selectedIndex = ButtonNavigator::nextIndex(selectedIndex, count);
    requestUpdate();
  });
  buttonNavigator.onPreviousRelease([this, count] {
    selectedIndex = ButtonNavigator::previousIndex(selectedIndex, count);
    requestUpdate();
  });
}

void NearbyBookTransferActivity::finishAndReturn() {
  cancelTransfer();
  stopRadio();
  finish();
}

void NearbyBookTransferActivity::loop() {
  processPackets();
  updateTimers();
  if (transport.overflowed() && (state == State::Discovering || state == State::DeviceList || state == State::Listening)) {
    setError(tr(STR_NEARBY_FAILED));
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    if (state == State::OfferPrompt || state == State::CollisionPrompt) {
      rejectOffer();
    } else {
      finishAndReturn();
    }
    return;
  }

  if (isMenuState()) {
    const auto& metrics = UITheme::getInstance().getMetrics();
    const int top = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
    const int height = renderer.getScreenHeight() - top - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
    int selected = selectedIndex;
    const auto touch = handleListTouch(selected, menuItemCount(), top, height, false);
    selectedIndex = selected;
    if (touch == ListTouchResult::Activated) {
      activateSelected();
      return;
    }
    if (touch == ListTouchResult::Consumed) return;
  }

  if (mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    activateSelected();
    return;
  }
  updateNavigation();
}

void NearbyBookTransferActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_NEARBY_TRANSFER));
  const int top = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = height - top - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  if (isMenuState()) {
    std::string headerText;
    if (state == State::DeviceList) headerText = tr(STR_NEARBY_SELECT_READER);
    else if (state == State::OfferPrompt) headerText = tr(STR_NEARBY_RECEIVE_OFFER);
    else if (state == State::CollisionPrompt) headerText = tr(STR_NEARBY_NAME_CONFLICT);
    if (!headerText.empty()) renderer.drawCenteredText(SMALL_FONT_ID, top + metrics.verticalSpacing, headerText.c_str());
    int listTop = top + (headerText.empty() ? 0 : renderer.getLineHeight(SMALL_FONT_ID) + metrics.verticalSpacing);
    if (state == State::OfferPrompt || state == State::CollisionPrompt) {
      char details[240];
      if (resumeOffset) {
        const unsigned percent = offeredFileSize ? static_cast<unsigned>(resumeOffset * 100 / offeredFileSize) : 0;
        snprintf(details, sizeof(details), "%s\n%s · %u KB\nResume at %u%%", senderName.c_str(),
                 offeredFileName.c_str(), static_cast<unsigned>((offeredFileSize + 1023) / 1024), percent);
      } else {
        snprintf(details, sizeof(details), "%s\n%s · %u KB", senderName.c_str(), offeredFileName.c_str(),
                 static_cast<unsigned>((offeredFileSize + 1023) / 1024));
      }
      const int detailHeight = std::min(contentHeight / 2, renderer.getLineHeight(SMALL_FONT_ID) * 3 +
                                                               metrics.verticalSpacing * 2);
      UITheme::drawCenteredWrappedText(renderer,
                                       Rect{metrics.contentSidePadding, listTop,
                                            width - metrics.contentSidePadding * 2, detailHeight},
                                       SMALL_FONT_ID, details, 3, true, EpdFontFamily::REGULAR);
      listTop += detailHeight + metrics.verticalSpacing;
    }
    const Rect list{0, listTop, width, std::max(1, contentHeight - (listTop - top))};
    GUI.drawList(renderer, list, menuItemCount(), selectedIndex, [this](const int index) { return menuItemLabel(index); });
  } else {
    char status[240];
    const char* message = nullptr;
    switch (state) {
      case State::Discovering:
        message = tr(STR_NEARBY_FINDING);
        break;
      case State::Listening:
        message = tr(STR_NEARBY_LISTENING);
        break;
      case State::WaitingForApproval:
        message = tr(STR_NEARBY_SEND_OFFER);
        break;
      case State::Sending:
      case State::Receiving: {
        const uint64_t transferred = session.transferredBytes();
        const unsigned percent = session.totalBytes() ? static_cast<unsigned>(transferred * 100 / session.totalBytes()) : 0;
        snprintf(status, sizeof(status), tr(STR_NEARBY_PROGRESS_FORMAT), offeredFileName.c_str(), percent);
        message = status;
        break;
      }
      case State::Success:
        message = tr(STR_NEARBY_DONE);
        break;
      case State::Error:
        message = errorMessage.empty() ? tr(STR_NEARBY_FAILED) : errorMessage.c_str();
        break;
      default:
        message = tr(STR_NEARBY_FAILED);
        break;
    }
    UITheme::drawCenteredWrappedText(renderer, Rect{metrics.contentSidePadding, top, width - metrics.contentSidePadding * 2,
                                                   contentHeight},
                                     UI_10_FONT_ID, message, 3, true, EpdFontFamily::REGULAR);
  }
  const char* confirm = isMenuState() ? tr(STR_SELECT)
                                      : ((state == State::Success || state == State::Error) ? tr(STR_SELECT) : "");
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), confirm, "", "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
