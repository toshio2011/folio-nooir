#pragma once

#include <cstdint>

// Small deterministic screens of gray used for shaded spine finishes. A 4x4
// pattern keeps light and medium tones balanced while staying allocation-free
// and cheap on the C3 renderer.
namespace SpineFinishPalette {

struct Pattern {
  uint16_t mask = 0;
  uint8_t phaseX = 0;
  uint8_t phaseY = 0;
};

inline uint16_t rotateMask(const uint16_t value, const uint8_t amount) {
  const uint8_t shift = amount & 15u;
  if (shift == 0) return value;
  return static_cast<uint16_t>((value << shift) | (value >> (16u - shift)));
}

inline Pattern pattern(const uint8_t shade, const uint32_t identitySeed) {
  if (shade == 0) return {};
  // Keep paper mostly clear on a 1-bit panel. One or two ink pixels per 4x4
  // cell provide a light gray impression without turning every spine into a
  // visibly stippled block. Rotation and phase remain identity-stable.
  const uint16_t base = shade == 1 ? 0x0001u : 0x0021u;
  const uint8_t phase = static_cast<uint8_t>(identitySeed & 15u);
  return {rotateMask(base, phase), static_cast<uint8_t>((identitySeed >> 4) & 3u),
          static_cast<uint8_t>((identitySeed >> 7) & 3u)};
}

inline bool outputBlackAt(const Pattern& texture, const int x, const int y) {
  if (texture.mask == 0) return false;
  const uint8_t px = static_cast<uint8_t>((x + texture.phaseX) & 3);
  const uint8_t py = static_cast<uint8_t>((y + texture.phaseY) & 3);
  return (texture.mask & static_cast<uint16_t>(1u << (py * 4u + px))) != 0;
}

// GfxRenderer inverts monochrome writes in UI Dark Mode. Accept the desired
// visible pixel and return the renderer input state needed to keep the same
// light/medium palette in either theme.
inline bool inputStateForOutput(const bool outputBlack, const bool darkMode) { return outputBlack != darkMode; }

}  // namespace SpineFinishPalette
