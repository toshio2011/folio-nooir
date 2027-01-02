#pragma once

#include <cstdint>

namespace HomeThemePolicy {

// Before Folio Lite introduced its independent Recent/Finished settings, the
// serialized value 5 selected standalone Carousel. Its old settings have the
// shared carouselLayout key but neither Lite-specific layout key. Once either
// Lite key exists, value 5 remains Folio Lite and must not be remapped.
constexpr bool restoreLegacyStandaloneCarousel(const uint8_t uiTheme, const uint8_t liteThemeValue,
                                               const bool hasCarouselLayout, const bool hasLiteRecentLayout,
                                               const bool hasLiteFinishedLayout) {
  return uiTheme == liteThemeValue && hasCarouselLayout && !hasLiteRecentLayout && !hasLiteFinishedLayout;
}

struct LegacyCarouselLayoutMigration {
  uint8_t recentLayout;
  uint8_t finishedLayout;
  bool applied;
};

// For an already identified Folio Lite document, a partially written set of
// Lite-specific layout keys can recover the missing side from the retained
// legacy selector. Documents with neither Lite key are handled separately as
// the former standalone Carousel theme.
constexpr LegacyCarouselLayoutMigration migrateLegacyCarouselLayout(
    const uint8_t uiTheme, const uint8_t liteThemeValue, const uint8_t carouselLayout,
    const bool hasCarouselLayout, const bool hasLiteRecentLayout, const uint8_t liteRecentLayout,
    const bool hasLiteFinishedLayout, const uint8_t liteFinishedLayout, const uint8_t threeCoverValue,
    const uint8_t liteThreeCoverLayout, const uint8_t liteFiveCoverLayout) {
  if (uiTheme != liteThemeValue || !hasCarouselLayout || hasLiteRecentLayout == hasLiteFinishedLayout) {
    return {liteRecentLayout, liteFinishedLayout, false};
  }

  const uint8_t migratedLayout = carouselLayout == threeCoverValue ? liteThreeCoverLayout : liteFiveCoverLayout;
  return {hasLiteRecentLayout ? liteRecentLayout : migratedLayout,
          hasLiteFinishedLayout ? liteFinishedLayout : migratedLayout, true};
}

}  // namespace HomeThemePolicy
