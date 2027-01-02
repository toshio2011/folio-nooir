#include "SequenceStore.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <Preferences.h>
#include <nvs.h>
#endif

namespace AssetCatalog {
namespace {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
const char* ledgerNamespace(PreferencesSequenceBackend::Scope scope) {
  using Scope = PreferencesSequenceBackend::Scope;
  switch (scope) {
    case Scope::Resources:
      return "nooir_catseq";
    case Scope::Plugins:
      return "nooir_plugseq";
    case Scope::Languages:
      return "nooir_langseq";
    case Scope::Hyphenation:
      return "nooir_hyphseq";
    case Scope::BitmapFonts:
      return "nooir_fontseq";
    case Scope::NativeFonts:
      return "nooir_nfontseq";
    case Scope::Dictionaries:
      return "nooir_dictseq";
  }
  return nullptr;
}
#endif

const char* slotKey(const Channel channel, const uint8_t slot) {
  if (slot > 1) return nullptr;
  if (channel == Channel::Stable) return slot == 0 ? "s0" : "s1";
  if (channel == Channel::Rc) return slot == 0 ? "r0" : "r1";
  return nullptr;
}
}  // namespace

SequenceRead PreferencesSequenceBackend::read(const Channel channel, const uint8_t slot,
                                              uint8_t output[SEQUENCE_RECORD_BYTES]) {
  const char* key = slotKey(channel, slot);
  if (!key || !output) return SequenceRead::Error;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  nvs_handle_t handle;
  const auto opened = nvs_open(ledgerNamespace(scope_), NVS_READONLY, &handle);
  if (opened == ESP_ERR_NVS_NOT_FOUND) return SequenceRead::Missing;
  if (opened != ESP_OK) return SequenceRead::Error;
  size_t storedBytes = SEQUENCE_RECORD_BYTES;
  const auto result = nvs_get_blob(handle, key, output, &storedBytes);
  nvs_close(handle);
  if (result == ESP_ERR_NVS_NOT_FOUND) return SequenceRead::Missing;
  return result == ESP_OK && storedBytes == SEQUENCE_RECORD_BYTES ? SequenceRead::Found : SequenceRead::Error;
#else
  return SequenceRead::Error;
#endif
}

bool PreferencesSequenceBackend::write(const Channel channel, const uint8_t slot,
                                       const uint8_t input[SEQUENCE_RECORD_BYTES]) {
  const char* key = slotKey(channel, slot);
  if (!key || !input) return false;
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
  Preferences preferences;
  if (!preferences.begin(ledgerNamespace(scope_), false)) return false;
  const size_t written = preferences.putBytes(key, input, SEQUENCE_RECORD_BYTES);
  preferences.end();
  return written == SEQUENCE_RECORD_BYTES;
#else
  return false;
#endif
}
}  // namespace AssetCatalog
