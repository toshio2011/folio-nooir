#include "NearbyPositionSyncActivity.h"

#include <Arduino.h>
#include <GfxRenderer.h>
#include <I18n.h>
#include <Logging.h>
#include <Memory.h>
#include <WiFi.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <esp_system.h>
#endif

#include "BleInput.h"
#include "KOReaderCredentialStore.h"
#include "MappedInputManager.h"
#include "components/UITheme.h"
#include "fontIds.h"
#include "network/NearbyPositionSyncPolicy.h"
#include "KOReaderDocumentId.h"

namespace nearby = freeink::nearby;
namespace policy = NearbyPositionSyncPolicy;

namespace {
constexpr const char* LOG_TAG = "NPSYNC";
constexpr uint8_t BROADCAST_MAC[nearby::MAC_BYTES] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
constexpr uint8_t MAGIC[] = {'N', 'P', 'S', 'P'};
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
}  // namespace

NearbyPositionSyncActivity::NearbyPositionSyncActivity(GfxRenderer& renderer, MappedInputManager& mappedInput,
                                                       std::shared_ptr<Epub> epub, std::string bookPath,
                                                       const int spine, const int page, const int pages,
                                                       SavedProgressPosition savedPosition,
                                                       const uint16_t paragraph, const bool hasParagraph)
    : Activity("NearbyPositionSync", renderer, mappedInput),
      epub(std::move(epub)),
      bookPath(std::move(bookPath)),
      localSavedPosition(std::move(savedPosition)) {
  localPosition.spine = static_cast<uint16_t>(std::clamp(spine, 0, static_cast<int>(UINT16_MAX)));
  localPosition.pages = static_cast<uint16_t>(std::clamp(pages, 1, static_cast<int>(UINT16_MAX)));
  localPosition.page = static_cast<uint16_t>(std::clamp(page, 0, static_cast<int>(localPosition.pages - 1)));
  localPosition.paragraph = paragraph;
  localPosition.hasParagraph = hasParagraph;
}

void NearbyPositionSyncActivity::onEnter() {
  Activity::onEnter();
#if defined(SIMULATOR)
  setError(tr(STR_NEARBY_POSITION_SIMULATOR));
  requestUpdate(true);
  return;
#endif
  if (!prepareLocalPosition() || !startRadio()) {
    requestUpdate(true);
    return;
  }
  statusMessage = tr(STR_NEARBY_POSITION_READY);
  requestUpdate(true);
}

void NearbyPositionSyncActivity::onExit() {
  stopRadio();
  Activity::onExit();
}

bool NearbyPositionSyncActivity::skipLoopDelay() {
  return state == State::DISCOVERING || state == State::WAITING;
}

bool NearbyPositionSyncActivity::prepareLocalPosition() {
  const auto method = KOREADER_STORE.getMatchMethod();
  localPosition.document = method == DocumentMatchMethod::FILENAME ? KOReaderDocumentId::calculateFromFilename(bookPath)
                                                                    : KOReaderDocumentId::calculate(bookPath);
  if (localPosition.document.empty()) {
    setError(tr(STR_NEARBY_POSITION_FAILED));
    return false;
  }
  localPosition.device = KOREADER_STORE.getDeviceName();
  if (localPosition.device.empty() || localPosition.device.size() > policy::MAX_DEVICE_NAME_BYTES ||
      std::any_of(localPosition.device.begin(), localPosition.device.end(), [](const unsigned char ch) {
        return ch < 0x20 || ch > 0x7e;
      }))
    localPosition.device = "Nooir Reader";
  const float percentage = std::isfinite(localSavedPosition.percentage) ? localSavedPosition.percentage : 0.0f;
  localPosition.percentageQ =
      static_cast<uint32_t>(std::clamp(percentage, 0.0f, 1.0f) * 1000000.0f + 0.5f);
  localPosition.xpath = localSavedPosition.xpath.size() <= policy::MAX_XPATH_BYTES ? localSavedPosition.xpath : "";
  if (std::any_of(localPosition.xpath.begin(), localPosition.xpath.end(), [](const unsigned char ch) {
        return ch < 0x20 || ch > 0x7e;
      }))
    localPosition.xpath.clear();
  if (!policy::valid(localPosition)) {
    setError(tr(STR_NEARBY_POSITION_FAILED));
    return false;
  }
  return true;
}

bool NearbyPositionSyncActivity::startRadio() {
#if defined(SIMULATOR)
  setError(tr(STR_NEARBY_POSITION_SIMULATOR));
  return false;
#else
  if (WiFi.getMode() != WIFI_MODE_NULL || ESP.getFreeHeap() < 32000 || ESP.getMaxAllocHeap() < 16000 ||
      !transport.begin(ESPNOW_CHANNEL)) {
    setError(tr(STR_NEARBY_RADIO_FAILED));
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
  sessionId = millis() ^ 0x4e505331u;
#endif
  if (sessionId == 0) sessionId = 1;
  radioStarted = true;
  bleinput::requestLifecycleReevaluation();
  LOG_INF(LOG_TAG, "radio_ready free=%u largest=%u", static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  return true;
#endif
}

void NearbyPositionSyncActivity::stopRadio() {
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

bool NearbyPositionSyncActivity::sendPacket(const WireType type, const uint8_t* destination,
                                             const uint32_t packetSession, const uint8_t* payload,
                                             const size_t payloadLength) {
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

bool NearbyPositionSyncActivity::sendHello() {
  lastActionMs = millis();
  return sendPacket(WireType::HELLO, BROADCAST_MAC, sessionId);
}

bool NearbyPositionSyncActivity::sendPosition() {
  std::array<uint8_t, policy::MAX_PAYLOAD_BYTES> payload{};
  size_t length = 0;
  if (!policy::encode(localPosition, payload.data(), payload.size(), length)) return false;
  lastActionMs = millis();
  return sendPacket(WireType::POSITION, peerMac.data(), sessionId, payload.data(), length);
}

bool NearbyPositionSyncActivity::sendAck() {
  lastActionMs = millis();
  return sendPacket(WireType::ACK, peerMac.data(), sessionId);
}

void NearbyPositionSyncActivity::startDiscovery() {
  state = State::DISCOVERING;
  statusMessage = tr(STR_NEARBY_POSITION_SCANNING);
  startedAtMs = millis();
  lastActionMs = 0;
  retryCount = 0;
  peerSelected = false;
  if (!sendHello()) setError(tr(STR_NEARBY_RADIO_FAILED));
  requestUpdate(true);
}

void NearbyPositionSyncActivity::processPackets() {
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
  if (transport.overflowed() && (state == State::DISCOVERING || state == State::WAITING))
    setError(tr(STR_NEARBY_FAILED));
}

void NearbyPositionSyncActivity::handlePacket(const nearby::EspNowTransport::Event& event, const WireType type,
                                              const uint32_t packetSession, const uint8_t* payload,
                                              const size_t payloadLength) {
  if (type == WireType::HELLO && packetSession != 0) {
    if (state == State::COMPARISON || state == State::ERROR) return;
    if (state == State::DISCOVERING && !macLess(localMac, event.sourceMac.data())) {
      // The lower MAC owns the nonce when both users start at the same time.
      if (sameMac(localMac, event.sourceMac.data())) return;
      sessionId = packetSession;
    } else if (state == State::DISCOVERING && macLess(localMac, event.sourceMac.data())) {
      return;
    } else if (state == State::READY) {
      sessionId = packetSession;
      startedAtMs = millis();
      peerMac = event.sourceMac;
      peerSelected = true;
      statusMessage = tr(STR_NEARBY_POSITION_REQUEST);
      requestUpdate(true);
      return;
    } else if (state == State::WAITING && !sameMac(peerMac, event.sourceMac.data())) {
      return;
    } else if (state == State::WAITING && packetSession == sessionId) {
      return;
    }
    if (state == State::DISCOVERING) {
      peerMac = event.sourceMac;
      peerSelected = true;
      state = State::WAITING;
      statusMessage = tr(STR_NEARBY_POSITION_WAITING);
      if (!sendPosition()) setError(tr(STR_NEARBY_RADIO_FAILED));
      else requestUpdate(true);
    }
    return;
  }

  if (type == WireType::POSITION) {
    if (state == State::COMPARISON || state == State::ERROR) return;
    const bool sessionMatches = packetSession == sessionId;
    if (!sessionMatches || (peerSelected && !sameMac(peerMac, event.sourceMac.data()))) return;
    policy::Position parsed;
    if (!policy::decode(payload, payloadLength, parsed)) return;
    peerMac = event.sourceMac;
    peerSelected = true;
    if (parsed.document != localPosition.document) {
      const uint8_t mismatch = 1;
      sendPacket(WireType::ACK, peerMac.data(), sessionId, &mismatch, sizeof(mismatch));
      setError(tr(STR_NEARBY_POSITION_MISMATCH));
      return;
    }
    remotePosition = std::move(parsed);
    if (state == State::DISCOVERING) state = State::WAITING;
    if (!sendPosition()) {
      setError(tr(STR_NEARBY_RADIO_FAILED));
      return;
    }
    sendAck();
    showRemotePosition();
    return;
  }

  if (type == WireType::ACK && state == State::WAITING && packetSession == sessionId &&
      sameMac(peerMac, event.sourceMac.data())) {
    if (payloadLength == 1 && payload[0] == 1) {
      setError(tr(STR_NEARBY_POSITION_MISMATCH));
      return;
    }
    if (payloadLength != 0) return;
    lastActionMs = millis();
  }
}

void NearbyPositionSyncActivity::showRemotePosition() {
  state = State::COMPARISON;
  stopRadio();
  statusMessage = remotePosition.device;
  selectedIndex = policy::compare(localPosition, remotePosition) == policy::Result::IDENTICAL ? 1 : 0;
  LOG_INF(LOG_TAG, "position_ready match=1 elapsed_ms=%u local_pct=%u remote_pct=%u xpath_bytes=%u free=%u largest=%u",
          static_cast<unsigned>(millis() - startedAtMs),
          static_cast<unsigned>(localPosition.percentageQ), static_cast<unsigned>(remotePosition.percentageQ),
          static_cast<unsigned>(remotePosition.xpath.size()), static_cast<unsigned>(ESP.getFreeHeap()),
          static_cast<unsigned>(ESP.getMaxAllocHeap()));
  requestUpdate(true);
}

void NearbyPositionSyncActivity::updateTimers() {
  const uint32_t now = millis();
  if (state == State::DISCOVERING) {
    if (now - startedAtMs >= DISCOVERY_TIMEOUT_MS) {
      setError(tr(STR_NEARBY_NO_READER));
      return;
    }
    if (now - lastActionMs >= DISCOVERY_INTERVAL_MS && !sendHello()) setError(tr(STR_NEARBY_RADIO_FAILED));
  } else if (state == State::WAITING && now - lastActionMs >= RETRY_INTERVAL_MS) {
    if (++retryCount > 12) setError(tr(STR_NEARBY_TIMEOUT));
    else if (!sendPosition()) setError(tr(STR_NEARBY_RADIO_FAILED));
  }
}

void NearbyPositionSyncActivity::setError(const char* message) {
  state = State::ERROR;
  statusMessage = message ? message : tr(STR_NEARBY_POSITION_FAILED);
  stopRadio();
  requestUpdate(true);
}

int NearbyPositionSyncActivity::menuItemCount() const { return state == State::COMPARISON ? 2 : 0; }

std::string NearbyPositionSyncActivity::menuItemLabel(const int index) const {
  return index == 0 ? tr(STR_NEARBY_POSITION_APPLY) : tr(STR_NEARBY_POSITION_KEEP);
}

void NearbyPositionSyncActivity::finishWithLocalPosition() {
  ActivityResult result;
  result.isCancelled = true;
  setResult(std::move(result));
  finish();
}

void NearbyPositionSyncActivity::finishWithRemotePosition() {
  if (!epub) {
    setError(tr(STR_NEARBY_POSITION_FAILED));
    return;
  }
  KOReaderRichPosition rich;
  rich.pctQ = remotePosition.percentageQ;
  rich.spineIndex = remotePosition.spine;
  rich.pageNumber = remotePosition.page;
  rich.totalPages = remotePosition.pages;
  if (remotePosition.hasParagraph) rich.paragraphIndex = remotePosition.paragraph;
  rich.xpath = remotePosition.xpath;
  const SavedProgressPosition saved{remotePosition.xpath,
                                    static_cast<float>(remotePosition.percentageQ) / 1000000.0f};
  const auto mappedRich = ProgressMapper::fromRichPosition(epub, rich, renderer);
  const CrossPointPosition mapped = mappedRich.has_value()
                                        ? *mappedRich
                                        : ProgressMapper::toCrossPoint(epub, saved, renderer, localPosition.spine,
                                                                       localPosition.pages, localPosition.pages);
  setResult(ProgressChangeResult{mapped.spineIndex, mapped.pageNumber, mapped.totalPages, saved.xpath,
                                 saved.percentage, true, bookPath});
  finish();
}

void NearbyPositionSyncActivity::activateSelected() {
  if (state != State::COMPARISON) return;
  if (selectedIndex == 0)
    finishWithRemotePosition();
  else
    finishWithLocalPosition();
}

void NearbyPositionSyncActivity::loop() {
  processPackets();
  updateTimers();
  if (mappedInput.wasReleased(MappedInputManager::Button::Back)) {
    finishWithLocalPosition();
    return;
  }

  if (state == State::READY && mappedInput.wasReleased(MappedInputManager::Button::Confirm)) {
    if (peerSelected) {
      state = State::WAITING;
      startedAtMs = millis();
      if (!sendPosition()) setError(tr(STR_NEARBY_RADIO_FAILED));
      else requestUpdate(true);
    } else {
      startDiscovery();
    }
    return;
  }
  if (state == State::COMPARISON) {
    const auto& metrics = UITheme::getInstance().getMetrics();
    const int top = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
    const int height = renderer.getScreenHeight() - top - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
    const auto touch = handleListTouch(selectedIndex, menuItemCount(), top, height, false);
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
    return;
  }
  if (state == State::ERROR && mappedInput.wasReleased(MappedInputManager::Button::Confirm)) finishWithLocalPosition();
}

void NearbyPositionSyncActivity::render(RenderLock&&) {
  renderer.clearScreen();
  const auto& metrics = UITheme::getInstance().getMetrics();
  const int width = renderer.getScreenWidth();
  const int height = renderer.getScreenHeight();
  GUI.drawHeader(renderer, Rect{0, metrics.topPadding, width, metrics.headerHeight}, tr(STR_NEARBY_POSITION_SYNC));
  const int top = metrics.topPadding + metrics.headerHeight + metrics.verticalSpacing;
  const int contentHeight = height - top - metrics.buttonHintsHeight - metrics.verticalSpacing * 2;
  if (state == State::COMPARISON) {
    char summary[200];
    snprintf(summary, sizeof(summary), "%s\n%u%%  →  %u%%", remotePosition.device.c_str(),
             static_cast<unsigned>(localPosition.percentageQ / 10000),
             static_cast<unsigned>(remotePosition.percentageQ / 10000));
    UITheme::drawCenteredWrappedText(renderer, Rect{metrics.contentSidePadding, top,
                                                   width - metrics.contentSidePadding * 2,
                                                   std::max(1, contentHeight / 2)},
                                     UI_10_FONT_ID, summary, 3, true, EpdFontFamily::REGULAR);
    const int listTop = top + contentHeight / 2;
    GUI.drawList(renderer, Rect{0, listTop, width, std::max(1, contentHeight - contentHeight / 2)},
                 menuItemCount(), selectedIndex, [this](const int index) { return menuItemLabel(index); });
  } else {
    const char* message = statusMessage.empty() ? tr(STR_NEARBY_POSITION_READY) : statusMessage.c_str();
    UITheme::drawCenteredWrappedText(renderer,
                                     Rect{metrics.contentSidePadding, top, width - metrics.contentSidePadding * 2,
                                          contentHeight},
                                     UI_10_FONT_ID, message, 4, true, EpdFontFamily::REGULAR);
  }
  const bool menu = state == State::COMPARISON;
  const bool done = state == State::ERROR;
  const auto labels = mappedInput.mapLabels(tr(STR_BACK), menu || done ? tr(STR_SELECT) : "",
                                            menu ? tr(STR_DIR_UP) : "", menu ? tr(STR_DIR_DOWN) : "");
  GUI.drawButtonHints(renderer, labels.btn1, labels.btn2, labels.btn3, labels.btn4);
  renderer.displayBuffer();
}
