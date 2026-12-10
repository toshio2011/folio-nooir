#include <gtest/gtest.h>

#include <cstddef>

#include "TouchTapLatch.h"

TEST(TouchTapLatch, PreservesOneShotCoordinatesAndOrder) {
  TouchTapLatch taps;
  taps.push(0.2f, 0.7f);
  taps.push(0.3f, 0.4f);

  TouchTapLatch::Point point;
  ASSERT_TRUE(taps.pop(point));
  EXPECT_FLOAT_EQ(point.x, 0.2f);
  EXPECT_FLOAT_EQ(point.y, 0.7f);
  ASSERT_TRUE(taps.pop(point));
  EXPECT_FLOAT_EQ(point.x, 0.3f);
  EXPECT_FLOAT_EQ(point.y, 0.4f);
  EXPECT_FALSE(taps.pop(point));
}

TEST(TouchTapLatch, DropsOldestTapWhenBoundedQueueFills) {
  TouchTapLatch taps;
  for (std::size_t i = 0; i <= TouchTapLatch::kCapacity; ++i) taps.push(static_cast<float>(i), 0.5f);
  ASSERT_EQ(taps.size(), TouchTapLatch::kCapacity);

  TouchTapLatch::Point point;
  ASSERT_TRUE(taps.pop(point));
  EXPECT_FLOAT_EQ(point.x, 1.0f);
  std::size_t remaining = 0;
  while (taps.pop(point)) ++remaining;
  EXPECT_EQ(remaining, TouchTapLatch::kCapacity - 1);
  EXPECT_EQ(taps.size(), 0u);
}
