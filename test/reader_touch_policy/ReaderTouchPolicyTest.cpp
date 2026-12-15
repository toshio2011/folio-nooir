#include <gtest/gtest.h>

#include "util/ReaderTouchGesturePolicy.h"
#include "util/ReleaseEdgeGuard.h"
#include "util/TouchLongPressLatch.h"

using ReaderTouchGesturePolicy::Action;

TEST(ReaderTouchGesturePolicy, LockedTouchDoesNotInterruptReaderWork) {
  EXPECT_FALSE(ReaderTouchGesturePolicy::touchActivityCanInterruptReader(false, true));
  EXPECT_TRUE(ReaderTouchGesturePolicy::touchActivityCanInterruptReader(true, true));
  EXPECT_FALSE(ReaderTouchGesturePolicy::touchActivityCanInterruptReader(true, false));
}

TEST(ReaderTouchGesturePolicy, RoutesCenterSwipesAndKeepsLegacyEdgesReserved) {
  EXPECT_EQ(Action::FrontlightPanel,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 360, 240, 620, 480,
                                               800));
  EXPECT_EQ(Action::ReaderMenu,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 620, 240, 360, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 20, 240, 300, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 780, 240, 500, 480,
                                               800));
  EXPECT_EQ(Action::FrontlightPanel,
            ReaderTouchGesturePolicy::classify(true, true, false, false, false, true, true, 240, 20, 240, 300, 480,
                                               800));
}

TEST(ReaderTouchGesturePolicy, RespectsDeviceLockOverlayAndPhysicalInputPriority) {
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(false, true, false, false, true, true, true, 240, 300, 240, 600, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, false, false, false, true, true, true, 240, 300, 240, 600, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, true, false, true, true, true, 240, 300, 240, 600, 480,
                                               800));
  EXPECT_EQ(Action::None, ReaderTouchGesturePolicy::classify(true, true, true, false, true, true, true, 240, 600, 240,
                                                             300, 480, 800));
  EXPECT_EQ(Action::None, ReaderTouchGesturePolicy::classify(true, true, false, true, true, true, true, 240, 300, 240,
                                                             600, 480, 800));
}

TEST(ReaderTouchGesturePolicy, ShortHorizontalAndDisabledGesturesDoNothing) {
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, false, true, 240, 300, 240, 350, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, false, 240, 600, 240, 300, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 100, 360, 400, 360, 480,
                                               800));
  EXPECT_EQ(Action::None,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 360, 240, 400, 480,
                                               800));
}

TEST(ReaderTouchGesturePolicy, NormalizedLogicalCoordinatesWorkInLandscape) {
  // These are already renderer-normalized logical coordinates for a landscape view.
  EXPECT_EQ(Action::FrontlightPanel,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 180, 240, 400, 800,
                                               480));
  EXPECT_EQ(Action::ReaderMenu,
            ReaderTouchGesturePolicy::classify(true, true, false, false, true, true, true, 240, 400, 240, 180, 800,
                                               480));
}

TEST(ReaderTouchGesturePolicy, CoalescesMatchingDirectionsAndCancelsOpposingInputs) {
  EXPECT_EQ((ReaderTouchGesturePolicy::Directions{true, false}),
            ReaderTouchGesturePolicy::coalescePageTurn(true, false, true, false));
  EXPECT_EQ((ReaderTouchGesturePolicy::Directions{false, true}),
            ReaderTouchGesturePolicy::coalescePageTurn(false, true, false, true));
  EXPECT_EQ((ReaderTouchGesturePolicy::Directions{false, false}),
            ReaderTouchGesturePolicy::coalescePageTurn(true, false, false, true));
  EXPECT_EQ((ReaderTouchGesturePolicy::Directions{false, false}),
            ReaderTouchGesturePolicy::coalescePageTurn(true, true, false, false));
}

TEST(TouchLongPressLatch, FiresOnceAndConsumesOnlyTheMatchingReleaseTap) {
  mappedinput::TouchLongPressLatch latch;
  latch.beginContact();
  EXPECT_FALSE(latch.fireOnce(false, 900, 500));
  EXPECT_FALSE(latch.fireOnce(true, 499, 500));
  EXPECT_TRUE(latch.fireOnce(true, 500, 500));
  EXPECT_FALSE(latch.fireOnce(true, 900, 500));
  EXPECT_TRUE(latch.suppressReleaseTap());
  EXPECT_FALSE(latch.suppressReleaseTap());

  latch.beginContact();
  EXPECT_TRUE(latch.fireOnce(true, 650, 500));
}

TEST(ReleaseEdgeGuard, ConsumesReleaseDeliveredOnFollowingUpdate) {
  mappedinput::ReleaseEdgeGuard guard;
  guard.arm();

  EXPECT_TRUE(guard.consume(false, true));
  EXPECT_TRUE(guard.consume(true, false));
  EXPECT_FALSE(guard.consume(false, false));
}

TEST(ReleaseEdgeGuard, ClearsCoalescedReleaseWithoutSwallowingNextTouchUpdate) {
  mappedinput::ReleaseEdgeGuard guard;
  guard.arm();

  // The key-up edge was coalesced with key-down and cleared at the frame
  // boundary. The next update is idle for Back and may carry the user's touch.
  EXPECT_FALSE(guard.consume(false, false));
  EXPECT_FALSE(guard.consume(false, false));
}
