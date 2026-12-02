#pragma once

#include <cstdint>

namespace textDarkness {
// Font coverage is 0=white, 1=light gray, 2=dark gray, 3=ink. Stronger
// levels deepen antialiased edges without enlarging glyphs or changing layout.
constexpr uint8_t coverage(const uint8_t ink, const uint8_t level) {
  if (level == 1 && ink == 1) return 2;
  if (level == 2 && ink != 0 && ink != 3) return static_cast<uint8_t>(ink + 1);
  return ink;
}
}  // namespace textDarkness
