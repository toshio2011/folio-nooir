#include <gtest/gtest.h>

#include "src/util/HomeThemePolicy.h"

namespace {
constexpr uint8_t kLiteThemeValue = 5;
constexpr uint8_t kCarouselThreeCover = 0;
constexpr uint8_t kLiteThreeCoverCarousel = 0;
constexpr uint8_t kLiteFiveCoverCarousel = 1;
}  // namespace

TEST(HomeThemePolicy, LeavesNoLiteKeysForTheStandaloneCarouselThemeMigration) {
  const auto migrated = HomeThemePolicy::migrateLegacyCarouselLayout(
      5, kLiteThemeValue, kCarouselThreeCover, true, false, 0, false, 0,
      kCarouselThreeCover, kLiteThreeCoverCarousel, kLiteFiveCoverCarousel);

  EXPECT_FALSE(migrated.applied);
  EXPECT_EQ(migrated.recentLayout, 0);
  EXPECT_EQ(migrated.finishedLayout, 0);
}

TEST(HomeThemePolicy, DoesNotOverrideExplicitLiteLayoutPreferences) {
  const auto migrated = HomeThemePolicy::migrateLegacyCarouselLayout(
      5, kLiteThemeValue, kCarouselThreeCover, true, true, 3, true, 1,
      kCarouselThreeCover, kLiteThreeCoverCarousel, kLiteFiveCoverCarousel);

  EXPECT_FALSE(migrated.applied);
  EXPECT_EQ(migrated.recentLayout, 3);
  EXPECT_EQ(migrated.finishedLayout, 1);
}

TEST(HomeThemePolicy, RestoresLegacyCarouselOnlyWhenLiteKeysAreAbsent) {
  EXPECT_TRUE(HomeThemePolicy::restoreLegacyStandaloneCarousel(5, 5, true, false, false));
  EXPECT_FALSE(HomeThemePolicy::restoreLegacyStandaloneCarousel(5, 5, true, true, false));
  EXPECT_FALSE(HomeThemePolicy::restoreLegacyStandaloneCarousel(5, 5, true, false, true));
  EXPECT_FALSE(HomeThemePolicy::restoreLegacyStandaloneCarousel(4, 5, true, false, false));
  EXPECT_FALSE(HomeThemePolicy::restoreLegacyStandaloneCarousel(5, 5, false, false, false));
}

TEST(HomeThemePolicy, MigratesOnlyMissingLayoutAndKeepsLegacyThemeIdsIsolated) {
  const auto partial = HomeThemePolicy::migrateLegacyCarouselLayout(
      5, kLiteThemeValue, 1, true, true, 2, false, 0,
      kCarouselThreeCover, kLiteThreeCoverCarousel, kLiteFiveCoverCarousel);
  EXPECT_TRUE(partial.applied);
  EXPECT_EQ(partial.recentLayout, 2);
  EXPECT_EQ(partial.finishedLayout, kLiteFiveCoverCarousel);

  const auto unrelatedTheme = HomeThemePolicy::migrateLegacyCarouselLayout(
      4, kLiteThemeValue, 1, true, false, 0, false, 0,
      kCarouselThreeCover, kLiteThreeCoverCarousel, kLiteFiveCoverCarousel);
  EXPECT_FALSE(unrelatedTheme.applied);
  EXPECT_EQ(unrelatedTheme.recentLayout, 0);
  EXPECT_EQ(unrelatedTheme.finishedLayout, 0);
}
