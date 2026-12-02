#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>

namespace reader_auto_page_turn {

// Shared persisted option used by all reader formats: off, then 1/3/6/12 pages
// per minute. Keep the timer arithmetic in one small, allocation-free helper.
inline constexpr uint8_t OPTION_COUNT = 5;
inline constexpr uint8_t PAGES_PER_MINUTE[OPTION_COUNT] = {0, 1, 3, 6, 12};

inline uint8_t clampOption(const uint8_t option) { return std::min<uint8_t>(option, OPTION_COUNT - 1); }

inline uint8_t pagesPerMinute(const uint8_t option) { return PAGES_PER_MINUTE[clampOption(option)]; }

inline uint32_t intervalMs(const uint8_t option) {
  const uint8_t rate = pagesPerMinute(option);
  return rate == 0 ? 0 : 60000UL / rate;
}

inline uint32_t nextDeadline(const uint32_t now, const uint8_t option) {
  const uint32_t interval = intervalMs(option);
  if (interval == 0) return 0;
  const uint32_t deadline = now + interval;
  // Zero is reserved to mean disabled. Move this one exact-wrap case forward
  // by one millisecond so the signed-difference comparison still works.
  return deadline == 0 ? 1 : deadline;
}

inline bool deadlineReached(const uint32_t now, const uint32_t deadline) {
  return deadline != 0 && static_cast<int32_t>(now - deadline) >= 0;
}

inline bool hasLogicalNextPage(const size_t currentPage, const size_t pageCount, const bool rightToLeft) {
  if (pageCount == 0 || currentPage >= pageCount) return false;
  return rightToLeft ? currentPage > 0 : currentPage < pageCount - 1;
}

}  // namespace reader_auto_page_turn
