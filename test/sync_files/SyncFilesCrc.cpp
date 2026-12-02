#include <uzlib.h>

#include <cstdint>

// Nooir obtains this small uzlib routine from its pinned SDK dependency. Keep
// the host test self-contained with the same standard CRC-32 chaining contract.
uint32_t TINFCC uzlib_crc32(const void* data, const unsigned int length, uint32_t crc) {
  const auto* bytes = static_cast<const uint8_t*>(data);
  crc = ~crc;
  for (unsigned int i = 0; i < length; ++i) {
    crc ^= bytes[i];
    for (unsigned bit = 0; bit < 8; ++bit) {
      const uint32_t mask = 0u - (crc & 1u);
      crc = (crc >> 1) ^ (0xEDB88320u & mask);
    }
  }
  return ~crc;
}
