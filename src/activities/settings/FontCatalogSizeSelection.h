#pragma once

#include <algorithm>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

namespace font_catalog_size_selection {

inline constexpr uint8_t kMinimumPointSize = 8;
inline constexpr uint8_t kMaximumPointSize = 22;

// CPFONT release catalogs use the physical point size in the final numeric
// filename component (for example LexendDeca_22.cpfont). Reject unknown
// naming schemes instead of inferring a size from unrelated digits.
inline uint8_t pointSizeFromFilename(std::string_view filename) {
  constexpr std::string_view suffix = ".cpfont";
  if (filename.size() <= suffix.size() || filename.substr(filename.size() - suffix.size()) != suffix) return 0;
  if (filename.find('/') != std::string_view::npos || filename.find('\\') != std::string_view::npos ||
      filename.find("..") != std::string_view::npos) {
    return 0;
  }
  filename.remove_suffix(suffix.size());
  const size_t underscore = filename.find_last_of('_');
  if (underscore == std::string_view::npos || underscore + 1 == filename.size()) return 0;
  unsigned value = 0;
  for (size_t i = underscore + 1; i < filename.size(); ++i) {
    const char digit = filename[i];
    if (digit < '0' || digit > '9') return 0;
    value = value * 10 + static_cast<unsigned>(digit - '0');
    if (value > kMaximumPointSize) return 0;
  }
  return value >= kMinimumPointSize ? static_cast<uint8_t>(value) : 0;
}

inline void appendAvailablePointSize(std::vector<uint8_t>& sizes, const uint8_t pointSize) {
  if (pointSize < kMinimumPointSize || pointSize > kMaximumPointSize) return;
  if (std::find(sizes.begin(), sizes.end(), pointSize) == sizes.end()) {
    sizes.push_back(pointSize);
    std::sort(sizes.begin(), sizes.end());
  }
}

inline uint8_t nearestAvailablePointSize(const std::vector<uint8_t>& sizes, const uint8_t requested) {
  uint8_t best = 0;
  unsigned bestDistance = std::numeric_limits<unsigned>::max();
  for (const uint8_t size : sizes) {
    if (size < kMinimumPointSize || size > kMaximumPointSize) continue;
    const unsigned distance = size > requested ? size - requested : requested - size;
    if (distance < bestDistance || (distance == bestDistance && size < best)) {
      best = size;
      bestDistance = distance;
    }
  }
  return best;
}

}  // namespace font_catalog_size_selection
