#include "SequenceStore.h"

#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
#include <Preferences.h>
#endif

namespace AssetCatalog {
namespace {
#if defined(ARDUINO_ARCH_ESP32) && !defined(SIMULATOR)
constexpr char kNamespace[] = "nooir_catseq";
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
  Preferences preferences;
  if (!preferences.begin(kNamespace, true)) return SequenceRead::Error;
  const size_t storedBytes = preferences.getBytesLength(key);
  if (storedBytes == 0) {
    preferences.end();
    return SequenceRead::Missing;
  }
  const size_t readBytes = storedBytes == SEQUENCE_RECORD_BYTES ? preferences.getBytes(key, output, storedBytes) : 0;
  preferences.end();
  return readBytes == SEQUENCE_RECORD_BYTES ? SequenceRead::Found : SequenceRead::Error;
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
  if (!preferences.begin(kNamespace, false)) return false;
  const size_t written = preferences.putBytes(key, input, SEQUENCE_RECORD_BYTES);
  preferences.end();
  return written == SEQUENCE_RECORD_BYTES;
#else
  return false;
#endif
}
}  // namespace AssetCatalog
