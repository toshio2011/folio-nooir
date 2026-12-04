#include "HyphenationPack.h"

namespace hyphenation_pack {
uint32_t crc32(const void* bytes, size_t length, uint32_t previous) {
  auto crc = ~previous;
  const auto* data = static_cast<const uint8_t*>(bytes);
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (size_t bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}
}  // namespace hyphenation_pack
