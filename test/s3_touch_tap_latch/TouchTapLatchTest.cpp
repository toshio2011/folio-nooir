#include <gtest/gtest.h>

#include "hal/TouchTapLatch.h"
#include "util/TouchLongPressLatch.h"

TEST(TouchTapLatch, CapturesEachInputReleaseExactlyOnce) {
  TouchTapLatch latch;

  EXPECT_TRUE(latch.capture(7, 0.25f, 0.5f));
  // The release flag remains visible until the next InputManager::update().
  EXPECT_FALSE(latch.capture(7, 0.25f, 0.5f));

  TouchTapLatch::Point point;
  ASSERT_TRUE(latch.pop(point));
  EXPECT_FLOAT_EQ(point.x, 0.25f);
  EXPECT_FLOAT_EQ(point.y, 0.5f);
  EXPECT_FALSE(latch.pop(point));
  // A second pre-update read after consumption must not replay the same tap.
  EXPECT_FALSE(latch.capture(7, 0.25f, 0.5f));
  EXPECT_FALSE(latch.pop(point));
}

TEST(TouchTapLatch, RetainsTapUntilDelayedConsumerReadsIt) {
  TouchTapLatch latch;
  ASSERT_TRUE(latch.capture(11, 0.4f, 0.6f));

  // The consumer can resume after a slow render or another synchronous poll.
  TouchTapLatch::Point point;
  ASSERT_TRUE(latch.pop(point));
  EXPECT_FLOAT_EQ(point.x, 0.4f);
  EXPECT_FLOAT_EQ(point.y, 0.6f);
  EXPECT_FALSE(latch.pop(point));
}

TEST(TouchTapLatch, PreservesDistinctRepeatedTapsInOrder) {
  TouchTapLatch latch;
  ASSERT_TRUE(latch.capture(20, 0.1f, 0.2f));
  ASSERT_TRUE(latch.capture(22, 0.8f, 0.9f));

  TouchTapLatch::Point point;
  ASSERT_TRUE(latch.pop(point));
  EXPECT_FLOAT_EQ(point.x, 0.1f);
  EXPECT_FLOAT_EQ(point.y, 0.2f);
  ASSERT_TRUE(latch.pop(point));
  EXPECT_FLOAT_EQ(point.x, 0.8f);
  EXPECT_FLOAT_EQ(point.y, 0.9f);
  EXPECT_FALSE(latch.pop(point));
}

TEST(TouchTapLatch, BoundedQueueDiscardsOldestStaleTap) {
  TouchTapLatch latch;
  for (std::uint32_t generation = 1; generation <= TouchTapLatch::kCapacity + 1; ++generation) {
    ASSERT_TRUE(latch.capture(generation, static_cast<float>(generation), -static_cast<float>(generation)));
  }

  EXPECT_EQ(latch.size(), TouchTapLatch::kCapacity);
  TouchTapLatch::Point point;
  ASSERT_TRUE(latch.pop(point));
  EXPECT_FLOAT_EQ(point.x, 2.0f);
  EXPECT_FLOAT_EQ(point.y, -2.0f);
}

TEST(TouchTapLatch, LongPressReleaseIsSuppressedAndNextTapStillArrives) {
  TouchTapLatch tapQueue;
  mappedinput::TouchLongPressLatch longPress;
  longPress.beginContact();
  ASSERT_TRUE(longPress.fireOnce(true, 700, 500));
  EXPECT_FALSE(longPress.fireOnce(true, 701, 500));

  // The release may be read after the Book Actions overlay closes. Its event
  // stays queued until the matching long-press suppression consumes it.
  ASSERT_TRUE(tapQueue.capture(8, 0.5f, 0.40625f));
  TouchTapLatch::Point point;
  ASSERT_TRUE(tapQueue.pop(point));
  EXPECT_TRUE(longPress.suppressReleaseTap());

  ASSERT_TRUE(tapQueue.capture(9, 0.5f, 0.40625f));
  ASSERT_TRUE(tapQueue.pop(point));
  EXPECT_FALSE(longPress.suppressReleaseTap());
  EXPECT_FLOAT_EQ(point.x, 0.5f);
  EXPECT_FLOAT_EQ(point.y, 0.40625f);
}
