#pragma once

#include <cstddef>
#include <cstdint>

// Converts a FreeInkFont-style 8-bit glyph coverage plane (0 transparent,
// 255 ink) into the existing EpdFont 2-bit packed order. The caller owns both
// buffers and can reuse a fixed glyph slot; this helper allocates no memory.
namespace s3_font {

constexpr size_t packed2BitBytes(const uint16_t width, const uint16_t height) {
  const size_t pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
  return pixels / 4u + (pixels % 4u != 0u ? 1u : 0u);
}

constexpr uint8_t coverageToEpd2Bit(const uint8_t coverage) {
  return static_cast<uint8_t>((static_cast<uint16_t>(coverage) * 3u + 127u) / 255u);
}

inline bool packCoverageToEpd2Bit(const uint8_t* coverage, const uint16_t width, const uint16_t height,
                                  uint8_t* output, const size_t outputCapacity, size_t* bytesWritten = nullptr) {
  if (bytesWritten) *bytesWritten = 0;
  if (width > 255u || height > 255u) return false;
  if (width == 0u || height == 0u) return true;
  if (!coverage || !output) return false;

  const size_t bytesRequired = packed2BitBytes(width, height);
  if (outputCapacity < bytesRequired) return false;

  for (size_t index = 0; index < bytesRequired; ++index) output[index] = 0;
  const size_t pixelCount = static_cast<size_t>(width) * height;
  for (size_t pixel = 0; pixel < pixelCount; ++pixel) {
    const uint8_t level = coverageToEpd2Bit(coverage[pixel]);
    const uint8_t shift = static_cast<uint8_t>((3u - (pixel & 3u)) * 2u);
    output[pixel >> 2u] |= static_cast<uint8_t>(level << shift);
  }

  if (bytesWritten) *bytesWritten = bytesRequired;
  return true;
}

}  // namespace s3_font
